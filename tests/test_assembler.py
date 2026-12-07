from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
EXE = Path(sys.argv.pop(1)).resolve() if len(sys.argv) > 1 else ROOT / "assembler"
if not EXE.exists() and EXE.with_suffix(".exe").exists():
    EXE = EXE.with_suffix(".exe")


def signed(x, bits):
    return (x ^ (1 << (bits - 1))) - (1 << (bits - 1))


def words(data):
    return list(struct.unpack("<" + "I" * (len(data) // 4), data))


def b_imm(w):
    return signed(((w >> 31) << 12) | (((w >> 7) & 1) << 11) |
                  (((w >> 25) & 63) << 5) | (((w >> 8) & 15) << 1), 13)


def j_imm(w):
    return signed(((w >> 31) << 20) | (((w >> 12) & 255) << 12) |
                  (((w >> 20) & 1) << 11) | (((w >> 21) & 1023) << 1), 21)


def symbols(report):
    ans = {}
    for row in report.split("\nSYMBOLS\n", 1)[1].splitlines():
        a = row.split()
        ans[a[0]] = int(a[1], 16)
    return ans


def execute(data, limit=10000):
    """Small execution check for the arithmetic/control-flow integration case."""
    r = [0] * 32
    mem = bytearray(data)
    pc = 0x10000
    for _ in range(limit):
        w = struct.unpack_from("<I", mem, pc - 0x10000)[0]
        op, rd, f, rs, rt = w & 127, (w >> 7) & 31, (w >> 12) & 7, (w >> 15) & 31, (w >> 20) & 31
        nxt, imm = pc + 4, signed(w >> 20, 12)
        if w == 0x00100073:
            return r, mem
        if op == 0x37:
            r[rd] = w & 0xfffff000
        elif op == 0x17:
            r[rd] = pc + (w & 0xfffff000)
        elif op == 0x13 and f == 0:
            r[rd] = r[rs] + imm
        elif op == 0x13 and f == 4:
            r[rd] = r[rs] ^ (imm & 0xffffffff)
        elif op == 0x33 and f == 0:
            if w >> 25 == 1:
                r[rd] = r[rs] * r[rt]
            else:
                r[rd] = r[rs] - r[rt] if w >> 25 == 32 else r[rs] + r[rt]
        elif op == 3 and f == 2:
            r[rd] = struct.unpack_from("<I", mem, r[rs] + imm - 0x10000)[0]
        elif op == 0x23 and f == 2:
            off = signed(((w >> 25) << 5) | ((w >> 7) & 31), 12)
            struct.pack_into("<I", mem, r[rs] + off - 0x10000, r[rt])
        elif op == 0x63:
            a, b = r[rs], r[rt]
            ok = {0: a == b, 1: a != b, 4: signed(a, 32) < signed(b, 32),
                  5: signed(a, 32) >= signed(b, 32), 6: a < b, 7: a >= b}[f]
            if ok:
                nxt = pc + b_imm(w)
        elif op == 0x6f:
            r[rd], nxt = pc + 4, pc + j_imm(w)
        elif op == 0x67:
            dest = (r[rs] + imm) & ~1
            r[rd], nxt = pc + 4, dest
        else:
            raise AssertionError(f"unexpected instruction {w:08X} at {pc:08X}")
        r[rd] &= 0xffffffff
        r[0] = 0
        pc = nxt
    raise AssertionError("execution limit reached")


class AssemblerTest(unittest.TestCase):
    def run_source(self, source, good=True, opts=()):
        with tempfile.TemporaryDirectory() as temp:
            p = Path(temp)
            src, out = p / "test.s", p / "test.bin"
            src.write_text(source, encoding="utf-8")
            run = subprocess.run([str(EXE), str(src), "-o", str(out), *opts],
                                 capture_output=True, text=True)
            if not good:
                self.assertEqual(run.returncode, 1, run.stderr)
                self.assertFalse(out.exists())
                self.assertFalse(out.with_suffix(".lst").exists())
                self.assertIn("error:", run.stderr)
                return run.stderr
            self.assertEqual(run.returncode, 0, run.stderr)
            report = out.with_suffix(".lst")
            return out.read_bytes(), report.read_text(encoding="utf-8") if report.exists() else "", run.stderr

    def test_known_words(self):
        src = "sw t0, 8(sp)\nbeq a0, a1, +8\nnop\nret\n"
        data, _, _ = self.run_source(src)
        self.assertEqual(words(data), [0x00512423, 0x00b50463, 0x13, 0x8067])

    def test_all_56_real_instructions(self):
        src = (ROOT / "tests/real.s").read_text()
        data, _, _ = self.run_source(src)
        w = words(data)
        self.assertEqual(len(w), 56)
        r = [(0,0),(0,32),(1,0),(2,0),(3,0),(4,0),(5,0),(5,32),(6,0),(7,0)]
        r += [(i,1) for i in range(8)]
        for x, (f,g) in zip(w[:18], r):
            self.assertEqual((x & 127, (x >> 7) & 31, (x >> 12) & 7,
                              (x >> 15) & 31, (x >> 20) & 31, x >> 25), (0x33,1,f,2,3,g))
        for x, f in zip(w[18:24], [0,2,3,4,6,7]):
            self.assertEqual((x & 127, (x >> 7) & 31, (x >> 12) & 7,
                              (x >> 15) & 31, signed(x >> 20,12)), (0x13,1,f,2,-7))
        for x, (f,v) in zip(w[24:27], [(1,31),(5,31),(5,1055)]):
            self.assertEqual((x & 127, (x >> 12) & 7, x >> 20), (0x13,f,v))
        for x, f in zip(w[27:32], [0,1,2,4,5]):
            self.assertEqual((x & 127, (x >> 7) & 31, (x >> 12) & 7,
                              (x >> 15) & 31, signed(x >> 20,12)), (3,1,f,2,-7))
        self.assertEqual(w[32], 0xff9100e7)
        for x, f in zip(w[33:36], [0,1,2]):
            off = signed(((x >> 25) << 5) | ((x >> 7) & 31), 12)
            self.assertEqual((x & 127, (x >> 12) & 7, (x >> 15) & 31,
                              (x >> 20) & 31, off), (0x23,f,2,3,-7))
        for x, f in zip(w[36:42], [0,1,4,5,6,7]):
            self.assertEqual((x & 127, (x >> 12) & 7, (x >> 15) & 31,
                              (x >> 20) & 31, b_imm(x)), (0x63,f,2,3,-4))
        self.assertEqual(w[42:48], [0xabcde0b7, 0x12345097, 0xffdff0ef,
                                          0x73, 0x100073, 0x0ff0000f])
        for x, f in zip(w[48:54], [1,2,3,5,6,7]):
            self.assertEqual((x & 127, (x >> 7) & 31, (x >> 12) & 7,
                              (x >> 15) & 31, x >> 20), (0x73,1,f,2 if f<5 else 31,0x300))
        self.assertEqual(w[54:56], [0x30200073, 0x10500073])

    def test_li_boundaries_and_random(self):
        rng = random.Random(20261207)
        values = [-2147483648,-4097,-4096,-2049,-2048,-1,0,2047,2048,4095,
                  4096,0x12345fff,0x7fffffff,0x80000000,0xffffffff]
        values += [rng.randrange(-2147483648, 4294967296) for _ in range(300)]
        for n in values:
            with self.subTest(value=n):
                data, _, _ = self.run_source(f"li a0, {n}\nebreak\n")
                r, _ = execute(data)
                self.assertEqual(r[10], n & 0xffffffff)
                w = words(data)
                self.assertEqual(w[1 if -2048 <= n <= 2047 else 2], 0x100073)

    def test_la_and_call_execution(self):
        src = ".text\nli sp, _stack_top\nla s0, value\nli a0, 7\ncall square\n"
        src += "sw a0, (s0)\nli t0, 3\nloop: addi a0, a0, 2\naddi t0,t0,-1\nbnez t0,loop\nebreak\n"
        src += "square: mul a0,a0,a0\nret\n.data\nvalue: .word 0\n"
        data, report, _ = self.run_source(src)
        r, mem = execute(data)
        self.assertEqual(r[10], 55)
        self.assertEqual(r[2], 0x40000)
        at = symbols(report)["value"] - 0x10000
        self.assertEqual(struct.unpack_from("<I", mem, at)[0], 49)

    def test_la_signed_low_carry(self):
        for n in [0,2028,2032,2036,2040,2044,4096,8188]:
            src = f"la a0, item\nebreak\n.data\n.space {n}\nitem: .word 0\n"
            data, report, _ = self.run_source(src)
            r, _ = execute(data)
            self.assertEqual(r[10], symbols(report)["item"])
        data, report, _ = self.run_source("start: nop\nla a0,start\nebreak\n")
        r, _ = execute(data)
        self.assertEqual(r[10], symbols(report)["start"])

    def test_branch_and_jump_boundaries(self):
        rng = random.Random(56)
        for kind, ends, dec in [("beq x1,x2,",[-4096,4094],b_imm),
                                ("jal ra,",[-1048576,1048574],j_imm)]:
            for n in ends + [rng.randrange(ends[0]//2,ends[1]//2+1)*2 for _ in range(40)]:
                data, _, _ = self.run_source(kind+str(n)+"\n")
                self.assertEqual(dec(words(data)[0]), n)

    def test_section_layout_and_bss(self):
        src = ".data\na: .byte 7\n.text\n_start: nop\n.data\n.align 2\np: .word _start, _bss_end\n"
        src += ".bss\nb: .space 17\n.align 4\nc: .space 3\n.text\nret\n.globl _start\n"
        data, report, _ = self.run_source(src)
        sy = symbols(report)
        self.assertEqual((sy["a"],sy["p"],sy["b"],sy["c"],sy["_bss_end"]),
                         (0x10010,0x10014,0x10020,0x10040,0x10043))
        self.assertEqual(len(data), 28)
        self.assertEqual(data[8:16], bytes(8))
        self.assertEqual(data[16:20], b"\x07\0\0\0")
        self.assertEqual(struct.unpack_from("<II",data,20), (0x10000,0x10043))
        self.assertRegex(report, r"_start\s+00010000 T G")

    def test_absolute_alignment_above_16(self):
        data, report, _ = self.run_source("nop\n.data\n.align 12\nitem: .word 9\n")
        self.assertEqual(symbols(report)["item"], 0x11000)
        self.assertEqual(len(data), 0x1004)
        self.assertEqual(data[16:0x1000], bytes(0x1000-16))

    def test_forward_li_and_equ(self):
        data, report, _ = self.run_source("li a0,item\n.equ B,A+1\n.equ A,4\nli a1,B\nebreak\nitem: nop\n")
        r, _ = execute(data)
        self.assertEqual(r[10], symbols(report)["item"])
        self.assertEqual(r[11], 5)

    def test_strings_comments_and_expressions(self):
        src = '.equ IRQ,16\nli a0,(1<<IRQ)|(1<<18)\nli a1, -\'a\'+10\nebreak\n.data\n'
        src += '.byte 1+2*3, (1+2)*3, 100/4%6, 8>>1+1, ~0&255, 5^3\n'
        src += '.ascii "#:,()", "\\n\\t\\0\\\\\\\"\\r\\b", "\\x41\\101" # comment\n'
        src += '.asciz "end"\n'
        data, report, _ = self.run_source(src)
        r, _ = execute(data)
        self.assertEqual(r[10], 0x50000)
        self.assertEqual(r[11], (-87)&0xffffffff)
        off = symbols(report)["_data_start"] - 0x10000
        self.assertEqual(data[off:], bytes([7,9,1,2,255,6]) + b'#:,()\n\t\0\\"\r\bAAend\0')

    def test_aliases(self):
        cases = {
            "mv a0,a1":"addi a0,a1,0", "not a0,a1":"xori a0,a1,-1",
            "neg a0,a1":"sub a0,zero,a1", "nop":"addi zero,zero,0",
            "j 8":"jal zero,8", "jal 8":"jal ra,8", "call 8":"jal ra,8",
            "jr a0":"jalr zero,0(a0)", "ret":"jalr zero,0(ra)",
            "beqz a0,8":"beq a0,zero,8", "bnez a0,8":"bne a0,zero,8",
            "bltz a0,8":"blt a0,zero,8", "bgtz a0,8":"blt zero,a0,8",
            "blez a0,8":"bge zero,a0,8", "bgez a0,8":"bge a0,zero,8",
            "bgt a0,a1,8":"blt a1,a0,8", "ble a0,a1,8":"bge a1,a0,8",
            "bgtu a0,a1,8":"bltu a1,a0,8", "bleu a0,a1,8":"bgeu a1,a0,8",
            "csrr a0,mstatus":"csrrs a0,mstatus,zero", "csrw mie,a0":"csrrw zero,mie,a0",
            "csrs mie,a0":"csrrs zero,mie,a0", "csrc mie,a0":"csrrc zero,mie,a0",
            "csrsi mstatus,8":"csrrsi zero,mstatus,8", "csrci mstatus,8":"csrrci zero,mstatus,8",
        }
        for a,b in cases.items():
            self.assertEqual(self.run_source(a+"\n")[0], self.run_source(b+"\n")[0], a)

    def test_register_and_csr_names(self):
        names = "zero ra sp gp tp t0 t1 t2 s0 s1 a0 a1 a2 a3 a4 a5 a6 a7 s2 s3 s4 s5 s6 s7 s8 s9 s10 s11 t3 t4 t5 t6".split()
        src = "\n".join(f"addi {r},x0,0" for r in names+["fp"])
        data, _, _ = self.run_source(src)
        self.assertEqual([(w>>7)&31 for w in words(data)[:33]], list(range(32))+[8])
        nums = {"mstatus":0x300,"mie":0x304,"mtvec":0x305,"mscratch":0x340,"mepc":0x341,
                "mcause":0x342,"mtval":0x343,"mip":0x344,"mhartid":0xf14}
        for s,n in nums.items():
            data,_,_ = self.run_source(f"csrr a0,{s}\n")
            self.assertEqual(words(data)[0]>>20, n)

    def test_data_boundaries(self):
        data, _, _ = self.run_source(".data\n.byte -128,255\n.half -32768,65535\n.align 2\n.word -2147483648,4294967295\n")
        self.assertEqual(data, b"\x80\xff\x00\x80\xff\xff\0\0" + struct.pack("<II",0x80000000,0xffffffff))

    def test_errors(self):
        bad = ["j missing", "a:nop\na:nop", ".equ A,1\nA:nop", ".equ TEXT_START,3",
               "addi a0,a0,2048", "addi a0,a0,-2049", "lw a0,4096(sp)",
               "slli a0,a0,32", "srai a0,a0,-1", "lui a0,1048576",
               "li a0,4294967296", "li a0,-2147483649", "beq a0,a1,4096",
               "beq a0,a1,-4098", "beq a0,a1,3", "jal ra,1048576", "jal ra,3",
               "add x32,a0,a1", "add a0,a1", "add a0,a1,a2,a3", "nop 1",
               "lw a0,sp", "csrrsi a0,mstatus,32", "csrrw a0,4096,a1",
               "fadd.s a0,a1,a2", ".section .text", ".bss\n.word 0", ".bss\nnop",
               ".data\nnop", ".space -1", ".align -1", ".byte 256", ".half -32769",
               ".word 4294967296", '.ascii "bad', '.ascii "\\q"', ".byte 'ab'",
               "li a0,(1+2", "li a0,1/0", "li a0,1<<64", "li a0,9223372036854775807+1",
               "li a0,3037000500*3037000500", ".equ A,B\n.equ B,A\nnop", ".global missing",
               "add a0,,a1", "addi a0,a0,12abc", ".byte 1\nnop"]
        for src in bad:
            with self.subTest(source=src):
                self.assertRegex(self.run_source(src+"\n",False), r"line \d+:")

    def test_cli(self):
        data, report, _ = self.run_source("nop\n", opts=("--no-listing",))
        self.assertEqual(report, "")
        self.assertEqual(words(data)[0], 0x13)
        with tempfile.TemporaryDirectory() as temp:
            p = Path(temp)/"same.s"
            p.write_text("nop\n")
            run = subprocess.run([str(EXE),str(p),"-o",str(p)],capture_output=True,text=True)
            self.assertEqual(run.returncode,1)
            self.assertEqual(p.read_text(),"nop\n")
            run = subprocess.run([str(EXE),str(p)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stderr)
            self.assertTrue(p.with_suffix(".bin").exists())

    def test_provided_examples(self):
        sizes = [716,796,884,2380]
        for i,size in enumerate(sizes,1):
            data, report, _ = self.run_source((ROOT/f"examples/asm_example{i}.s").read_text(encoding="utf-8"))
            self.assertEqual(len(data),size)
            self.assertEqual(symbols(report)["_start"],0x10000)


if __name__ == "__main__":
    unittest.main(verbosity=2)
