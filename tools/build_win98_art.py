"""The pictures of the Windows 98 disc (launcher/win98): the poster of AUTORUN, the picture shown while it unpacks, the side of the wizard,
five pictures shown while it copies. All in 256 colours without dithering, as such programs had them. Scenes are taken from the running game, nothing shows.

    python tools/build_win98_art.py               our own drawings                     -> launcher/win98/art (they go out with the source)
    python tools/build_win98_art.py game.exe      and the pictures made from the game  -> assets/launcher/win98 (they go out with the game)
"""
import concurrent.futures as cf, os, subprocess, sys

from PIL import Image, ImageColor, ImageDraw
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(ROOT, "tools"))
EXE = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else None; os.chdir(ROOT)
OURS, OUT = os.path.join(ROOT, "launcher", "win98", "art"), os.path.join(ROOT, "assets", "launcher", "win98"); os.makedirs(OURS, exist_ok=True)

def put(name, im, out=OURS): im.convert("RGB").quantize(256, dither=Image.Dither.NONE).save(os.path.join(out, name + ".bmp"))
def shot(n, stage, frames, x, whip):
    p = os.path.join(OUT, f"_{n}")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", RUSTY_LANG="0", RUSTY_ASPECT="1", RUSTY_GOD="1", RUSTY_SAVE=p + ".sav", RUSTY_CFG=p + ".cfg", **({"RUSTY_WHIP_AT": str(whip)} if whip else {}))
    subprocess.run([EXE, "--shot-stage", str(stage), str(frames), p + ".bmp"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=90, creationflags=0x08000000)
    im = Image.open(p + ".bmp").convert("RGB").crop((x, 480 - 262, x + 400, 480 - 2)); put(f"BILL{n}", im, OUT)
    for e in (".bmp", ".sav", ".cfg"):
        if os.path.exists(p + e): os.remove(p + e)

def from_game():
    """The pictures that show the game itself: made from its files and from the running program."""
    import build_site as site
    os.makedirs(OUT, exist_ok=True)
    def logo(w, h, wide):
        """The logo of the game by itself, on the dark of the night."""
        im = Image.new("RGB", (w, h)); d = ImageDraw.Draw(im)
        for y in range(h): d.line([(0, y), (w, y)], tuple(int(c * (1 - y / h) ** 1.4) for c in (24, 20, 72)))
        l = Image.fromarray(site.rd("west/TITLE_LOGO")).convert("RGBA"); l = l.crop(l.getchannel("A").getbbox()); l = l.resize((wide, l.height * wide // l.width), Image.LANCZOS) if wide != l.width else l
        im.paste(l, ((w - l.width) // 2, (h - l.height) // 2), l); return im
    put("POSTER", logo(640, 256, 420), OUT); put("POSTER2", logo(640, 150, 250), OUT); put("SPLASH", logo(464, 260, 400), OUT); put("SMALL", logo(232, 130, 204), OUT)
    # at the side of the wizard: the paintings from behind the credits, one hand and one story. The bridge: installing; the library: changing what is there; dawn: done
    for n, k, x in (("SIDE", 2, 40), ("SIDE3", 4, 60), ("SIDE2", 8, 174)): put(n, Image.fromarray(site.rd(f"west/CR0{k}")).convert("RGB").resize((394, 246), Image.LANCZOS).crop((x, 0, x + 130, 246)), OUT)
    put("MOON", site.menu(False).resize((640, 400), 0).crop((272, 208, 352, 298)), OUT); put("BILL0", site.menu(False).resize((640, 400), 0).crop((234, 130, 634, 390)), OUT)
    with cf.ThreadPoolExecutor(4) as t: list(t.map(lambda s: shot(*s), [(1, 13, 300, 0, 294), (2, 5, 200, 100, 194), (3, 8, 300, 60, 0), (4, 11, 300, 0, 294)]))
    def sky():
        """What stands behind the wizard: the picture of the menu as light alone, sixteen steps of blue, going out towards the left and the top."""
        a = site.menu(False).resize((640, 400), 0).convert("L"); o = Image.new("RGB", a.size); p, q = a.load(), o.load()
        for y in range(400):
            for x in range(640):
                k = min(1, x / 260) * min(1, y / 130) * min(1, (639 - x) / 70); n = round(min(15, (p[x, y] / 255) ** .8 * 17) * k); q[x, y] = (n * 3, n * 5, n * 13)
        put("SKY", o, OUT)
    sky()

def cd(im, x, y, n, hub, hole, soft=False):
    """A disc n dots wide, everything in it measured from the very middle: the rim, the plastic round the hole, the hole, two rainbows across from each other."""
    import math
    m = (n - 1) / 2; c = ("#80f0f0", "#80f080", "#f8f080") if soft else ("#00ffff", "#00ff00", "#ffff00")
    for j in range(n):
        for i in range(n):
            q = math.hypot(i - m, j - m)
            if q > m + .3: continue
            a = math.degrees(math.atan2(j - m, i - m)) % 180; p = "#e8e8f0"
            for k in range(3):
                if 20 + k * 18 <= a < 38 + k * 18: p = c[k]
            if q <= hub: p = "#c0c0c0"
            if hub - 1 < q <= hub: p = "#808080"
            if q <= hole: p = "#000000" if q > hole - 1 and hole > 1.5 else "#ffffff"
            if q > m - .7: p = "#000000"
            im.putpixel((x + i, y + j), ImageColor.getrgb(p))

def gauges():
    """The small window at the left while it copies: three white troughs, a file into a folder, the disc onto the disk, the disk filling up.
    The arrangement is that of the installers of 1995-98, looked at in pictures of them; every dot here is ours."""
    G, L, S, K, W = "#c0c0c0", "#dfdfdf", "#808080", "#000000", "#ffffff"
    im = Image.new("RGB", (112, 164), G); d = ImageDraw.Draw(im)
    def edge(x, y, w, h, a, b): d.line([(x, y + h - 1), (x, y), (x + w - 1, y)], a); d.line([(x + w - 1, y), (x + w - 1, y + h - 1), (x, y + h - 1)], b)
    edge(0, 0, 112, 164, L, K); edge(1, 1, 110, 162, W, S)
    for i in range(3):
        x = 5 + i * 35
        if i: d.line([(x - 1, 9), (x - 1, 155)], S); d.line([(x, 9), (x, 155)], W)
        d.rectangle([x + 9, 12, x + 23, 79], W); edge(x + 9, 12, 15, 68, S, W); edge(x + 10, 13, 13, 66, K, L)
    def disk(x, y):
        d.polygon([(x, y + 4), (x + 3, y), (x + 28, y), (x + 25, y + 4)], W, K); d.polygon([(x + 25, y + 4), (x + 28, y), (x + 28, y + 9), (x + 25, y + 13)], S, K)
        d.rectangle([x, y + 4, x + 25, y + 13], L, K); d.line([(x + 1, y + 5), (x + 24, y + 5)], W); d.line([(x + 3, y + 8), (x + 16, y + 8)], S); d.line([(x + 3, y + 10), (x + 16, y + 10)], S); d.rectangle([x + 20, y + 7, x + 22, y + 8], "#00a000")
    def arrow(x, y): d.polygon([(x + 7, y), (x + 14, y + 7), (x + 10, y + 7), (x + 10, y + 12), (x + 4, y + 12), (x + 4, y + 7), (x, y + 7)], S, K)
    x = 7                                                    # a sheet with a flame on it goes into the folder
    d.polygon([(x + 3, 92), (x + 5, 90), (x + 13, 90), (x + 15, 92), (x + 26, 92), (x + 26, 107), (x + 3, 107)], "#e0c848", K); d.polygon([(x, 97), (x + 22, 97), (x + 26, 108), (x + 4, 108)], "#f8e888", K)
    arrow(x + 7, 113); d.polygon([(x + 6, 129), (x + 17, 129), (x + 22, 134), (x + 22, 154), (x + 6, 154)], W, K); d.line([(x + 17, 129), (x + 17, 134), (x + 22, 134)], K)
    d.polygon([(x + 14, 137), (x + 18, 144), (x + 16, 150), (x + 12, 150), (x + 10, 144)], "#d02030"); d.polygon([(x + 14, 143), (x + 15, 147), (x + 14, 149), (x + 12, 147)], "#f8c840")
    x = 42                                                   # the disc
    disk(x, 92); arrow(x + 7, 113); cd(im, x, 129, 28, 5.2, 2.6, True)
    disk(77, 92)                                             # and the sign that lights up when the disk is nearly full
    put("GAUGES", im)
gauges()

def icons():
    """The signs beside the buttons of AUTORUN, 32x32 in the sixteen colours of VGA, grey where the window shows through. Our own drawings:
    those of Windows may not be given away, and the packs found on the net are redrawn from them."""
    K, S, G, W, Y, O, B, N, C, R, E, F = "#000000", "#808080", "#c0c0c0", "#ffffff", "#ffff00", "#808000", "#0000ff", "#000080", "#00ffff", "#ff0000", "#008000", "#00ff00"
    im = Image.new("RGB", (32 * 9, 32), G); at = [0]
    class Pen:                                               # draws in the square of the icon at hand
        def __init__(s): s.d = ImageDraw.Draw(im)
        def __getattr__(s, n):
            f = getattr(s.d, n); x = at[0]
            return lambda p, *a, **k: f([(q[0] + x, q[1]) for q in p] if isinstance(p[0], tuple) else [v + x * (i % 2 == 0) for i, v in enumerate(p)], *a, **k)
    d = Pen()
    def folder(x, y):
        d.polygon([(x, y + 2), (x + 2, y), (x + 9, y), (x + 11, y + 2), (x + 23, y + 2), (x + 23, y + 17), (x, y + 17)], Y, S); d.line([(x + 1, y + 4), (x + 22, y + 4)], W); d.line([(x + 1, y + 4), (x + 1, y + 16)], W)
        for j in range(5, 17):
            for i in range(2, 23):
                if (i + j) % 2: d.point([x + i, y + j], W)
        d.line([(x, y + 18), (x + 24, y + 18), (x + 24, y + 3)], K); d.line([(x + 1, y + 17), (x + 23, y + 17), (x + 23, y + 4)], O)
    # settings: a box of sliders
    d.rectangle([3, 4, 27, 27], G, S); d.line([(4, 26), (4, 5), (26, 5)], W); d.line([(3, 28), (28, 28), (28, 4)], K)
    for x, y, c in ((8, 17, R), (15, 9, E), (22, 13, B)): d.line([(x, 8), (x, 24)], K); d.line([(x + 1, 8), (x + 1, 24)], W); d.rectangle([x - 2, y, x + 3, y + 4], c, K); d.line([(x - 1, y + 1), (x + 2, y + 1)], W)
    # the DOS machine: a tube on its case
    at[0] = 32; d.rectangle([5, 2, 26, 19], G, S); d.line([(6, 18), (6, 3), (25, 3)], W); d.line([(5, 20), (27, 20), (27, 2)], K); d.rectangle([8, 5, 23, 16], K, S)
    d.line([(10, 8), (12, 10), (10, 12)], F); d.line([(14, 13), (18, 13)], F); d.point([24, 18], F)
    d.rectangle([2, 22, 29, 28], G, S); d.line([(3, 27), (3, 23), (28, 23)], W); d.line([(2, 29), (30, 29), (30, 22)], K); d.line([(18, 25), (26, 25)], K); d.line([(18, 26), (26, 26)], W); d.rectangle([5, 25, 7, 26], F)
    # the manual: an open book
    at[0] = 64; d.polygon([(1, 7), (15, 9), (30, 7), (30, 27), (15, 29), (1, 27)], N, K); d.polygon([(3, 5), (9, 4), (15, 7), (15, 26), (9, 23), (3, 24)], W, K); d.polygon([(16, 7), (22, 4), (28, 5), (28, 24), (22, 23), (16, 26)], W, K)
    for j in range(4): d.line([(5, 9 + j * 4), (9, 8 + j * 4), (13, 10 + j * 4)], S)
    d.line([(18, 10), (22, 8), (26, 9)], R); d.line([(18, 14), (22, 12), (26, 13)], S); d.line([(18, 18), (22, 16), (26, 17)], S)
    # install: a machine and the disc that goes into it
    at[0] = 96; d.rectangle([2, 3, 20, 28], G, S); d.line([(3, 27), (3, 4), (19, 4)], W); d.line([(2, 29), (21, 29), (21, 3)], K); d.rectangle([5, 7, 17, 10], S, K); d.line([(6, 11), (17, 11)], W); d.line([(5, 14), (17, 14)], S); d.line([(5, 15), (17, 15)], W); d.point([16, 25], F); d.rectangle([5, 24, 8, 25], S)
    d.ellipse([11, 11, 30, 30], G, K)
    for a, c in ((190, C), (212, F), (234, Y), (10, C), (32, F), (54, Y)): d.pieslice([12, 12, 29, 29], a, a + 22, c)
    d.ellipse([17, 17, 24, 24], W, S); d.ellipse([19, 19, 22, 22], G, K)
    # uninstall: a bin
    at[0] = 128; d.polygon([(6, 8), (25, 8), (23, 29), (8, 29)], G, K); d.line([(8, 10), (10, 27)], W)
    for x in (12, 16, 20): d.line([(x, 11), (x, 26)], S); d.line([(x + 1, 11), (x + 1, 26)], W)
    d.rectangle([4, 5, 27, 8], G, K); d.line([(5, 6), (26, 6)], W); d.rectangle([13, 2, 18, 5], G, K); d.line([(24, 10), (22, 28)], S)
    # the files: a folder under a glass
    at[0] = 160; folder(1, 5); d.ellipse([14, 11, 26, 23], C, K); d.arc([16, 13, 24, 21], 180, 270, W); d.line([(24, 22), (29, 27)], K, 3); d.line([(25, 22), (29, 26)], O)
    # the way out: a door ajar
    at[0] = 192; d.rectangle([5, 2, 23, 29], K, S); d.polygon([(6, 3), (18, 6), (18, 30), (6, 28)], O, K); d.line([(7, 5), (7, 27)], Y); d.rectangle([15, 17, 16, 18], Y); d.line([(3, 29), (28, 29)], S); d.polygon([(21, 13), (25, 9), (25, 12), (30, 12), (30, 16), (25, 16), (25, 19)], R, K)
    # updates: a globe and an arrow that comes down from it
    at[0] = 224; d.ellipse([2, 2, 25, 25], C, K); d.polygon([(6, 7), (12, 4), (16, 8), (12, 14), (8, 13)], E); d.polygon([(16, 14), (22, 12), (23, 18), (18, 23), (14, 19)], E); d.arc([8, 2, 19, 25], 0, 360, S); d.line([(3, 13), (24, 13)], S)
    d.polygon([(20, 12), (26, 12), (26, 21), (30, 21), (23, 30), (16, 21), (20, 21)], Y, K)
    at[0] = 256; folder(1, 5); d.polygon([(17, 13), (28, 13), (28, 29), (17, 29)], W, K); d.rectangle([19, 15, 26, 21], N); d.polygon([(22, 16), (25, 20), (20, 20)], R); d.line([(19, 24), (26, 24)], S); d.line([(19, 26), (24, 26)], S)
    put("ICONS", im)

    # SETUP: the three kinds of installation, the three ways to change one, and where the files fly from and to
    im = Image.new("RGB", (32 * 8, 32), G); at[0] = 0; d = Pen()
    def machine():
        d.rectangle([4, 2, 23, 17], G, S); d.line([(5, 16), (5, 3), (22, 3)], W); d.line([(4, 18), (24, 18), (24, 2)], K); d.rectangle([7, 5, 20, 14], "#008080", S); d.rectangle([1, 20, 26, 26], G, S); d.line([(2, 25), (2, 21), (25, 21)], W); d.line([(1, 27), (27, 27), (27, 20)], K); d.line([(15, 23), (23, 23)], K); d.rectangle([4, 23, 5, 24], F)
    def disc(x, y, n=18): cd(im, at[0] + x, y, n, 4.2 if n > 20 else 3.2, 1.2)
    machine(); disc(13, 12)
    at[0] = 32; machine(); d.rectangle([15, 14, 29, 29], N, K); d.rectangle([18, 15, 26, 20], G, S); d.rectangle([23, 16, 24, 19], K); d.rectangle([18, 23, 26, 29], W, S); d.line([(19, 25), (25, 25)], S); d.line([(19, 27), (25, 27)], S)
    at[0] = 64; machine(); d.polygon([(13, 8), (30, 8), (30, 30), (13, 30)], W, K)
    for j, c in ((11, K), (17, K), (23, None)):
        d.rectangle([15, j, 19, j + 4], W, S); d.line([(22, j + 2), (28, j + 2)], S)
        if c: d.line([(16, j + 2), (17, j + 3), (20, j - 1)], R)
    at[0] = 96; machine(); d.rectangle([16, 20, 30, 24], E, K); d.rectangle([21, 15, 25, 29], E, K); d.rectangle([17, 21, 29, 23], F); d.rectangle([22, 16, 24, 28], F)
    at[0] = 128; machine(); d.line([(14, 28), (24, 18)], K, 6); d.line([(14, 28), (24, 18)], G, 4); d.line([(14, 27), (23, 18)], W); d.ellipse([20, 9, 31, 20], G, K); d.polygon([(25, 7), (32, 7), (32, 14), (28, 15), (25, 12)], G); d.line([(25, 10), (25, 13), (27, 15), (30, 15)], K); d.point([14, 28], K)
    at[0] = 160; machine(); d.line([(15, 14), (29, 28)], K, 6); d.line([(29, 14), (15, 28)], K, 6); d.line([(16, 15), (28, 27)], R, 3); d.line([(28, 15), (16, 27)], R, 3)
    at[0] = 192; disc(2, 2, 28)
    at[0] = 224; folder(3, 7); put("KINDS", im)
    # the folder that opens for the sheet: shut; then twice its back and its front, which leans towards us, and the sheet falls between them
    M = "#ff00ff"; im = Image.new("RGB", (40 * 5, 32), M); d = ImageDraw.Draw(im); Y, S, K, W = "#ffff00", "#808080", "#000000", "#ffffff"
    def dots(x0, p, a, b):
        m = Image.new("1", im.size); ImageDraw.Draw(m).polygon(p, 1)
        for j in range(32):
            for i in range(x0, x0 + 40):
                if m.getpixel((i, j)): im.putpixel((i, j), ImageColor.getrgb(a if (i + j) % 2 else b))
    for f, (up, lean) in enumerate(((0, 0), (2, 2), (4, 5))):
        x = 40 * max(0, f * 2 - 1) + 7; b = [(x, 9), (x + 2, 7), (x + 9, 7), (x + 11, 9), (x + 23, 9), (x + 23, 25), (x, 25)]
        dots(x - 7, b, "#e0c840" if f else W, Y); d.polygon(b, None, S); d.line([(x + 1, 26), (x + 24, 26), (x + 24, 10)], K)
        if not f: d.line([(x + 1, 11), (x + 22, 11)], W); continue
        d.line([(x + 3, 8), (x + 8, 8)], W); x += 40; p = [(x - lean, 11 + up), (x + 23 - lean, 11 + up), (x + 23, 25), (x, 25)]; dots(x - 7, p, W, Y); d.polygon(p, None, S)
        d.line([(x + 1 - lean, 12 + up), (x + 22 - lean, 12 + up)], W); d.line([(x + 24 - lean, 12 + up), (x + 24, 26), (x + 1, 26)], K)
    im.save(os.path.join(OURS, "FOLDER.bmp"))
    # the plate of the wizard: a shield, half silver and half blue, with a helmet on it
    im = Image.new("RGB", (46, 54), "#c0c0c0"); m = Image.new("L", (46, 54)); s = [(3, 3), (42, 3), (42, 27), (38, 38), (31, 46), (23, 51), (22, 51), (14, 46), (7, 38), (3, 27)]; d = ImageDraw.Draw(im); ImageDraw.Draw(m).polygon(s, 255)
    p = Image.new("RGB", (46, 54), "#000080"); q = ImageDraw.Draw(p); q.rectangle([23, 0, 45, 53], "#0050c8")
    for k in (1, 0): im.paste((K, S)[1 - k] if k else p, (2, 2) if k else (0, 0), m)
    d.polygon(s, None, K); d.line([(4, 28), (4, 4), (41, 4)], W); d.line([(5, 28), (5, 5), (41, 5)], "#80a0f0")
    d.polygon([(22, 9), (23, 9), (31, 14), (33, 21), (33, 35), (27, 42), (18, 42), (12, 35), (12, 21), (14, 14)], "#c0c0c0", K); d.polygon([(23, 10), (30, 15), (32, 21), (32, 34), (27, 41), (23, 41)], S)
    d.line([(16, 15), (21, 11)], W); d.line([(13, 22), (13, 33)], W); d.rectangle([14, 21, 31, 24], K); d.rectangle([22, 13, 23, 41], "#d8b040"); d.line([(24, 13), (24, 41)], O)
    for y in (29, 32, 35):
        for x in (17, 19, 26, 28): d.point([x, y], K)
    put("SHIELD", im)
    sheet(K, S, W)

def sheet(K, S, W):
    """The sheet that flies while it copies: sixteen drawings, ten of them a second, as in the windows that copied then. It tumbles once on its
    way: leans back until it is seen nearly from its edge, comes round and is upright again before the folder. Cells of 28x28, its middle in the middle."""
    import math
    #        turn  lean  bend, eased between these places of the way
    keys = ((0, -12, 0, .0), (3, -28, 48, .35), (6, -48, 70, .5), (9, -72, 74, -.45), (11, -28, 52, -.35), (13, 16, 24, .2), (15, 0, 0, 0))
    im = Image.new("RGB", (28 * 16, 28), "#ff00ff"); d = ImageDraw.Draw(im)
    for n in range(16):
        a, b = next((a, b) for a, b in zip(keys, keys[1:]) if a[0] <= n <= b[0]); q = (n - a[0]) / (b[0] - a[0]); turn, lean, bend = (a[k] + (b[k] - a[k]) * q for k in (1, 2, 3))
        c, s, cl, sl = math.cos(math.radians(turn)), math.sin(math.radians(turn)), math.cos(math.radians(lean)), math.sin(math.radians(lean))
        def at(u, v):                                        # u, v: -1..1 over the sheet, 12 dots by 16
            x, y = u * 5.5, v * 7.5; z = bend * 7 * (1 - u * u) - bend * 3.5; y, z = y * cl - z * sl, y * sl + z * cl; g = 1 + z * .012; return (28 * n + 13.5 + (x * c - y * s) * g, 13.5 + (x * s + y * c) * g)
        T = [k / 4 - 1 for k in range(9)]; rim = [at(u, -1) for u in T] + [at(1, v) for v in T[1:]] + [at(u, 1) for u in T[-2::-1]] + [at(-1, v) for v in T[-2:0:-1]]
        rim = [(round(x), round(y)) for x, y in rim]; d.polygon(rim, W)
        d.line(rim + rim[:1], S)      # grey round it, black where the shadow is: below and at the right
        for k, (x, y) in enumerate(rim):
            v = rim[(k + 1) % len(rim)]
            if v[1] > y or v[0] < x: d.line([(x, y), v], K)
    im.save(os.path.join(OURS, "SHEET.bmp"))

def globe():
    """The earth for the updates, 32 dots wide, twelve steps of its turn: our own map, thirty-two columns by twelve rows, the Americas in the middle at first, in the colours of VGA."""
    import math
    MAP = ("..........#####.................", "..######..####.....#############", "...#######.##....##############.", ".....#####......###############.", "......###......#######.#######..", ".......###.....#######..###.#...",
           ".........####.....####......###.", ".........####.....####.......###", ".........###.......##........###", ".........##.....................", "................................", "################################")
    im = Image.new("RGB", (32 * 12, 32), "#ff00ff"); p = im.load(); L = (-.5, -.55, .67)
    for f in range(12):
        for j in range(32):
            for i in range(32):
                x, y = (i - 15.5) / 14, (j - 15.5) / 14; q = x * x + y * y
                if q > 1: continue
                z = math.sqrt(1 - q); c, s = math.cos(.35), math.sin(.35); a, b = x * c + y * s, -x * s + y * c      # the axis leans
                u = (math.atan2(a, z) / (2 * math.pi) + .28 - f / 12) % 1; v = math.asin(max(-1, min(1, b))) / math.pi + .5
                land = MAP[min(11, int(v * 12))][int(u * 32)] == "#"; light = x * L[0] + y * L[1] + z * L[2]; mix = (i + j) % 2
                if q > .88: col = (0, 0, 0)
                elif abs(b) > .95: col = (255, 255, 255)
                elif light > .97 or light > .9 and mix: col = (255, 255, 255) if light > .97 else (128, 255, 255)
                elif light > .3 or light > .1 and mix: col = (0, 192, 0) if land else (0, 0, 255)
                else: col = (0, 112, 0) if land else (0, 0, 128)
                p[32 * f + i, j] = col
    im.save(os.path.join(OURS, "GLOBE.bmp"))
globe()

icons()
if EXE: from_game()
print("ok")
