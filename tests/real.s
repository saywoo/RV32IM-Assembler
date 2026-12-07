.text
add x1,x2,x3
sub x1,x2,x3
sll x1,x2,x3
slt x1,x2,x3
sltu x1,x2,x3
xor x1,x2,x3
srl x1,x2,x3
sra x1,x2,x3
or x1,x2,x3
and x1,x2,x3
mul x1,x2,x3
mulh x1,x2,x3
mulhsu x1,x2,x3
mulhu x1,x2,x3
div x1,x2,x3
divu x1,x2,x3
rem x1,x2,x3
remu x1,x2,x3
addi x1,x2,-7
slti x1,x2,-7
sltiu x1,x2,-7
xori x1,x2,-7
ori x1,x2,-7
andi x1,x2,-7
slli x1,x2,31
srli x1,x2,31
srai x1,x2,31
lb x1,-7(x2)
lh x1,-7(x2)
lw x1,-7(x2)
lbu x1,-7(x2)
lhu x1,-7(x2)
jalr x1,-7(x2)
sb x3,-7(x2)
sh x3,-7(x2)
sw x3,-7(x2)
beq x2,x3,-4
bne x2,x3,-4
blt x2,x3,-4
bge x2,x3,-4
bltu x2,x3,-4
bgeu x2,x3,-4
lui x1,0xabcde
auipc x1,0x12345
jal x1,-4
ecall
ebreak
fence
csrrw x1,mstatus,x2
csrrs x1,mstatus,x2
csrrc x1,mstatus,x2
csrrwi x1,mstatus,31
csrrsi x1,mstatus,31
csrrci x1,mstatus,31
mret
wfi
