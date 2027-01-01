#!/usr/bin/env python3
"""The game for a browser: src/, platforms/web and cores with Emscripten (warsztat/narzedzia/emsdk, or EMSDK) -> strona/public_html/graj/.
index.html and web.js come from platforms/web. The data go as parts of about 12 MB (gzip in .bin), named after what is in them, so a
browser fetches only what has changed. The long CD songs (150 MB) are not among them: each comes when it is to be played (web.js,
rustySong). --native: only compile."""
import concurrent.futures as cf, glob, gzip, hashlib, json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sound_libs
ROOT = sound_libs.ROOT
EMSDK = os.environ.get('EMSDK', ROOT + '/warsztat/narzedzia/emsdk').replace('\\', '/')
B, OUT = ROOT + '/warsztat/porty/web', ROOT + '/strona/public_html/graj'
EMCC = [sys.executable, EMSDK + '/upstream/emscripten/emcc.py']; EMXX = [sys.executable, EMSDK + '/upstream/emscripten/em++.py']
ENV = dict(os.environ, EM_CONFIG=EMSDK + '/.emscripten')
NOWIN = 0x08000000 if os.name == 'nt' else 0
SDL = ['-sUSE_SDL=2']
LINK = SDL + ['-O2', '-lidbfs.js', '-sALLOW_MEMORY_GROWTH=1', '-sINITIAL_MEMORY=256MB', '-sMAXIMUM_MEMORY=2GB', '-sSTACK_SIZE=4MB', '-sFORCE_FILESYSTEM=1', '-sINVOKE_RUN=0',
              '-sEXPORTED_RUNTIME_METHODS=FS,IDBFS,callMain', '-sEXIT_RUNTIME=0', '-sENVIRONMENT=web', '-sMIN_WEBGL_VERSION=1']


def run(cmd):
    r = subprocess.run(cmd, cwd=ROOT, env=ENV, capture_output=True, text=True, encoding='utf-8', errors='replace', creationflags=NOWIN)
    if r.returncode: raise SystemExit(' '.join(cmd)[:300] + '\n' + (r.stdout + r.stderr)[-4000:])
    return r.stdout


def compile_all():
    git = subprocess.run(['git', 'rev-parse', '--short', 'HEAD'], cwd=ROOT, capture_output=True, text=True, creationflags=NOWIN).stdout.strip() or 'none'
    game = ['-std=c++17', '-DNDEBUG', '-fno-rtti', f'-DRUSTY_GIT="{git}"', f'-I{ROOT}/src'] + SDL + sound_libs.GAME_DEF + sound_libs.GAME_INC
    us = [(c.replace('\\', '/'), 'game', game) for c in sorted(glob.glob(ROOT + '/src/*.cpp') + glob.glob(ROOT + '/platforms/web/*.cpp'))] + sound_libs.units(console=True)
    heads = max(os.path.getmtime(h) for d in ('src/*.h', 'platforms/*/*.inl', 'cores/*.h') for h in glob.glob(f'{ROOT}/{d}'))
    lib, jobs, objs = sound_libs.headers(), [], []
    for src, grp, fl in us:
        o = f'{B}/obj/{grp}/{os.path.basename(src)}.o'; os.makedirs(os.path.dirname(o), exist_ok=True); objs.append(o)
        sig = hashlib.md5(' '.join(fl).encode()).hexdigest() if grp != 'game' else ''
        if os.path.exists(o) and os.path.getmtime(o) > max(os.path.getmtime(src), heads if grp == 'game' else lib) and os.path.exists(o + '.sig') and open(o + '.sig').read() == sig: continue
        jobs.append(((EMXX if src.endswith('.cpp') else EMCC) + ['-O2', '-fno-exceptions'] + fl + ['-c', src, '-o', o], o, sig))
    jobs.sort(key=lambda j: -os.path.getsize(j[0][-3]))

    def one(j):
        t = time.time(); run(j[0]); sound_libs.begun(j[1], t); open(j[1] + '.sig', 'w').write(j[2])
    with cf.ThreadPoolExecutor(8) as ex: list(ex.map(one, jobs))
    print(f'compiled {len(jobs)} files')
    if jobs or not os.path.exists(B + '/rusty.wasm'):
        run(EMXX + objs + LINK + ['-o', B + '/rusty.js'])


def data():
    src = B + '/data'
    print(run([sys.executable, ROOT + '/tools/export_assets.py', 'pc', src + '/assets']).strip().splitlines()[-1])
    files = sorted(os.path.relpath(p, src).replace('\\', '/') for p in glob.glob(src + '/**/*', recursive=True) if os.path.isfile(p) and '/launcher/' not in p.replace('\\', '/'))      # the launchers are for Windows
    late = [f for f in files if f.startswith('assets/cd_audio/') and os.path.getsize(f'{src}/{f}') > 600000]
    files = [f for f in files if f not in late]
    parts, now, size = [], [], 0
    for f in files:
        n = os.path.getsize(f'{src}/{f}')
        if now and size + n > 12 << 20: parts.append(now); now, size = [], 0
        now.append((f, n)); size += n
    parts.append(now)
    os.makedirs(OUT + '/dane', exist_ok=True)

    def one(p):
        raw = b''.join(open(f'{src}/{f}', 'rb').read() for f, _ in p); name = hashlib.md5(raw).hexdigest()[:12] + '.bin'; to = f'{OUT}/dane/{name}'
        if not os.path.exists(to):
            open(to + '.tmp', 'wb').write(gzip.compress(raw, 9, mtime=0)); os.replace(to + '.tmp', to)
        return {'f': name, 'n': os.path.getsize(to), 'files': p}
    with cf.ThreadPoolExecutor(8) as ex: index = list(ex.map(one, parts))
    songs = {}
    for f in late:
        songs[f] = hashlib.md5(open(f'{src}/{f}', 'rb').read()).hexdigest()[:12] + '.ogg'
        if not os.path.exists(f'{OUT}/dane/{songs[f]}'): shutil.copyfile(f'{src}/{f}', f'{OUT}/dane/{songs[f]}')
    for f in set(os.listdir(OUT + '/dane')) - {p['f'] for p in index} - set(songs.values()): os.remove(f'{OUT}/dane/{f}')
    return index, songs


def main():
    compile_all()
    if '--native' in sys.argv: return
    index, songs = data(); ver = re.search(r'RUSTY_VERSION\s+"([^"]+)"', open(ROOT + '/src/version.h', encoding='utf-8').read()).group(1)
    for f in ('rusty.js', 'rusty.wasm'): shutil.copyfile(f'{B}/{f}', f'{OUT}/{f}')
    tag = hashlib.md5(open(B + '/rusty.wasm', 'rb').read() + open(B + '/rusty.js', 'rb').read()).hexdigest()[:10]
    open(OUT + '/dane.json', 'w').write(json.dumps({'version': ver, 'code': tag, 'parts': index, 'songs': songs}, separators=(',', ':')))
    for f in ('index.html', 'web.js', 'index.php'):
        s = open(f'{ROOT}/platforms/web/{f}', encoding='utf-8').read().replace('@VER@', ver).replace('@TAG@', tag)
        open(f'{OUT}/{f}', 'w', encoding='utf-8', newline='').write(s)
    print(f'strona/public_html/graj: {sum(p["n"] for p in index) / 1e6:.0f} MB of data in {len(index)} parts, {len(songs)} CD songs apart, program {os.path.getsize(OUT + "/rusty.wasm") / 1e6:.1f} MB')


if __name__ == '__main__':
    main()
