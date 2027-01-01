"""What the packs of several machines share."""
import glob, os, re, subprocess, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VERSION = re.search(r'RUSTY_VERSION\s+"([^"]+)"', open(os.path.join(ROOT, "src", "version.h"), encoding="utf-8").read()).group(1)
NOWIN = 0x08000000 if os.name == "nt" else 0


def game_exe():
    """The newer of the two: the release of this version, the trial build."""
    return max((p for p in (os.path.join(ROOT, f"warsztat/wydania/dist-{VERSION}", "RustyWesternReboot.exe"), os.path.join(ROOT, "warsztat/proby/RustyTest2.exe")) if os.path.exists(p)), key=os.path.getmtime)


def brr_sounds(pairs, rate=32000):
    """Recorded effects (wav) as NAME.brr, 9 bytes for 16 dots, one channel: src/brr.h. Returns how many were made anew."""
    todo = [(a, b) for a, b in pairs if not os.path.exists(b) or os.path.getmtime(b) < os.path.getmtime(a)]
    if not todo:
        return 0
    with tempfile.TemporaryDirectory() as tmp:
        lines = []
        for k, (a, b) in enumerate(todo):
            os.makedirs(os.path.dirname(b), exist_ok=True)
            raw = os.path.join(tmp, f"{k}.raw")
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", a, "-ar", str(rate), "-ac", "1", "-f", "s16le", raw], check=True, creationflags=NOWIN)
            lines.append(f"{rate} {raw} {b}.part")
        lists = [os.path.join(tmp, f"list{q}") for q in range(6)]
        for q, name in enumerate(lists):
            with open(name, "w") as f:
                f.write("\n".join(lines[q::6]) + "\n")
        run = [subprocess.Popen([game_exe(), "--smoke-test"], cwd=ROOT, creationflags=NOWIN, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", RUSTY_PACK_SOUNDS=n, RUSTY_CFG=n + ".cfg", RUSTY_SAVE=n + ".sav")) for n in lists]
        for p in run:
            p.wait()
        for a, b in todo:
            if not os.path.exists(b + ".part"):
                raise SystemExit("not packed: " + a + " (spaces in the path, or an old " + game_exe() + "?)")
            os.replace(b + ".part", b)
    return len(todo)


def brr_pack(out):
    """The effects of UltimaChip R as samples of the S-DSP: too slow a job for a console at its start, so the game on the PC does it."""
    wavs = [p for d in ("sfx_snes", "sfx_pc98") for p in glob.glob(os.path.join(ROOT, "assets", d, "*.wav"))] + [os.path.join(ROOT, "src", "snes_sfx.cpp")]
    if os.path.exists(out) and all(os.path.getmtime(p) <= os.path.getmtime(out) for p in wavs):
        return out
    exe = game_exe()
    part = out + ".part"
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", RUSTY_WRITE_BRR=part, RUSTY_CFG=out + ".cfg", RUSTY_SAVE=out + ".sav")
    subprocess.run([exe, "--smoke-test"], cwd=ROOT, env=env, creationflags=NOWIN, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not os.path.exists(part):
        raise SystemExit("the game wrote no S-DSP samples: is " + exe + " of this source?")
    os.replace(part, out)
    for p in (out + ".cfg", out + ".sav"):
        if os.path.exists(p):
            os.remove(p)
    print("S-DSP samples:", os.path.getsize(out) // 1024, "KB")
    return out
