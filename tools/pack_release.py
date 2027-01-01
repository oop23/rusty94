"""All finished builds of this version in one folder, under the names they are published with:  python tools/pack_release.py

Windows comes three times (windows()): the zip, the installer and the disc. Takes what the build scripts have left (make_dist.sh, build_vita.py, build_n3ds.py, build_android.py, build_linux.py), builds only the disc
itself. Refuses a build that is older than the sources it was made from, so that no old one slips in."""
import os, re, shutil, subprocess, sys, time, zipfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
V = re.search(r'RUSTY_VERSION\s+"([^"]+)"', open(R + '/src/version.h', encoding='utf-8').read()).group(1)
OUT = f'{R}/warsztat/wydania/dist-wydanie-{V}'; NAME = f"Rusty '94 West-{V}"
COPY = [(f'warsztat/porty/dist-vita/RustyVita.vpk', f'{NAME}-PSVita.vpk', 'src platforms/common platforms/vita'), ('warsztat/porty/N3DSPort/RustyN3DS.3dsx', f"3DS-tylko-do-testow/Rusty '94 West-N3DS-{V}.3dsx", 'src platforms/common platforms/n3ds'),
        (f'warsztat/porty/Android_port/RustyWesternReboot-{V}.apk', f'{NAME}-Android-test.apk', 'src platforms/common platforms/android'), (f'warsztat/porty/Linux_port/RustyWesternReboot-{V}-Linux.tar.xz', f'{NAME}-Linux-test.tar.xz', 'src platforms/common platforms/pc')]


def newest(d):
    dirs = d.split()
    return max(os.path.getmtime(os.path.join(p, f)) for q in dirs for p, _, fs in os.walk(f'{R}/{q}') for f in fs if f.endswith(('.cpp', '.h', '.inl')))


def run(*a):
    p = subprocess.run(a, cwd=R, capture_output=True, text=True, encoding='utf-8', errors='replace', env=dict(os.environ, PYTHONIOENCODING='utf-8'), creationflags=0x08000000)
    if p.returncode: sys.exit(f'{a[1:3]}: {p.stdout[-600:]}{p.stderr[-600:]}')


def windows(base):
    """The three packages for Windows from one folder: ready to play (.zip), the installer in one file (.exe), the disc of 1998 (.iso)."""
    from build_all import BASH
    game, disc = 'warsztat/porty/win98/gra', 'warsztat/porty/win98/plyta'; g = f'{R}/{game}'; keep = set()
    for p, _, fs in os.walk(base):
        for f in fs:
            n = os.path.relpath(os.path.join(p, f), base); to = os.path.join(g, n.replace('RustyWesternReboot', 'Rusty94')); os.makedirs(os.path.dirname(to), exist_ok=True)      # the published name
            shutil.copy2(os.path.join(p, f), to); keep.add(os.path.normpath(to))
    for p, _, fs in os.walk(g):
        for f in fs:
            if (q := os.path.normpath(os.path.join(p, f))) not in keep: os.remove(q)      # what the game has no more
    run(BASH, 'tools/build_win98.sh', disc, '', game)                       # puts Rusty94_Launcher.exe beside the game, too
    gold = f'{OUT}/Rusty94_Gold_{V}'
    run(sys.executable, 'tools/pack_win98.py', game, gold + '.exe.part', disc + '/SETUP.EXE'); os.replace(gold + '.exe.part', gold + '.exe')
    run('pwsh', '-NoProfile', '-File', 'tools/make_iso.ps1', disc, gold + '.iso.part'); os.replace(gold + '.iso.part', gold + '.iso')
    top = f'Rusty94-West-{V}'; tmp = f'{OUT}/{NAME}-Windows.zip.part'
    with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for p, ds, fs in os.walk(g):
            ds.sort()
            for f in sorted(fs):
                q = os.path.join(p, f); z.write(q, f'{top}/' + os.path.relpath(q, g).replace('\\', '/'), zipfile.ZIP_STORED if os.path.splitext(f)[1].lower() in ('.png', '.ogg') else None)
    os.replace(tmp, f'{OUT}/{NAME}-Windows.zip')


def main():
    os.makedirs(OUT, exist_ok=True); bad = []
    exe = f'{R}/warsztat/wydania/dist-{V}/RustyWesternReboot.exe'
    if os.path.getmtime(exe) < newest('src platforms/common platforms/pc'): bad.append('Windows')
    for s, n, src in COPY:
        if not os.path.exists(f'{R}/{s}') or os.path.getmtime(f'{R}/{s}') < newest(src): bad.append(s)
    if bad: sys.exit('older than the sources or missing: ' + ', '.join(bad))
    os.makedirs(f'{OUT}/3DS-tylko-do-testow', exist_ok=True)
    for s, n, _ in COPY: shutil.copy2(f'{R}/{s}', f'{OUT}/{n}')
    windows(f'{R}/warsztat/wydania/dist-{V}')
    web = f'{R}/strona/public_html/graj'; tmp = f'{OUT}/{NAME}-Web.zip.part'          # the browser game, index.html on top; its data are packed already
    with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_STORED) as z:
        for p, _, fs in os.walk(web):
            for f in sorted(fs):
                if f != 'index.php': z.write(os.path.join(p, f), os.path.relpath(os.path.join(p, f), web).replace('\\', '/'))
    os.replace(tmp, f'{OUT}/{NAME}-Web.zip')
    for f in sorted(os.path.relpath(os.path.join(p, f), OUT) for p, _, fs in os.walk(OUT) for f in fs):
        q = f'{OUT}/{f}'
        if os.path.isfile(q): print(f'{os.path.getsize(q) / 1e6:7.0f} MB  {time.strftime("%d.%m %H:%M", time.localtime(os.path.getmtime(q)))}  {f}')


if __name__ == '__main__': main()
