#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
using namespace std;

using ll = long long int;
using uint = uint32_t;
using pii = pair<int, int>;

const ll TEXT_START = 0x10000, STACK_TOP = 0x40000;
const ll MX = 0x4000000;

struct Line {
    int num, sec = 0;
    ll pos = 0, sz = 0;
    string src, op;
    vector<string> a, label;
};
struct Symbol {
    ll v = 0;
    int sec = -1, num = 0;
    string eq;
    bool known = false, active = false, addr = false;
};
struct Error : runtime_error { using runtime_error::runtime_error; };
struct Pending : Error { using Error::Error; };

vector<Line> code;
map<string, Symbol> db;
map<string, int> global;
map<string, int> reg, csr;
map<string, pii> rop;
map<string, int> iop, load, store_op, branch, csr_op;
map<string, uint> fixed_op;
set<string> pseudo;
array<ll, 3> base, sz;
vector<unsigned char> buf[2];
vector<pair<ll, string>> listing;
vector<string> warnings;
int line_num;

void fail(const string &s) { throw Error(s); }
ll check(ll v, ll l, ll r, const string &s) {
    if (v < l || v > r) fail(s + " out of range: " + to_string(v));
    return v;
}
void count(const vector<string> &a, int n) {
    if ((int)a.size() != n) fail("expected " + to_string(n) + " operands");
}
string trim(string s) {
    auto l = s.find_first_not_of(" \t\r\n");
    if (l == string::npos) return "";
    return s.substr(l, s.find_last_not_of(" \t\r\n") - l + 1);
}
bool first(char c) {
    return isalpha((unsigned char)c) || c == '_' || c == '.';
}
bool name(const string &s) {
    if (s.empty() || !first(s[0])) return false;
    for (char c: s) if (!first(c) && !isdigit((unsigned char)c)) return false;
    return true;
}
ll align_up(ll x, ll k) { return (x + k - 1) / k * k; }
string hexstr(ll x, int n = 8) {
    ostringstream out;
    out << uppercase << hex << setw(n) << setfill('0') << uint(x);
    return out.str();
}
ll signed32(ll v) {
    check(v, -2147483648LL, 4294967295LL, "32-bit value");
    return v > 2147483647LL ? v - 4294967296LL : v;
}
int getreg(string s) {
    auto it = reg.find(s);
    if (it == reg.end()) fail("invalid register: " + s);
    return it->second;
}

void init() {
    string s, abi = "zero ra sp gp tp t0 t1 t2 s0 s1 a0 a1 a2 a3 a4 a5 a6 a7 "
                    "s2 s3 s4 s5 s6 s7 s8 s9 s10 s11 t3 t4 t5 t6";
    istringstream in(abi);
    for (int i = 0; i < 32; i++) {
        in >> s; reg[s] = i; reg["x" + to_string(i)] = i;
    }
    reg["fp"] = 8;
    csr = {{"mstatus",0x300}, {"mie",0x304}, {"mtvec",0x305},
           {"mscratch",0x340}, {"mepc",0x341}, {"mcause",0x342},
           {"mtval",0x343}, {"mip",0x344}, {"mhartid",0xf14}};
    rop = {{"add",{0,0}}, {"sub",{0,32}}, {"sll",{1,0}}, {"slt",{2,0}},
           {"sltu",{3,0}}, {"xor",{4,0}}, {"srl",{5,0}}, {"sra",{5,32}},
           {"or",{6,0}}, {"and",{7,0}}, {"mul",{0,1}}, {"mulh",{1,1}},
           {"mulhsu",{2,1}}, {"mulhu",{3,1}}, {"div",{4,1}},
           {"divu",{5,1}}, {"rem",{6,1}}, {"remu",{7,1}}};
    iop = {{"addi",0}, {"slti",2}, {"sltiu",3}, {"xori",4}, {"ori",6}, {"andi",7}};
    load = {{"lb",0}, {"lh",1}, {"lw",2}, {"lbu",4}, {"lhu",5}};
    store_op = {{"sb",0}, {"sh",1}, {"sw",2}};
    branch = {{"beq",0}, {"bne",1}, {"blt",4}, {"bge",5}, {"bltu",6}, {"bgeu",7}};
    csr_op = {{"csrrw",1}, {"csrrs",2}, {"csrrc",3},
              {"csrrwi",5}, {"csrrsi",6}, {"csrrci",7}};
    fixed_op = {{"ecall",0x73}, {"ebreak",0x100073}, {"fence",0x0ff0000f},
                {"mret",0x30200073}, {"wfi",0x10500073}};
    pseudo = {"li","la","mv","nop","not","neg","j","jr","call","ret",
              "beqz","bnez","bltz","bgtz","blez","bgez","bgt","ble","bgtu","bleu",
              "csrr","csrw","csrs","csrc","csrsi","csrci"};
    for (auto s: {"TEXT_START", "_stack_top", "_data_start", "_bss_start", "_bss_end"}) {
        db[s].known = true;
        db[s].v = string(s) == "_stack_top" ? STACK_TOP : TEXT_START;
        db[s].addr = string(s) != "_stack_top";
    }
}

string unquote(const string &s, char q) {
    if (s.size() < 2 || s.front() != q || s.back() != q) fail("invalid literal: " + s);
    string ret;
    for (int i = 1; i + 1 < (int)s.size(); i++) {
        char c = s[i];
        if (c == q) fail("unexpected quote");
        if (c != '\\') { ret += c; continue; }
        if (++i + 1 >= (int)s.size()) fail("incomplete escape");
        c = s[i];
        string from = "ntrbafv", to = "\n\t\r\b\a\f\v";
        auto p = from.find(c);
        if (p != string::npos) ret += to[p];
        else if (c == '\\' || c == '\'' || c == '"') ret += c;
        else if (c == 'x') {
            if (i + 3 >= (int)s.size()) fail("invalid hex escape");
            int v = 0;
            for (int j = 0; j < 2; j++) {
                char d = (char)tolower((unsigned char)s[++i]);
                int k = isdigit((unsigned char)d) ? d - '0' : d - 'a' + 10;
                if (k < 0 || k >= 16) fail("invalid hex escape");
                v = v * 16 + k;
            }
            ret += (char)v;
        }
        else if ('0' <= c && c <= '7') {
            int v = c - '0';
            for (int j = 0; j < 2 && i + 2 < (int)s.size() &&
                 '0' <= s[i+1] && s[i+1] <= '7'; j++) v = v * 8 + s[++i] - '0';
            ret += (char)check(v, 0, 255, "escape");
        }
        else fail("invalid escape");
    }
    return ret;
}

ll add(ll a, ll b) {
    const ll L = numeric_limits<ll>::min(), R = numeric_limits<ll>::max();
    if ((b > 0 && a > R-b) || (b < 0 && a < L-b)) fail("expression overflow");
    return a + b;
}
ll neg(ll a) {
    if (a == numeric_limits<ll>::min()) fail("expression overflow");
    return -a;
}
ll mul(ll a, ll b) {
    const ll L = numeric_limits<ll>::min(), R = numeric_limits<ll>::max();
    if (a && b && (a > 0 ? (b > 0 ? a > R/b : b < L/a) :
                          (b > 0 ? a < L/b : b < R/a))) fail("expression overflow");
    return a * b;
}
int priority(const string &s) {
    if (s == "|") return 1;
    if (s == "^") return 2;
    if (s == "&") return 3;
    if (s == "<<" || s == ">>") return 4;
    if (s == "+" || s == "-") return 5;
    if (s == "*" || s == "/" || s == "%") return 6;
    if (s == "u+" || s == "u-" || s == "u~") return 7;
    return 0;
}
void calc(vector<ll> &v, vector<string> &op) {
    string s = op.back(); op.pop_back();
    if (v.empty()) fail("missing expression operand");
    ll b = v.back(); v.pop_back();
    if (s[0] == 'u') {
        v.push_back(s == "u-" ? neg(b) : s == "u~" ? ~b : b);
        return;
    }
    if (v.empty()) fail("missing expression operand");
    ll a = v.back(); v.pop_back();
    if (s == "+") a = add(a, b);
    else if (s == "-") a = add(a, neg(b));
    else if (s == "*") a = mul(a, b);
    else if (s == "/" || s == "%") {
        if (!b || (a == numeric_limits<ll>::min() && b == -1)) fail("invalid division");
        a = s == "/" ? a / b : a % b;
    }
    else if (s == "<<" || s == ">>") {
        check(b, 0, 63, "shift count");
        while (b--) a = s == "<<" ? mul(a, 2) : a / 2 - (a < 0 && a % 2);
    }
    else if (s == "&") a &= b;
    else if (s == "^") a ^= b;
    else if (s == "|") a |= b;
    v.push_back(a);
}
ll expr(const string &s, bool *addr = nullptr);
ll symbol(const string &s, bool *addr) {
    auto it = db.find(s);
    if (it == db.end()) fail("undefined symbol: " + s);
    auto &t = it->second;
    if (!t.eq.empty()) {
        if (t.active) fail("cyclic .equ: " + s);
        t.active = true;
        try {
            ll v = expr(t.eq, addr); t.active = false; return v;
        } catch (...) { t.active = false; throw; }
    }
    if (!t.known) throw Pending("unresolved symbol: " + s);
    if (addr && t.addr) *addr = true;
    return t.v;
}
ll expr(const string &s, bool *addr) {
    vector<ll> v;
    vector<string> op;
    bool need = true;
    for (int i = 0; i < (int)s.size();) {
        char c = s[i];
        if (isspace((unsigned char)c)) { i++; continue; }
        if (c == '(') {
            if (!need) fail("missing expression operator");
            op.push_back("("); i++; continue;
        }
        if (c == ')') {
            if (need) fail("missing expression operand");
            while (!op.empty() && op.back() != "(") calc(v, op);
            if (op.empty()) fail("unmatched )");
            op.pop_back(); i++; need = false; continue;
        }
        if (c == '\'' || isdigit((unsigned char)c) || first(c)) {
            if (!need) fail("missing expression operator");
            int st = i++;
            ll x = 0;
            if (c == '\'') {
                bool closed = false;
                while (i < (int)s.size()) {
                    if (s[i] == '\\') { i += 2; continue; }
                    if (s[i++] == '\'') { closed = true; break; }
                }
                if (!closed) fail("unclosed character literal");
                string t = unquote(s.substr(st, i-st), '\'');
                if (t.size() != 1) fail("character constant must contain one byte");
                x = (unsigned char)t[0];
            }
            else if (isdigit((unsigned char)c)) {
                int b = 10;
                i = st;
                if (s.compare(i, 2, "0x") == 0 || s.compare(i, 2, "0X") == 0) b = 16, i += 2;
                else if (s.compare(i, 2, "0b") == 0 || s.compare(i, 2, "0B") == 0) b = 2, i += 2;
                int beg = i;
                while (i < (int)s.size()) {
                    char d = (char)tolower((unsigned char)s[i]);
                    int k = isdigit((unsigned char)d) ? d-'0' : d >= 'a' && d <= 'f' ? d-'a'+10 : 99;
                    if (k >= b) break;
                    x = add(mul(x, b), k); i++;
                }
                if (i == beg) fail("invalid number");
            }
            else {
                while (i < (int)s.size() && (first(s[i]) || isdigit((unsigned char)s[i]))) i++;
                x = symbol(s.substr(st, i-st), addr);
            }
            v.push_back(x); need = false; continue;
        }
        string t(1, c);
        if (s.compare(i, 2, "<<") == 0 || s.compare(i, 2, ">>") == 0) t = s.substr(i, 2);
        i += (int)t.size();
        if (need) {
            if (t != "+" && t != "-" && t != "~") fail("invalid expression: " + s);
            op.push_back("u" + t);
        }
        else {
            if (!priority(t) || t == "~") fail("invalid expression: " + s);
            while (!op.empty() && priority(op.back()) >= priority(t)) calc(v, op);
            op.push_back(t); need = true;
        }
    }
    if (need) fail("missing expression operand");
    while (!op.empty()) {
        if (op.back() == "(") fail("unmatched (");
        calc(v, op);
    }
    if (v.size() != 1) fail("invalid expression: " + s);
    return v[0];
}

string uncomment(string s) {
    char q = 0;
    for (int i = 0; i < (int)s.size(); i++) {
        if (q) {
            if (s[i] == '\\') i++;
            else if (s[i] == q) q = 0;
        }
        else if (s[i] == '\'' || s[i] == '"') q = s[i];
        else if (s[i] == '#') return s.substr(0, i);
    }
    if (q) fail("unclosed quote");
    return s;
}
vector<string> split(string s) {
    vector<string> ret;
    if (trim(s).empty()) return ret;
    char q = 0;
    int dep = 0, st = 0;
    for (int i = 0; i < (int)s.size(); i++) {
        char c = s[i];
        if (q) {
            if (c == '\\') i++;
            else if (c == q) q = 0;
        }
        else if (c == '\'' || c == '"') q = c;
        else if (c == '(') dep++;
        else if (c == ')') { if (--dep < 0) fail("unmatched )"); }
        else if (c == ',' && !dep) ret.push_back(trim(s.substr(st, i-st))), st = i+1;
    }
    if (q || dep) fail("unclosed quote or parenthesis");
    ret.push_back(trim(s.substr(st)));
    for (auto &t: ret) if (t.empty()) fail("empty operand");
    return ret;
}
void define(const string &s, int sec, const string &eq = "") {
    if (!name(s)) fail("invalid symbol: " + s);
    if (db.count(s)) fail("duplicate symbol: " + s);
    db[s].sec = sec; db[s].eq = eq; db[s].num = line_num;
    db[s].addr = sec >= 0;
}
void read_source(istream &in) {
    string raw;
    while (getline(in, raw)) {
        line_num++;
        if (line_num == 1 && raw.compare(0, 3, "\xef\xbb\xbf") == 0) raw.erase(0, 3);
        Line t; t.num = line_num; t.src = raw;
        string s = trim(uncomment(raw));
        while (!s.empty() && first(s[0])) {
            int p = 1;
            while (p < (int)s.size() && (first(s[p]) || isdigit((unsigned char)s[p]))) p++;
            int q = p;
            while (q < (int)s.size() && isspace((unsigned char)s[q])) q++;
            if (q == (int)s.size() || s[q] != ':') break;
            t.label.push_back(s.substr(0, p));
            define(t.label.back(), 0);
            s = trim(s.substr(q+1));
        }
        auto p = s.find_first_of(" \t\r");
        t.op = s.substr(0, p);
        if (p != string::npos) t.a = split(s.substr(p));
        if (t.op == ".equ") {
            count(t.a, 2); define(t.a[0], -1, t.a[1]);
        }
        if (t.op == ".globl" || t.op == ".global") {
            if (t.a.empty()) fail("missing global symbol");
            for (auto &a: t.a) {
                if (!name(a)) fail("invalid symbol: " + a);
                global[a] = line_num;
            }
        }
        if (!t.op.empty() || !t.label.empty()) code.push_back(t);
    }
    if (in.bad()) fail("cannot read source");
}
int section(const string &s) {
    if (s == ".text") return 0;
    if (s == ".data") return 1;
    if (s == ".bss") return 2;
    return -1;
}
int width(const string &s) {
    return s == ".byte" ? 1 : s == ".half" ? 2 : s == ".word" ? 4 : 0;
}
bool meta(const string &s) {
    return s.empty() || section(s) >= 0 || s == ".equ" || s == ".globl" || s == ".global";
}
bool instruction(const string &s) {
    return rop.count(s) || iop.count(s) || load.count(s) || store_op.count(s) ||
           branch.count(s) || csr_op.count(s) || fixed_op.count(s) || pseudo.count(s) ||
           s == "slli" || s == "srli" || s == "srai" || s == "lui" ||
           s == "auipc" || s == "jal" || s == "jalr";
}

void pass1() {
    base = {TEXT_START, TEXT_START, TEXT_START};
    for (int pass = 0; pass < 64; pass++) {
        auto old_base = base;
        vector<pair<ll, bool>> old;
        for (auto &[s,t]: db) old.push_back({t.v, t.known});
        vector<ll> old_sz;
        for (auto &t: code) old_sz.push_back(t.sz);
        sz = {0, 0, 0};
        int sec = 0;
        for (auto &t: code) {
            line_num = t.num;
            if (section(t.op) >= 0) count(t.a, 0), sec = section(t.op);
            t.sec = sec; t.pos = sz[sec]; t.sz = 0;
            ll pc = base[sec] + t.pos;
            for (auto &s: t.label) {
                db[s].v = pc; db[s].sec = sec; db[s].known = true;
            }
            if (meta(t.op)) continue;
            if (sec == 2 && t.op != ".space" && t.op != ".align") fail("only .space/.align allowed in .bss");
            if (int w = width(t.op)) {
                if (t.a.empty()) fail("missing data operand");
                t.sz = (ll)t.a.size() * w;
            }
            else if (t.op == ".ascii" || t.op == ".asciz") {
                if (t.a.empty()) fail("missing string operand");
                for (auto &s: t.a) t.sz += (ll)unquote(s, '"').size() + (t.op == ".asciz");
            }
            else if (t.op == ".space") {
                count(t.a, 1); t.sz = check(expr(t.a[0]), 0, MX, ".space size");
            }
            else if (t.op == ".align") {
                count(t.a, 1);
                ll k = 1LL << check(expr(t.a[0]), 0, 26, ".align exponent");
                t.sz = align_up(pc, k) - pc;
            }
            else if (instruction(t.op)) {
                if (sec != 0) fail("instruction outside .text");
                t.sz = t.op == "la" ? 8 : 4;
                if (t.op == "li") {
                    count(t.a, 2); t.sz = 8;
                    try {
                        ll v = expr(t.a[1]); signed32(v);
                        if (-2048 <= v && v <= 2047) t.sz = 4;
                    } catch (const Pending &) {}
                }
            }
            else fail("unsupported instruction/directive: " + t.op);
            sz[sec] = check(sz[sec] + t.sz, 0, MX, "section size");
        }
        base[1] = align_up(TEXT_START + sz[0], 16);
        base[2] = align_up(base[1] + sz[1], 16);
        db["_data_start"].v = base[1];
        db["_bss_start"].v = base[2];
        db["_bss_end"].v = base[2] + sz[2];
        vector<pair<ll, bool>> now;
        for (auto &[s,t]: db) now.push_back({t.v, t.known});
        vector<ll> now_sz;
        for (auto &t: code) now_sz.push_back(t.sz);
        if (pass && base == old_base && old == now && old_sz == now_sz) {
            for (auto &[s,t]: db) {
                line_num = t.num;
                symbol(s, nullptr);
            }
            for (auto &[s,num]: global) {
                line_num = num;
                if (!db.count(s)) fail("undefined global: " + s);
            }
            return;
        }
    }
    fail("layout did not converge");
}

uint I(int op, int rd, int f, int rs, ll v) {
    return ((uint(v) & 4095) << 20) | (uint(rs) << 15) | (uint(f) << 12) | (uint(rd) << 7) | uint(op);
}
pair<ll, int> memory(string s) {
    s = trim(s);
    auto p = s.rfind('(');
    if (p == string::npos || s.empty() || s.back() != ')') fail("expected offset(register)");
    int rs = getreg(trim(s.substr(p+1, s.size()-p-2)));
    s = trim(s.substr(0, p));
    return {check(expr(s.empty() ? "0" : s), -2048, 2047, "memory offset"), rs};
}
ll relative(const string &s, ll pc, int bits) {
    bool addr = false;
    ll v = expr(s, &addr);
    if (addr) v = add(v, -pc);
    check(v, -(1LL << (bits-1)), (1LL << (bits-1))-2, "PC-relative offset");
    if (v % 2) fail("odd PC-relative offset");
    return v;
}
uint encode(const string &op, const vector<string> &a, ll pc) {
    if (rop.count(op)) {
        count(a, 3);
        auto [f,g] = rop[op];
        return (uint(g) << 25) | (uint(getreg(a[2])) << 20) | (uint(getreg(a[1])) << 15) |
               (uint(f) << 12) | (uint(getreg(a[0])) << 7) | 0x33;
    }
    if (iop.count(op) || op == "slli" || op == "srli" || op == "srai") {
        count(a, 3);
        ll v = expr(a[2]);
        int f;
        if (iop.count(op)) f = iop[op], check(v, -2048, 2047, "I immediate");
        else {
            check(v, 0, 31, "shift immediate");
            f = op == "slli" ? 1 : 5;
            if (op == "srai") v |= 0x400;
        }
        return I(0x13, getreg(a[0]), f, getreg(a[1]), v);
    }
    if (load.count(op) || op == "jalr") {
        count(a, 2);
        auto [v,rs] = memory(a[1]);
        return I(op == "jalr" ? 0x67 : 3, getreg(a[0]), op == "jalr" ? 0 : load[op], rs, v);
    }
    if (store_op.count(op)) {
        count(a, 2);
        auto [v,rs] = memory(a[1]);
        uint x = uint(v) & 4095;
        return ((x >> 5) << 25) | (uint(getreg(a[0])) << 20) | (uint(rs) << 15) |
               (uint(store_op[op]) << 12) | ((x & 31) << 7) | 0x23;
    }
    if (branch.count(op)) {
        count(a, 3);
        uint v = uint(relative(a[2], pc, 13)) & 0x1fff;
        return ((v >> 12) << 31) | (((v >> 5) & 63) << 25) | (uint(getreg(a[1])) << 20) |
               (uint(getreg(a[0])) << 15) | (uint(branch[op]) << 12) |
               (((v >> 1) & 15) << 8) | (((v >> 11) & 1) << 7) | 0x63;
    }
    if (op == "lui" || op == "auipc") {
        count(a, 2);
        uint v = uint(check(expr(a[1]), -524288, 1048575, "U immediate"));
        return ((v & 0xfffff) << 12) | (uint(getreg(a[0])) << 7) | (op == "lui" ? 0x37 : 0x17);
    }
    if (op == "jal") {
        count(a, 2);
        uint v = uint(relative(a[1], pc, 21)) & 0x1fffff;
        return ((v >> 20) << 31) | (((v >> 1) & 1023) << 21) | (((v >> 11) & 1) << 20) |
               (((v >> 12) & 255) << 12) | (uint(getreg(a[0])) << 7) | 0x6f;
    }
    if (csr_op.count(op)) {
        count(a, 3);
        int f = csr_op[op];
        ll c = csr.count(a[1]) ? csr[a[1]] : expr(a[1]);
        int rs = f >= 5 ? (int)check(expr(a[2]), 0, 31, "CSR immediate") : getreg(a[2]);
        return I(0x73, getreg(a[0]), f, rs, check(c, 0, 4095, "CSR number"));
    }
    if (fixed_op.count(op)) { count(a, 0); return fixed_op[op]; }
    fail("unsupported instruction: " + op);
}

using Inst = pair<string, vector<string>>;
vector<Inst> expand(string op, vector<string> a, ll pc) {
    if (op == "li" || op == "la") {
        count(a, 2); getreg(a[0]);
        ll raw = expr(a[1]), v;
        if (op == "la") {
            check(raw, 0, 4294967295LL, "address");
            v = signed32(uint(uint(raw) - uint(pc)));
        }
        else v = signed32(raw);
        if (op == "li" && -2048 <= raw && raw <= 2047) return {{"addi",{a[0],"zero",to_string(v)}}};
        ll hi = (v + 2048) / 4096;
        if (v + 2048 < 0 && (v + 2048) % 4096) hi--;
        ll lo = v - hi * 4096;
        return {{op == "li" ? "lui" : "auipc",{a[0],to_string(uint(hi) & 0xfffff)}},
                {"addi",{a[0],a[0],to_string(lo)}}};
    }
    if (op == "mv" || op == "not" || op == "neg") {
        count(a, 2);
        if (op == "neg") return {{"sub",{a[0],"zero",a[1]}}};
        return {{op == "mv" ? "addi" : "xori",{a[0],a[1],op == "mv" ? "0" : "-1"}}};
    }
    if (op == "nop") { count(a, 0); return {{"addi",{"zero","zero","0"}}}; }
    if (op == "j" || op == "call" || (op == "jal" && a.size() == 1)) {
        count(a, 1); return {{"jal",{op == "j" ? "zero" : "ra",a[0]}}};
    }
    if (op == "ret") { count(a, 0); return {{"jalr",{"zero","0(ra)"}}}; }
    if (op == "jr") { count(a, 1); getreg(a[0]); return {{"jalr",{"zero","0("+a[0]+")"}}}; }
    if (op == "beqz" || op == "bnez" || op == "bltz" || op == "bgez" || op == "bgtz" || op == "blez") {
        count(a, 2);
        string s = op == "beqz" ? "beq" : op == "bnez" ? "bne" :
                   op == "bltz" || op == "bgtz" ? "blt" : "bge";
        if (op == "bgtz" || op == "blez") return {{s,{"zero",a[0],a[1]}}};
        return {{s,{a[0],"zero",a[1]}}};
    }
    if (op == "bgt" || op == "ble" || op == "bgtu" || op == "bleu") {
        count(a, 3);
        string s = op == "bgt" ? "blt" : op == "ble" ? "bge" : op == "bgtu" ? "bltu" : "bgeu";
        return {{s,{a[1],a[0],a[2]}}};
    }
    if (op == "csrr") { count(a, 2); return {{"csrrs",{a[0],a[1],"zero"}}}; }
    if (op == "csrw" || op == "csrs" || op == "csrc" || op == "csrsi" || op == "csrci") {
        count(a, 2);
        string s = op == "csrw" ? "csrrw" : op == "csrs" ? "csrrs" : op == "csrc" ? "csrrc" :
                   op == "csrsi" ? "csrrsi" : "csrrci";
        return {{s,{"zero",a[0],a[1]}}};
    }
    return {{op,a}};
}

void emit(vector<unsigned char> &v, ll x, int w) {
    for (int i = 0; i < w; i++) v.push_back((uint(x) >> (i*8)) & 255);
}
void pass2() {
    for (auto &t: code) {
        line_num = t.num;
        if (meta(t.op) || t.sec == 2) continue;
        ll pc = base[t.sec] + t.pos;
        auto &out = buf[t.sec];
        if ((ll)out.size() != t.pos) fail("location counter mismatch");
        vector<unsigned char> v;
        if (t.op[0] == '.') {
            int w = width(t.op);
            if (w) {
                if (pc % w) warnings.push_back("line " + to_string(t.num) + ": unaligned " + t.op);
                for (auto &a: t.a) emit(v, check(expr(a), -(1LL << (8*w-1)), (1LL << (8*w))-1, t.op), w);
            }
            else if (t.op == ".ascii" || t.op == ".asciz") {
                for (auto &a: t.a) {
                    string s = unquote(a, '"');
                    v.insert(v.end(), s.begin(), s.end());
                    if (t.op == ".asciz") v.push_back(0);
                }
            }
            else v.resize((size_t)t.sz);
            for (int i = 0; i < (int)v.size(); i += 4) {
                string s;
                for (int j = i; j < min(i+4, (int)v.size()); j++) s += hexstr(v[j], 2) + " ";
                s.resize(12, ' ');
                listing.push_back({pc+i, s + (i ? "" : trim(t.src))});
            }
        }
        else {
            if (pc % 4) fail("instruction address is not 4-byte aligned");
            auto ins = expand(t.op, t.a, pc);
            for (auto &[op,a]: ins) {
                ll at = pc + (ll)v.size();
                uint word = encode(op, a, at);
                string s = hexstr(word) + "    " + (v.empty() ? trim(t.src) : "") + "    [" + op;
                for (int i = 0; i < (int)a.size(); i++) s += (i ? ", " : " ") + a[i];
                listing.push_back({at, s + "]"});
                emit(v, word, 4);
            }
        }
        if ((ll)v.size() != t.sz) fail("pass size mismatch");
        out.insert(out.end(), v.begin(), v.end());
    }
}
string make_listing() {
    sort(listing.begin(), listing.end());
    ostringstream out;
    out << "ADDRESS    MACHINE / DATA    SOURCE [expanded]\n";
    for (auto &[pc,s]: listing) out << hexstr(pc) << "   " << s << '\n';
    if (base[1] != TEXT_START + sz[0]) out << hexstr(TEXT_START+sz[0]) << "   "
        << base[1]-TEXT_START-sz[0] << " bytes zero padding before .data\n";
    out << "\nSYMBOLS\n";
    for (auto &[s,t]: db) out << left << setw(24) << setfill(' ') << s << ' '
        << hexstr(symbol(s, nullptr)) << ' ' << (t.sec < 0 ? '=' : "TDB"[t.sec])
        << (global.count(s) ? " G" : "") << '\n';
    return out.str();
}

int main(int argc, char **argv) {
    namespace fs = filesystem;
    try {
        fs::path src, out;
        bool lst = true;
        for (int i = 1; i < argc; i++) {
            string s = argv[i];
            if (s == "-o") {
                if (++i == argc) fail("missing output path");
                out = argv[i];
            }
            else if (s == "--no-listing") lst = false;
            else if (!s.empty() && s[0] == '-') fail("unknown option: " + s);
            else if (src.empty()) src = s;
            else fail("only one input file is supported");
        }
        if (src.empty()) fail("input file required");
        if (out.empty()) out = src, out.replace_extension(".bin");
        fs::path report = out; report.replace_extension(".lst");
        if (fs::weakly_canonical(src) == fs::weakly_canonical(out) ||
            (lst && (fs::weakly_canonical(src) == fs::weakly_canonical(report) ||
                     fs::weakly_canonical(out) == fs::weakly_canonical(report)))) fail("input/output paths overlap");
        ifstream in(src, ios::binary);
        if (!in) fail("cannot open input: " + src.string());
        init(); read_source(in); pass1(); pass2();
        line_num = 0;
        string text = make_listing();
        vector<unsigned char> image = buf[0];
        image.resize((size_t)(base[1]-TEXT_START));
        image.insert(image.end(), buf[1].begin(), buf[1].end());
        if (!out.parent_path().empty()) fs::create_directories(out.parent_path());
        if (lst) {
            ofstream f(report, ios::binary);
            if (!f || !(f << text) || !f.flush()) fail("cannot write listing");
        }
        ofstream f(out, ios::binary);
        if (!f || !f.write((const char *)image.data(), (streamsize)image.size()) || !f.flush()) fail("cannot write binary");
        for (auto &s: warnings) cerr << "warning: " << s << '\n';
        cout << out.string() << ": " << image.size() << " bytes\n";
    }
    catch (const exception &e) {
        cerr << "error: ";
        if (line_num) cerr << "line " << line_num << ": ";
        cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
