"""Packs the disc of 1998: the game into DATA1.PAK, or the whole disc into one program (launcher/win98/pack.h reads both).

    python tools/pack_win98.py game-dir out.pak
    python tools/pack_win98.py game-dir out.exe SETUP.EXE        PACKAGE.EXE in front, SETUP.EXE as the first file
Solid, by Windows' own packer (LZMS, cabinet.dll) in pieces of 8 MB, four at a time; every piece has its checksum. Files of one kind lie
together, SETUP.EXE has a piece of its own."""
import concurrent.futures as cf, ctypes as c, os, struct, sys, zlib
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); GAME, OUT = sys.argv[1:3]; SETUP = sys.argv[3] if len(sys.argv) > 3 else None; BIT = 8 << 20
cab = c.WinDLL("cabinet"); Z = c.c_size_t
cab.Compress.argtypes = [c.c_void_p, c.c_char_p, Z, c.c_void_p, Z, c.POINTER(Z)]; cab.CloseCompressor.argtypes = [c.c_void_p]
def pack(d):
    h = c.c_void_p(); n = Z()
    if not cab.CreateCompressor(5, None, c.byref(h)): raise OSError("no packer")
    b = c.create_string_buffer(len(d) + (1 << 20)); ok = cab.Compress(h, d, len(d), b, len(b), c.byref(n)); cab.CloseCompressor(h)
    if not ok: raise OSError("not packed")
    p = b.raw[:n.value]; return p, len(d), zlib.crc32(p)
files = sorted((os.path.relpath(os.path.join(a, f), GAME) for a, _, l in os.walk(GAME) for f in l), key=lambda n: (n.replace(os.sep, "/").startswith("assets/cd_audio/"), os.path.splitext(n)[1], n))
todo = [(n, os.path.join(GAME, n)) for n in files]
if SETUP: todo.insert(0, ("SETUP.EXE", SETUP))
sizes = []
def bits():
    b = bytearray()
    for n, p in todo:
        d = open(p, "rb").read(); sizes.append(len(d)); b += d
        while len(b) >= BIT: yield bytes(b[:BIT]); del b[:BIT]
        if n == "SETUP.EXE" and b: yield bytes(b); b.clear()
    if b: yield bytes(b)
with open(OUT, "wb") as o:
    if SETUP: o.write(open(os.path.join(ROOT, "warsztat/porty/win98/PACKAGE.EXE"), "rb").read())
    heads = []
    with cf.ThreadPoolExecutor(4) as t:
        for d, size, crc in t.map(pack, bits()): o.write(d); heads.append((len(d), size, crc))
    at = o.tell(); ix = struct.pack("<II", len(heads), len(todo)) + b"".join(struct.pack("<III", *h) for h in heads)
    for (n, _), size in zip(todo, sizes): s = n.replace(os.sep, "/").encode(); ix += struct.pack("<QH", size, len(s)) + s
    o.write(ix + struct.pack("<QII8s", at, len(ix), zlib.crc32(ix), b"KNIGHT99"))
print(f"ok {OUT}: {len(todo)} files, {sum(h[1] for h in heads) >> 20} MB -> {os.path.getsize(OUT) >> 20} MB")
