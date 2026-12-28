"""Rebuild the locally generated source with the Windows VitaSDK."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent
SRC = ROOT / "source"
cc = "arm-vita-eabi-gcc"
if os.getenv("VITASDK"):
    os.environ["PATH"] = str(Path(os.environ["VITASDK"]) / "bin") + os.pathsep + os.environ["PATH"]
for tool in [cc, "arm-vita-eabi-size", "vita-elf-create", "vita-make-fself", "vita-mksfoex", "vita-pack-vpk"]:
    if not shutil.which(tool):
        raise SystemExit(f"Missing {tool}. Set VITASDK or add the SDK bin directory to PATH.")

def run(*args):
    subprocess.run(args, cwd=SRC, check=True)

def main():
    make = (SRC / "Makefile").read_text(encoding="utf-8").splitlines()
    def value(name):
        return next(line.split("=", 1)[1] for line in make if line.startswith(name + "="))
    flags = value("FLAGS").split() + ["-mtune=cortex-a9", "-DRBO_NATIVE"]
    native = next(line for line in make if "$(CCV) -O2" in line).split()[1:-4]
    libs = " ".join(line.split("=", 1)[1] for line in make if line.startswith("LIBS")).split()
    objects = ["runner.o"]
    objects += ["core/" + name + ".o" for name in "cpu hle win dx d3d dshow plm_impl movie_audio sched pe hooks".split()]
    objects += ["v2/" + name + ".o" for name in "vita2d vita2d_draw vita2d_texture utils".split()]
    objects += (SRC / "native/units.mk").read_text().split("=")[1].split()
    def compile_object(obj):
        settings = native if obj.startswith("native/") else flags
        run(cc, *settings, "-c", obj[:-1] + "c", "-o", obj)
    with ThreadPoolExecutor(int(os.getenv("JOBS", "4"))) as pool:
        list(pool.map(compile_object, objects))
    shaders = sorted("v2/" + p.name for p in (SRC / "v2").glob("*_gxp.o"))
    run(cc, "-Wl,-q,--gc-sections", "-o", "rbo.elf", *objects, *shaders, *libs)
    run("arm-vita-eabi-size", "rbo.elf")
    run("vita-elf-create", "rbo.elf", "rbo.velf")
    run("vita-make-fself", "-s", "-c", "rbo.velf", "eboot.bin")
    version = next(line for line in make if "APP_VER=" in line).split("APP_VER=")[1].split()[0]
    run("vita-mksfoex", "-s", "TITLE_ID=RBOEX3001", "-s", "APP_VER=" + version,
        "-d", "ATTRIBUTE2=12", "RBO - Vita", "param.sfo")
    assets = ["labels.bgra=labels.bgra", "guide.bgra=guide.bgra", "skills.bgra=skills.bgra",
              "v2/LICENSE.txt=vita2d-LICENSE.txt", "icon0.png=sce_sys/icon0.png",
              "pic0.png=sce_sys/pic0.png", "splash.rgba=splash.rgba", "CREDITS.txt=CREDITS.txt",
              "plmpeg-LICENSE.txt=plmpeg-LICENSE.txt",
              "livearea/template.xml=sce_sys/livearea/contents/template.xml",
              "livearea/bg.png=sce_sys/livearea/contents/bg.png",
              "livearea/startup.png=sce_sys/livearea/contents/startup.png"]
    run("vita-pack-vpk", "-s", "param.sfo", "-b", "eboot.bin",
        *(arg for entry in assets for arg in ("-a", entry)), "RBO-Vita.vpk")
    print(SRC / "RBO-Vita.vpk")

if __name__ == "__main__":
    main()
