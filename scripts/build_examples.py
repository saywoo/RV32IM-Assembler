from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
exe = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else root/"assembler"
if not exe.exists() and exe.with_suffix(".exe").exists():
    exe = exe.with_suffix(".exe")
for i in range(1,5):
    subprocess.run([str(exe),str(root/f"examples/asm_example{i}.s"),
                    "-o",str(root/f"output/asm_example{i}.bin")],check=True)
