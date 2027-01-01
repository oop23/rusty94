#!/usr/bin/env python3
"""New Nintendo 3DS: src/ and platforms/n3ds/ -> warsztat/porty/N3DSPort/RustyN3DS.3dsx, with the data in warsztat/porty/N3DSPort/romfs inside.
Toolchain, sound libraries and the packed data stay in warsztat/porty/N3DSPort/ (tools: pack_n3ds_assets.py). --native: only compile and link."""
import concurrent.futures, glob, os, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORT = os.path.join(ROOT, "warsztat/porty/N3DSPort")
DKP = os.path.join(PORT, "tools_3ds", "devkitPro")
BIN = os.path.join(DKP, "devkitARM", "bin")
OUT = os.path.join(PORT, "build_n3ds")     # objects
NOWIN = 0x08000000 if os.name == "nt" else 0
ENV = dict(os.environ, DEVKITPRO=DKP.replace("\\", "/"), DEVKITARM=os.path.join(DKP, "devkitARM").replace("\\", "/"), PATH=BIN + os.pathsep + os.environ.get("PATH", ""))

ARCH = "-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft".split()
sys.path.insert(0, os.path.join(ROOT, "tools"))
import sound_libs
DEFS = ["-D__3DS__", "-DNDEBUG"] + os.environ.get("RUSTY_DEFS", "").split()
INCS = ["-I" + os.path.join(ROOT, p) for p in ("platforms/n3ds", "src")] + ["-I" + os.path.join(DKP, "libctru", "include")]

GAME = sorted(glob.glob(os.path.join(ROOT, "src", "*.cpp")) + glob.glob(os.path.join(ROOT, "platforms", "n3ds", "*.cpp")))
LIBS = {src: flags for src, group, flags in sound_libs.units(console=True)}


def run(cmd):
    return subprocess.run(cmd, env=ENV, capture_output=True, text=True, creationflags=NOWIN)


def compile_one(src):
    game, path = src not in LIBS, src
    obj = os.path.join(OUT, os.path.relpath(path, ROOT).replace("\\", "/").replace("/", "_") + ".o")
    if os.path.exists(obj):
        t = os.path.getmtime(obj)
        heads = [f for d in ("src/*.h", "platforms/n3ds/*.h", "platforms/common/*", "cores/*.h") for f in glob.glob(os.path.join(ROOT, d))] if game else []
        if all(os.path.getmtime(f) <= t for f in [path] + heads) and (game or sound_libs.headers() <= t):
            return src, obj, ""
    if path.endswith(".cpp"):
        warn = ["-Wall", "-Wno-unused-parameter", "-Wno-sign-compare"] if game else []
        cmd = ["arm-none-eabi-g++", "-std=gnu++17", "-fno-rtti", "-fno-exceptions"] + warn
    else:
        cmd = ["arm-none-eabi-gcc"]
    cmd[0] = os.path.join(BIN, cmd[0] + ".exe")
    t = time.time()
    res = run(cmd + ["-O3", "-ffast-math", "-funroll-loops", "-c", path, "-o", obj] + ARCH + DEFS + (INCS + sound_libs.GAME_DEF + sound_libs.GAME_INC if game else LIBS[src]))
    if res.returncode:
        return src, None, res.stderr
    sound_libs.begun(obj, t)
    return src, obj, res.stderr


def main():
    os.makedirs(OUT, exist_ok=True)
    print("3DS: compiling", flush=True)
    objs, bad = [], False
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as ex:
        for src, obj, msg in ex.map(compile_one, GAME + list(LIBS)):
            if msg:
                print(("ERROR " if obj is None else "note ") + os.path.relpath(src, ROOT) if os.path.isabs(src) else src, "\n" + msg, flush=True)
            bad |= obj is None
            objs.append(obj)
    if bad:
        return 1
    elf = os.path.join(PORT, "RustyN3DS.elf")
    res = run([os.path.join(BIN, "arm-none-eabi-g++.exe"), "-specs=3dsx.specs", *ARCH, *objs, f"-L{DKP}/libctru/lib", "-lcitro2d", "-lcitro3d", "-lctru", "-lm", "-o", elf])
    if res.returncode:
        print("ERROR linking\n" + res.stderr)
        return 1
    if "--native" in sys.argv:
        print("3DS: linked", elf)
        return 0
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import pack_n3ds_assets
    pack_n3ds_assets.main()
    smdh = os.path.join(PORT, "RustyN3DS.smdh")
    tools = os.path.join(DKP, "tools", "bin")
    icon = os.path.join(ROOT, "platforms", "n3ds", "icon_48x48.png")
    res = run([os.path.join(tools, "smdhtool.exe"), "--create", "Rusty: Western Reboot", "Gothic Action Platformer (90s WEST / PC-98)", "C-Lab / Western Reboot", icon, smdh])
    if res.returncode:
        print(res.stderr + res.stdout)
        return 1
    out = os.path.join(PORT, "RustyN3DS.3dsx")
    res = run([os.path.join(tools, "3dsxtool.exe"), elf, out, f"--smdh={smdh}", f"--romfs={os.path.join(PORT, 'romfs')}"])
    if res.returncode:
        print(res.stderr + res.stdout)
        return 1
    print(f"3DS: {out} {os.path.getsize(out) / 1048576:.1f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
