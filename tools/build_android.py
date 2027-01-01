"""Rusty for Android, one command:  python tools/build_android.py [--abi arm64-v8a,...]

Builds straight from src/ (no copy of the code), with the NDK's clang, aapt2, d8 and apksigner; no Gradle.
Everything made here lies in warsztat/porty/Android_port/ (git-ignored):
  SDL2-2.32.10/   SDL's source package (libsdl.org), its Java part and libSDL2.so
  build/          objects, classes, unsigned package
  rusty.keystore  our own key: keep it, an update must be signed with the same one
  RustyWesternReboot-<version>.apk
"""
import concurrent.futures as cf, glob, hashlib, json, os, re, secrets, shutil, subprocess, sys, time, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sound_libs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
OUT = ROOT + '/warsztat/porty/Android_port'; B = OUT + '/build'
SDK = (os.environ.get('ANDROID_HOME') or os.path.expandvars(r'%LOCALAPPDATA%\Android\Sdk')).replace('\\', '/')
NDK = sorted(glob.glob(SDK + '/ndk/*'))[-1].replace('\\', '/')
BT = sorted(glob.glob(SDK + '/build-tools/*'))[-1].replace('\\', '/')
JAR = SDK + '/platforms/android-36/android.jar'
CL = NDK + '/toolchains/llvm/prebuilt/windows-x86_64/bin/'
SDL = OUT + '/SDL2-2.32.10'
TARGET = {'arm64-v8a': 'aarch64-linux-android21', 'armeabi-v7a': 'armv7a-linux-androideabi21', 'x86_64': 'x86_64-linux-android21'}
NOWIN = 0x08000000


def run(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, errors='replace', creationflags=NOWIN, **kw)
    if r.returncode: sys.exit('FAILED: ' + ' '.join(cmd)[:400] + '\n' + (r.stdout + r.stderr)[-6000:])
    return r.stdout + r.stderr


def sdl(abis):
    """libSDL2.so per ABI, once."""
    need = [a for a in abis if not os.path.exists(f'{OUT}/sdlbuild/obj/local/{a}/libSDL2.so')]
    if not need: return
    os.makedirs(OUT + '/sdlbuild', exist_ok=True)
    open(OUT + '/sdlbuild/Application.mk', 'w').write(f'APP_ABI := {" ".join(need)}\nAPP_PLATFORM := android-21\nAPP_OPTIM := release\n')
    open(OUT + '/sdlbuild/Android.mk', 'w').write('include $(call my-dir)/../SDL2-2.32.10/Android.mk\n')
    run([NDK.replace('/', '\\') + '\\ndk-build.cmd', 'NDK_PROJECT_PATH=.', 'APP_BUILD_SCRIPT=Android.mk', 'NDK_APPLICATION_MK=Application.mk', 'SDL2', '-j8'], cwd=OUT + '/sdlbuild')


def units(platform='android'):
    """(source, group, flags): the game, UltimaChip R's engine and the PMD driver, the same lists as on the PC."""
    git = run(['git', 'rev-parse', '--short', 'HEAD'], cwd=ROOT).strip()
    u = []
    game = ['-std=c++17', f'-DRUSTY_GIT="{git}"', f'-I{ROOT}/src', f'-I{SDL}/include'] + sound_libs.GAME_DEF + sound_libs.GAME_INC
    for c in sorted(glob.glob(ROOT + '/src/*.cpp')) + sorted(glob.glob(f'{ROOT}/platforms/{platform}/*.cpp')): u.append((c.replace('\\', '/'), 'game', game))
    return u + sound_libs.units()


def newest_header():
    return max(os.path.getmtime(h) for h in glob.glob(ROOT + '/src/*.h') + glob.glob(ROOT + '/platforms/*/*.inl') + glob.glob(ROOT + '/platforms/*/*.h') + glob.glob(ROOT + '/cores/*.h'))


def compile_all(abis):
    us, jobs, heads = units(), [], newest_header()
    objs = {a: [] for a in abis}
    for a in abis:
        for src, grp, fl in us:
            o = f'{B}/obj/{a}/{grp}/{os.path.basename(src)}.o'; os.makedirs(os.path.dirname(o), exist_ok=True); objs[a].append(o)
            sig = hashlib.md5(' '.join(fl).encode()).hexdigest() if grp != 'game' or src.endswith(('game.cpp', 'main.cpp', '/android.cpp', '/pc.cpp')) else ''
            old = os.path.getmtime(o) if os.path.exists(o) else 0
            tag = open(o + '.sig').read() if os.path.exists(o + '.sig') else None
            if old > os.path.getmtime(src) and (grp != 'game' or old > heads) and tag == sig: continue
            cc = CL + ('clang.exe' if src.endswith('.c') else 'clang++.exe')
            jobs.append((['%s' % cc, f'--target={TARGET[a]}', '-O2', '-fPIC', '-DNDEBUG', '-ffunction-sections', '-fdata-sections', '-fsigned-char'] + fl + ['-c', src, '-o', o], o, sig))
    jobs.sort(key=lambda j: -os.path.getsize(j[0][-3]))
    def one(j):
        t = time.time(); run(j[0]); sound_libs.begun(j[1], t); open(j[1] + '.sig', 'w').write(j[2])
    with cf.ThreadPoolExecutor(10) as ex: list(ex.map(one, jobs))
    print(f'compiled {len(jobs)} files')
    for a in abis:
        d = f'{B}/lib/{a}'; os.makedirs(d, exist_ok=True)
        run([CL + 'clang++.exe', f'--target={TARGET[a]}', '-shared', '-Wl,-soname,libmain.so', '-Wl,--gc-sections', '-Wl,--no-undefined', '-Wl,-z,max-page-size=16384', '-static-libstdc++', '-s'] +
            objs[a] + [f'{OUT}/sdlbuild/obj/local/{a}/libSDL2.so', '-llog', '-landroid', '-lm', '-o', d + '/libmain.so'])
        run([CL + 'llvm-strip.exe', f'{OUT}/sdlbuild/obj/local/{a}/libSDL2.so', '-o', d + '/libSDL2.so'])


def java_part():
    c = B + '/classes'; shutil.rmtree(c, ignore_errors=True); os.makedirs(c)
    src = glob.glob(SDL + '/android-project/app/src/main/java/org/libsdl/app/*.java') + [ROOT + '/tools/android/RustyActivity.java']
    run(['javac', '-encoding', 'UTF-8', '-source', '8', '-target', '8', '-nowarn', '-bootclasspath', JAR + os.pathsep + BT + '/core-lambda-stubs.jar', '-d', c] + src)
    run(['java', '-cp', BT + '/lib/d8.jar', 'com.android.tools.r8.D8', '--release', '--min-api', '21', '--lib', JAR, '--output', B] + glob.glob(c + '/**/*.class', recursive=True))


def resources(ver, code):
    from PIL import Image
    r = B + '/res'; shutil.rmtree(r, ignore_errors=True)
    for d in ('values', 'values-v28', 'mipmap-xxxhdpi'): os.makedirs(f'{r}/{d}')
    shutil.copy(ROOT + '/tools/android/styles.xml', r + '/values/styles.xml'); shutil.copy(ROOT + '/tools/android/styles_v28.xml', r + '/values-v28/styles.xml')
    im = Image.open(f'{ROOT}/warsztat/wydania/dist-{ver}/assets/rusty_icon_48.png').convert('RGBA')
    im.resize((192, 192), Image.NEAREST).save(r + '/mipmap-xxxhdpi/ic_launcher.png')
    run([BT + '/aapt2.exe', 'compile', '--dir', r, '-o', B + '/res.zip'])
    run([BT + '/aapt2.exe', 'link', '-I', JAR, '--manifest', ROOT + '/tools/android/AndroidManifest.xml', '--version-code', str(code), '--version-name', ver, '-o', B + '/base.apk', B + '/res.zip'])


def package(abis, ver):
    data = OUT + '/data'
    print(run([sys.executable, ROOT + '/tools/export_assets.py', 'pc', data + '/assets'], cwd=ROOT).strip().splitlines()[-1])
    files = sorted(p.replace('\\', '/') for p in glob.glob(data + '/assets/**/*', recursive=True) if os.path.isfile(p) and '/assets/launcher/' not in p.replace('\\', '/'))      # the launchers are for Windows
    lines = []
    un = B + '/unaligned.apk'
    shutil.copy(B + '/base.apk', un)
    with zipfile.ZipFile(un, 'a', zipfile.ZIP_STORED) as z:
        z.write(B + '/classes.dex', 'classes.dex')
        for a in abis:
            for l in ('libSDL2.so', 'libmain.so'): z.write(f'{B}/lib/{a}/{l}', f'lib/{a}/{l}', zipfile.ZIP_DEFLATED)
        for p in files:
            b = open(p, 'rb').read(); rel = p[len(data) + 1:]
            lines.append(f'{hashlib.md5(b).hexdigest()} {len(b)} {rel}')
            z.writestr(zipfile.ZipInfo('assets/data/' + rel, (2026, 12, 24, 0, 0, 0)), b)
        z.writestr('assets/data/files.txt', '\n'.join(lines) + '\n')
        for t in ('LICENSES.txt', 'CHANGELOG.txt'): z.write(f'{ROOT}/warsztat/wydania/dist-{ver}/{t}', 'assets/' + t)
    ks, pw = OUT + '/rusty.keystore', OUT + '/rusty.keystore.pass'
    if not os.path.exists(ks):
        open(pw, 'w').write(secrets.token_hex(16))
        run(['keytool', '-genkeypair', '-keystore', ks, '-storetype', 'PKCS12', '-alias', 'rusty', '-keyalg', 'RSA', '-keysize', '3072', '-validity', '18000', '-dname', 'CN=Rusty Western Reboot', '-storepass:file', pw, '-keypass:file', pw])
    apk = f'{OUT}/RustyWesternReboot-{ver}' + ('-emulator' if abis == ['x86_64'] else '') + '.apk'
    run([BT + '/zipalign.exe', '-f', '-P', '16', '4', un, B + '/aligned.apk'])
    run(['java', '-jar', BT + '/lib/apksigner.jar', 'sign', '--ks', ks, '--ks-pass', 'file:' + pw, '--out', apk, B + '/aligned.apk'])
    os.remove(un); os.remove(B + '/aligned.apk')
    print(run(['java', '-jar', BT + '/lib/apksigner.jar', 'verify', '--verbose', apk]).strip()[:200])
    print(f'{apk}  {os.path.getsize(apk) / 1e6:.0f} MB, {len(files)} data files')


def main():
    abis = sys.argv[sys.argv.index('--abi') + 1].split(',') if '--abi' in sys.argv else ['arm64-v8a', 'armeabi-v7a']
    ver = re.search(r'RUSTY_VERSION\s+"([^"]+)"', open(ROOT + '/src/version.h', encoding='utf-8').read()).group(1)
    code = int(run(['git', 'rev-list', '--count', 'HEAD'], cwd=ROOT).strip())
    os.makedirs(B, exist_ok=True)
    sdl(abis); compile_all(abis)
    if '--native' in sys.argv: return
    java_part(); resources(ver, code); package(abis, ver)


if __name__ == '__main__': main()
