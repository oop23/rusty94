"""Every version of the game from one source with one command:  python tools/build_all.py [pc vita n3ds android linux] [--native] [--release]

No names: all of them. --native: only compile and link (a quick look whether everything still builds). --release: afterwards everything
goes under its published names to warsztat/wydania/dist-wydanie-<version> (tools/pack_release.py). Each platform is a folder in platforms/ and a script
here; a new machine is a new folder, a new script and a line below (docs/JEDNA_BAZA.md). The PC comes first: its data feed the others."""
import os, shutil, subprocess, sys, time
import concurrent.futures as cf
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pack_common import ROOT, VERSION, NOWIN

PY = sys.executable
GIT = shutil.which("git") or ""
BASH = next((p for p in (os.path.join(os.path.dirname(os.path.dirname(GIT)), "bin", "bash.exe"),
                         os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(GIT))), "bin", "bash.exe")) if os.path.exists(p)), "bash")   # Windows has another bash (WSL)
STEPS = {
    "pc": [BASH, "tools/make_dist.sh", "warsztat/wydania/dist-" + VERSION],
    "vita": [PY, "tools/build_vita.py"],
    "n3ds": [PY, "tools/build_n3ds.py"],
    "android": [PY, "tools/build_android.py"],
    "linux": [PY, "tools/build_linux.py"],
    "web": [PY, "tools/build_web.py"],
}
FED_BY_PC = ("vita", "android", "linux")       # they take the data, the licences and the list of changes from the folder of the PC


def build(name, native):
    t = time.time()
    env = dict(os.environ, PYTHONIOENCODING="utf-8", ZIG_GLOBAL_CACHE_DIR=os.path.join(ROOT, "warsztat/narzedzia/tools_ext", "zig_dl", "cache"))
    log = os.path.join(ROOT, "warsztat/porty/dist-vita", "build_" + name + ".log")
    with open(log, "w", encoding="utf-8") as f:
        rc = subprocess.run(STEPS[name] + (["--native"] if native and name != "pc" else []), cwd=ROOT, env=env, stdout=f, stderr=subprocess.STDOUT, creationflags=NOWIN).returncode
    print(f"{'ok ' if rc == 0 else 'BAD'} {name:8} {time.time() - t:4.0f} s" + ("" if rc == 0 else "  see " + log), flush=True)
    return rc == 0


def main():
    native = "--native" in sys.argv
    names = [a for a in sys.argv[1:] if not a.startswith("--")] or list(STEPS)
    if bad := [n for n in names if n not in STEPS]:
        sys.exit("no such platform: " + " ".join(bad) + "   (" + " ".join(STEPS) + ")")
    if not native and "pc" not in names and any(n in FED_BY_PC for n in names):
        names.insert(0, "pc")                    # otherwise a new program goes out with the data of the last PC build
    ok = build("pc", native) if "pc" in names else True
    rest = [n for n in names if n != "pc"]
    if ok:
        with cf.ThreadPoolExecutor(max_workers=2) as ex:              # each of them already uses several cores
            ok = all(list(ex.map(lambda n: build(n, native), rest)))
    if ok and "--release" in sys.argv:
        ok = subprocess.run([PY, "tools/pack_release.py"], cwd=ROOT, creationflags=NOWIN).returncode == 0
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
