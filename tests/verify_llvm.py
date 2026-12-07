"""Optional independent encoding check. Requires clang and llvm-objcopy on PATH."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
exe = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else root/"assembler"
clang, objcopy = shutil.which("clang"), shutil.which("llvm-objcopy")
if not clang or not objcopy:
    print("SKIP: clang and llvm-objcopy are required")
    sys.exit(77)

with tempfile.TemporaryDirectory() as temp:
    p = Path(temp)
    src = p/"real.s"
    src.write_text(".option norvc\n.option norelax\n"+(root/"tests/real.s").read_text())
    subprocess.run([clang,"--target=riscv32","-march=rv32im_zicsr","-mabi=ilp32",
                    "-c",str(src),"-o",str(p/"real.o")],check=True)
    subprocess.run([objcopy,"-O","binary","--only-section=.text",str(p/"real.o"),str(p/"llvm.bin")],check=True)
    subprocess.run([str(exe),str(root/"tests/real.s"),"-o",str(p/"ours.bin")],check=True)
    ours, ref = (p/"ours.bin").read_bytes(), (p/"llvm.bin").read_bytes()
    if ours != ref:
        for i in range(0,min(len(ours),len(ref)),4):
            if ours[i:i+4] != ref[i:i+4]:
                print(f"mismatch at +{i:#x}: ours={ours[i:i+4].hex()} llvm={ref[i:i+4].hex()}")
        raise SystemExit("FAIL: encoding differs from LLVM")
    print(f"PASS: 56 instructions / {len(ref)} bytes match LLVM")
