"""Compila el firmware de diagnostic:  python build.py   ->  build/yihua853d_diag.hex
Amb les pantalles:                  python build.py --display   ->  build/yihua853d_diag_DISPLAY.hex
Control complet (aire i soldador):  python build.py --control   ->  build/yihua853d_control.hex"""
import glob, os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, "build")
if sys.argv[1:] not in ([], ["--display"], ["--control"]):
    sys.exit(__doc__)
DISPLAY = sys.argv[1:] == ["--display"]
CONTROL = sys.argv[1:] == ["--control"]
NAME = os.path.join(OUT, "yihua853d_control" if CONTROL else "yihua853d_diag" + ("_DISPLAY" if DISPLAY else ""))

def find_gcc():
    local = glob.glob(os.path.join(ROOT, "tools", "**", "bin", "arm-none-eabi-gcc*"), recursive=True)
    local = [p for p in local if os.path.basename(p) in ("arm-none-eabi-gcc", "arm-none-eabi-gcc.exe")]
    gcc = local[0] if local else shutil.which("arm-none-eabi-gcc")
    if not gcc:
        sys.exit("No trobo arm-none-eabi-gcc (ni a tools/ ni al PATH). Mira README.md")
    return gcc

def run(*cmd):
    subprocess.run(cmd, check=True)

gcc = find_gcc()
tool = lambda n: gcc.replace("arm-none-eabi-gcc", "arm-none-eabi-" + n)
os.makedirs(OUT, exist_ok=True)
src = lambda f: os.path.join(ROOT, "src", f)
run(gcc, "-mcpu=cortex-m0plus", "-mthumb", "-std=gnu11", "-Os", "-g",
    "-ffreestanding", "-ffunction-sections", "-fdata-sections",
    "-Wall", "-Wextra", "-Werror",
    "-DDISPLAY=%d" % DISPLAY,
    "-isystem", os.path.join(ROOT, "vendor", "hdsc"),
    "-isystem", os.path.join(ROOT, "vendor", "cmsis"),
    src("control.c" if CONTROL else "main.c"), src("startup.c"),
    "-nostartfiles", "--specs=nano.specs", "-T", src("hc32l130j8.ld"),
    "-Wl,--gc-sections", "-Wl,-Map=" + NAME + ".map", "-o", NAME + ".elf")
run(tool("objcopy"), "-O", "ihex", NAME + ".elf", NAME + ".hex")
run(tool("objcopy"), "-O", "binary", NAME + ".elf", NAME + ".bin")
run(tool("size"), NAME + ".elf")
print("OK:", NAME + ".hex")
