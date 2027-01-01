#!/usr/bin/env python3
"""Build Rusty: Western Reboot for PS Vita (eboot.bin, RustyVita.vpk)."""
import glob
import os
import struct
import subprocess
import sys
import time
import zipfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack_common
import sound_libs

REPO_ROOT = pack_common.ROOT
VITA_PORT = os.path.join(REPO_ROOT, "warsztat/porty/dist-vita")          # libraries, Live Area pictures, films, what is built (not in git)
DIST = os.path.join(REPO_ROOT, "warsztat/wydania/dist-" + pack_common.VERSION)
SDK = os.path.join(REPO_ROOT, "warsztat/porty/Vita_port", "tools_vita", "vitasdk")
SDK_BIN = os.path.join(SDK, "bin")
ARM_SYS = os.path.join(SDK, "arm-vita-eabi")
BUILD = os.path.join(VITA_PORT, "build_vita")
os.makedirs(BUILD, exist_ok=True)

CC = os.path.join(SDK_BIN, "arm-vita-eabi-gcc.exe")
CXX = os.path.join(SDK_BIN, "arm-vita-eabi-g++.exe")
AR = os.path.join(SDK_BIN, "arm-vita-eabi-ar.exe")
VITA_ELF_CREATE = os.path.join(SDK_BIN, "vita-elf-create.exe")
VITA_MAKE_FSELF = os.path.join(SDK_BIN, "vita-make-fself.exe")
VITA_MKSFOEX = os.path.join(SDK_BIN, "vita-mksfoex.exe")

ENV = os.environ.copy()
ENV["VITASDK"] = SDK
ENV["PATH"] = SDK_BIN + os.pathsep + ENV.get("PATH", "")

CPU_FLAGS = ["-O2", "-mcpu=cortex-a9", "-mfpu=neon", "-mtune=cortex-a9", "-Wno-psabi", "-ffunction-sections", "-fdata-sections"]
AUDIO_CPU_FLAGS = ["-O3", "-ffast-math", "-funroll-loops", "-mcpu=cortex-a9", "-mfpu=neon", "-mtune=cortex-a9", "-Wno-psabi", "-ffunction-sections", "-fdata-sections"]
TITLE_ID = "RSTY00001"
APP_TITLE = "Rusty: Western Reboot"
APP_VER = "01.00"


def run(cmd, cwd=None):
    r = subprocess.run(cmd, cwd=cwd, env=ENV, creationflags=pack_common.NOWIN, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode != 0:
        print("FAILED:", " ".join(cmd))
        print(r.stdout)
        sys.exit(r.returncode)
    return r.stdout


def needs_build(src, obj):
    return (not os.path.exists(obj)) or (os.path.getmtime(src) > os.path.getmtime(obj))


def compile_jobs(jobs):
    def one(j):
        cmd, src, obj = j
        if not needs_build(src, obj):
            return None
        t = time.time()
        r = subprocess.run(cmd, env=ENV, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        sound_libs.begun(obj, t)
        return (src, r.returncode, r.stdout)

    with ThreadPoolExecutor(max_workers=max(4, os.cpu_count() or 4)) as ex:
        results = list(ex.map(one, jobs))
    failed = False
    for res in results:
        if res is None:
            continue
        src, rc, out = res
        if rc != 0:
            print(f"[ERR] {src}:\n{out}")
            failed = True
        elif out.strip():
            print(f"[WARN] {os.path.basename(src)}:\n{out.strip()}")
    if failed:
        sys.exit(1)


def build_sound():
    """libsvgm, pmdmini and our cores (sound_libs.py): their objects"""
    obj_dir = os.path.join(BUILD, "obj_sound")
    os.makedirs(obj_dir, exist_ok=True)
    jobs, objs, heads = [], [], sound_libs.headers()
    for src, group, flags in sound_libs.units(console=True):
        o = os.path.join(obj_dir, group + "_" + os.path.basename(src) + ".o")
        if os.path.exists(o) and os.path.getmtime(o) < max(heads, os.path.getmtime(sound_libs.__file__)):
            os.remove(o)
        objs.append(o)
        jobs.append(([CXX if src.endswith(".cpp") else CC, *AUDIO_CPU_FLAGS, *flags, "-c", src, "-o", o], src, o))
    compile_jobs(jobs)
    return objs


def code_gap(elf):
    """Bytes between the end of the code segment and the start of the data segment of an ELF32 file."""
    with open(elf, "rb") as f:
        d = f.read(65536)
    off, = struct.unpack_from("<I", d, 28)
    size, num = struct.unpack_from("<HH", d, 42)
    seg = [struct.unpack_from("<8I", d, off + i * size) for i in range(num)]
    load = sorted((s[2], s[2] + s[5]) for s in seg if s[0] == 1)   # PT_LOAD: vaddr, end
    return load[1][0] - load[0][1]


def build_game(sound_objs):
    obj_dir = os.path.join(BUILD, "obj_game")
    os.makedirs(obj_dir, exist_ok=True)
    git_rev = subprocess.check_output(["git", "-C", REPO_ROOT, "rev-parse", "--short", "HEAD"], text=True).strip()
    inc = [
        f"-I{REPO_ROOT}/src",
        *sound_libs.GAME_INC,
        f"-I{REPO_ROOT}/third_party/stb",
        f"-I{ARM_SYS}/include",
        f"-I{ARM_SYS}/include/SDL2",
    ]
    defs = ["-DSVGM_STATIC", "-DNDEBUG", "-DRUSTY_ZLIB", f'-DRUSTY_GIT="{git_rev}-vita"']
    # the game itself and the pack of this machine: nothing else of ours
    srcs = sorted(glob.glob(f"{REPO_ROOT}/src/*.cpp") + glob.glob(f"{REPO_ROOT}/platforms/vita/*.cpp"))
    hdrs = glob.glob(f"{REPO_ROOT}/src/*.h") + glob.glob(f"{REPO_ROOT}/platforms/vita/*.h") + glob.glob(f"{REPO_ROOT}/platforms/common/*.inl") + glob.glob(f"{REPO_ROOT}/cores/*.h")
    max_hdr_mtime = max(os.path.getmtime(h) for h in hdrs)
    jobs = []
    objs = []
    for f in srcs:
        s = f
        o = os.path.join(obj_dir, os.path.basename(f) + ".o")
        objs.append(o)
        need = needs_build(s, o) or (max_hdr_mtime > os.path.getmtime(o))
        if need:
            # Remove stale obj so compile_jobs always runs it
            if os.path.exists(o):
                os.remove(o)
        jobs.append(([CXX, *CPU_FLAGS, "-std=c++17", "-Wall", "-Wno-unused-parameter", *defs, *inc, "-c", s, "-o", o], s, o))
    compile_jobs(jobs)

    elf = os.path.join(BUILD, "RustyVita.elf")
    velf = os.path.join(BUILD, "RustyVita.velf")
    eboot = os.path.join(BUILD, "eboot.bin")
    libs = [
        f"-L{ARM_SYS}/lib",
        *sound_objs,
        "-lSDL2", "-lz",
        "-lSceGxm_stub", "-lSceDisplay_stub", "-lSceCtrl_stub",
        "-lSceAppMgr_stub", "-lSceAppUtil_stub", "-lSceAudio_stub",
        "-lSceAudioIn_stub", "-lSceSysmodule_stub", "-lSceIofilemgr_stub",
        "-lSceCommonDialog_stub", "-lSceTouch_stub", "-lSceHid_stub",
        "-lSceMotion_stub", "-lScePower_stub", "-lSceProcessmgr_stub",
        "-lSceRtc_stub", "-lpthread", "-lm", "-lc",
    ]
    wraps = [
        "-Wl,--wrap=sceIoOpen",
        "-Wl,--wrap=sceIoClose",
        "-Wl,--wrap=sceIoRead",
        "-Wl,--wrap=sceIoLseek",
        "-Wl,--wrap=sceIoLseek32",
        "-Wl,--wrap=sceIoGetstat",
        "-Wl,--wrap=sceIoGetstatByFd",
    ]
    run([CXX, "-Wl,-q", "-Wl,--gc-sections", *wraps, *objs, *libs, "-o", elf])
    # vita-elf-create writes its module tables (about 3 KB) behind the code segment. When the code happens to end just below
    # the next 64 KB boundary they do not fit before the data and it dies with a heap error: move the code end past it.
    if code_gap(elf) < 8192:
        pad_c, pad_o = os.path.join(BUILD, "segment_pad.c"), os.path.join(BUILD, "segment_pad.o")
        with open(pad_c, "w") as f:
            f.write("const unsigned char kVitaSegmentPad[12288] = { 1 };\n")
        run([CC, *CPU_FLAGS, "-c", pad_c, "-o", pad_o])
        run([CXX, "-Wl,-q", "-Wl,--gc-sections", "-Wl,-u,kVitaSegmentPad", *wraps, *objs, pad_o, *libs, "-o", elf])
        print("Code segment padded, gap to data now", code_gap(elf), "bytes")
    run([VITA_ELF_CREATE, elf, velf])
    run([VITA_MAKE_FSELF, "-c", velf, eboot])
    print("Built eboot.bin:", os.path.getsize(eboot), "bytes")
    return eboot


def make_param_sfo():
    sfo = os.path.join(VITA_PORT, "sce_sys", "param.sfo")
    run([
        VITA_MKSFOEX,
        "-s", f"TITLE_ID={TITLE_ID}",
        "-s", f"APP_VER={APP_VER}",
        "-d", "ATTRIBUTE2=12",  # Enables extended RAM mode (+109MB on real PS Vita!)
        APP_TITLE,
        sfo,
    ])
    print("Built param.sfo:", sfo)
    return sfo


def build_assets_pak():
    assets_dir = os.path.join(DIST, "assets")
    if not os.path.isdir(assets_dir):
        sys.exit(f"Missing exported PC assets at {assets_dir}")
    brr_bin = pack_common.brr_pack(os.path.join(BUILD, "snes_brr.bin"))
    pak_path = os.path.join(BUILD, "assets.pak")

    entries = []
    for root, _, files in os.walk(assets_dir):
        for fn in sorted(files):
            full = os.path.join(root, fn)
            if os.path.relpath(full, assets_dir).startswith("launcher"): continue      # the launchers are for Windows
            rel = "assets/" + os.path.relpath(full, assets_dir).replace("\\", "/").lower()
            entries.append((rel, full, os.path.getsize(full)))
    films = os.path.join(VITA_PORT, "films")          # the logos as films: this processor is too slow to paint them live
    for fn in sorted(os.listdir(films)):
        full = os.path.join(films, fn)
        entries.append(("assets/west/" + fn.lower(), full, os.path.getsize(full)))
    entries.append(("assets/snes_brr.bin", brr_bin, os.path.getsize(brr_bin)))
    entries.sort(key=lambda x: x[0])

    # Check if existing pak is already up-to-date
    if os.path.exists(pak_path):
        pak_mtime = os.path.getmtime(pak_path)
        if all(os.path.getmtime(full) <= pak_mtime for _, full, _ in entries):
            print(f"Up-to-date: {pak_path} ({os.path.getsize(pak_path) / 1048576:.2f} MB, {len(entries)} files)")
            return pak_path

    t0 = time.time()
    index_size = sum(20 + len(rel.encode("utf-8")) for rel, _, _ in entries)
    header_size = 16
    data_off = (header_size + index_size + 63) & ~63

    # Assign 64-byte aligned offsets
    laid_out = []
    cur = data_off
    for rel, full, sz in entries:
        laid_out.append((rel, full, cur, sz))
        cur = (cur + sz + 63) & ~63

    with open(pak_path, "wb") as out:
        out.write(struct.pack("<4sIII", b"RPAK", 1, len(laid_out), index_size))
        for rel, _, off, sz in laid_out:
            rb = rel.encode("utf-8")
            out.write(struct.pack("<IQQ", len(rb), off, sz))
            out.write(rb)
        pad = data_off - out.tell()
        if pad > 0:
            out.write(b"\x00" * pad)
        for _, full, off, sz in laid_out:
            assert out.tell() == off
            with open(full, "rb") as src:
                while True:
                    chunk = src.read(1024 * 1024)
                    if not chunk:
                        break
                    out.write(chunk)
            next_off = (off + sz + 63) & ~63
            if next_off > off + sz:
                out.write(b"\x00" * (next_off - (off + sz)))

    print(f"Built {pak_path} ({os.path.getsize(pak_path) / 1048576:.2f} MB, {len(laid_out)} files) in {time.time() - t0:.1f}s")
    return pak_path


def pack_vpk(eboot, sfo, include_assets=True):
    vpk = os.path.join(VITA_PORT, "RustyVita.vpk")
    sce_sys = os.path.join(VITA_PORT, "sce_sys")
    pak_path = build_assets_pak() if include_assets else None

    t0 = time.time()
    stored_exts = {".png", ".ogg", ".jpg", ".jpeg", ".mp3", ".7z", ".zip", ".pak"}
    with zipfile.ZipFile(vpk, "w", allowZip64=True) as zf:
        zf.write(eboot, "eboot.bin", compress_type=zipfile.ZIP_DEFLATED)
        for root, _, files in os.walk(sce_sys):
            for fn in sorted(files):
                full = os.path.join(root, fn)
                arc = "sce_sys/" + os.path.relpath(full, sce_sys).replace("\\", "/")
                ext = os.path.splitext(fn)[1].lower()
                zf.write(full, arc, compress_type=zipfile.ZIP_STORED if ext in stored_exts else zipfile.ZIP_DEFLATED)
        if pak_path:
            # Single sequential STORED archive: eliminates FAT32/VitaShell 1611-file slowdown on real PS Vita!
            zf.write(pak_path, "assets.pak", compress_type=zipfile.ZIP_STORED)
            print(f"Packed single archive assets.pak ({os.path.getsize(pak_path) / 1048576:.2f} MB) into {vpk}")
        for doc_name in ("LICENSES.txt", "CHANGELOG.txt"):
            doc_path = os.path.join(DIST, doc_name)
            if os.path.exists(doc_path):
                zf.write(doc_path, doc_name, compress_type=zipfile.ZIP_DEFLATED)
                print(f"Included {doc_name} ({os.path.getsize(doc_path)} bytes) in {vpk}")
    sz_mb = os.path.getsize(vpk) / (1024 * 1024)
    print(f"Created {vpk} ({sz_mb:.2f} MB, total {len(zipfile.ZipFile(vpk).namelist())} entries) in {time.time() - t0:.1f}s")
    return vpk


def main():
    t0 = time.time()
    skip_vpk = "--no-vpk" in sys.argv or "--native" in sys.argv
    fast_vpk = "--code-only" in sys.argv
    eboot = build_game(build_sound())
    if not os.path.exists(os.path.join(VITA_PORT, "sce_sys", "icon0.png")):
        run([sys.executable, os.path.join(REPO_ROOT, "tools", "make_livearea.py")])
    sfo = make_param_sfo()
    if not skip_vpk:
        pack_vpk(eboot, sfo, include_assets=not fast_vpk)
    print(f"Total Vita build time: {time.time() - t0:.1f}s")


if __name__ == "__main__":
    main()
