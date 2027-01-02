#!/usr/bin/env python3
"""The game's data for one platform. The workshop (assets/) keeps raw .rgba, which all tools read and write; a package carries what
suits the machine. The engine (src/image_file.h) knows a picture by its first bytes, so nothing in the code changes.
    python tools/export_assets.py PLATFORM OUT/assets
Pictures: png   lossless, with a palette up to 256 colours (every fan of the game can edit it), checked byte for byte here
          r16c  16-bit RGBA5551 / RGBA4444, PackBits: loses the low bits of the colours, costs a slow processor next to nothing
          rgba  as it is
A new platform is a new line in PLATFORMS; 'todo' says what its package still lacks, and is printed."""
import os, shutil, struct, sys
from concurrent.futures import ThreadPoolExecutor
import io
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "assets")
SKIP = ("meta/cuts_base/", "rusty_icon.ico", "games/")   # only the tools and the exe's resource need these; other games: not finished yet (docs/TOTSUGEKI.md)
PLATFORMS = {
    "pc":   dict(pictures="png",  todo=""),               # Windows, Linux, Mac
    "n3ds": dict(pictures="r16c", todo="sounds rendered beforehand (BRR or PCM instead of SPC), one edition at a time, 400x240 layout"),
}


def read(p):
    b = open(p, "rb").read(); w, h = struct.unpack("<II", b[:8])
    return np.frombuffer(b, np.uint8, w * h * 4, 8).reshape(h, w, 4)


def png(a):
    h, w = a.shape[:2]; u, inv = np.unique(np.ascontiguousarray(a).view("<u4")[..., 0], return_inverse=True)
    f = io.BytesIO()
    if len(u) <= 256:
        c = u.view(np.uint8).reshape(-1, 4); order = np.argsort(c[:, 3], kind="stable")      # the see-through ones first: a short tRNS
        rank = np.empty(len(u), np.uint8); rank[order] = np.arange(len(u)); c = c[order]
        im = Image.fromarray(rank[inv.reshape(h, w)]); im.putpalette(c[:, :3].tobytes())
        opt = {} if c[:, 3].min() == 255 else dict(transparency=c[:, 3].tobytes().rstrip(b"\xff"))
        im.save(f, "PNG", optimize=True, bits=next(b for b in (1, 2, 4, 8) if len(u) <= 1 << b), **opt)
    else:
        Image.fromarray(a).save(f, "PNG", compress_level=9)
    back = np.asarray(Image.open(io.BytesIO(f.getvalue())).convert("RGBA"))
    assert back.shape == a.shape and (back == a).all(), "png is not the same picture"
    return f.getvalue()


def r16c(a):
    c = a.astype(np.uint16); al = c[..., 3]; four = bool(((al > 16) & (al < 240)).any())
    v = ((c[..., 0] >> 4) << 12 | (c[..., 1] >> 4) << 8 | (c[..., 2] >> 4) << 4 | al >> 4) if four else \
        ((c[..., 0] >> 3) << 11 | (c[..., 1] >> 3) << 6 | (c[..., 2] >> 3) << 1 | (al >= 128))
    v = v.astype("<u2").ravel(); out = [struct.pack("<4sIII", b"R16C", a.shape[1], a.shape[0], int(four))]
    edge = np.flatnonzero(v[1:] != v[:-1]) + 1; st = np.concatenate(([0], edge)); ln = np.diff(np.concatenate((st, [len(v)])))

    def plain(i, j):
        for k in range(i, j, 32768):
            m = min(j - k, 32768); out.append(struct.pack("<H", m - 1) + v[k:k + m].tobytes())
    at = 0
    for s, n in zip(st[ln >= 3].tolist(), ln[ln >= 3].tolist()):
        plain(at, s); at = s + n
        for k in range(0, n, 32768):
            out.append(struct.pack("<HH", 0x8000 | min(n - k, 32768) - 1, v[s]))
    plain(at, len(v))
    return b"".join(out)


ENCODE = {"png": png, "r16c": r16c}


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in PLATFORMS: sys.exit(__doc__ + "\nplatforms: " + ", ".join(PLATFORMS))
    prof, out = PLATFORMS[sys.argv[1]], os.path.abspath(sys.argv[2]); kind = prof["pictures"]
    if os.path.normcase(out).startswith(os.path.normcase(SRC)): sys.exit("the package must not go into the workshop's assets")
    files = [os.path.relpath(os.path.join(d, f), SRC).replace("\\", "/") for d, _, fs in os.walk(SRC) for f in fs]
    files = [f for f in files if not f.startswith(SKIP)]

    def one(f):
        s, base = os.path.join(SRC, f), f[:-5] if f.endswith(".rgba") else None
        d = os.path.join(out, f if base is None or kind == "rgba" else f"{base}.{kind}"); os.makedirs(os.path.dirname(d), exist_ok=True)
        if base is None or kind == "rgba": shutil.copyfile(s, d)
        else:
            with open(d, "wb") as o: o.write(ENCODE[kind](read(s)))
        return os.path.normcase(os.path.relpath(d, out)), os.path.getsize(s), os.path.getsize(d), base is not None
    with ThreadPoolExecutor(8) as ex: R = list(ex.map(one, files))
    made = {r[0] for r in R}; stems = {os.path.splitext(r[0])[0] for r in R if r[3]}; strange = []
    for d, _, fs in os.walk(out):                          # the same picture left from an earlier package in another format
        for f in fs:
            p = os.path.normcase(os.path.relpath(os.path.join(d, f), out))
            if p in made: continue
            if os.path.splitext(p)[0] in stems and p.endswith((".rgba", ".png", ".r16c")): os.remove(os.path.join(d, f))
            else: strange.append(p)
    pic = [r for r in R if r[3]]
    print(f"{sys.argv[1]}: {len(pic)} pictures {sum(r[1] for r in pic) / 1e6:.0f} -> {sum(r[2] for r in pic) / 1e6:.1f} MB ({kind}), {len(R) - len(pic)} other files {sum(r[2] for r in R if not r[3]) / 1e6:.0f} MB")
    if strange: print("not from the workshop, left alone:", ", ".join(strange[:20]))
    if prof["todo"]: print("this package still lacks:", prof["todo"])


if __name__ == "__main__":
    main()
