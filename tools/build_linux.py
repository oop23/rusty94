"""Rusty for Linux (x86_64), one command on Windows:  python tools/build_linux.py [--test]

Straight from src/ with Zig's bundled clang (warsztat/narzedzia/tools_ext/zig_dl, ziglang.org); no Linux and no virtual machine needed.
SDL2 comes from the player's system (libSDL2-2.0.so.0); here a stub library with the same names is enough to link.
glibc 2.28 or newer (Debian 10, Ubuntu 20.04, Fedora, Arch, SteamOS). Result: warsztat/porty/Linux_port/RustyWesternReboot-<version>-Linux.tar.xz
--test: a static program (musl) with SDL built in and no window, to run "--shot-stage" on any x86_64 Linux kernel.
"""
import concurrent.futures as cf, glob, io, os, re, shutil, sys, tarfile, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_android as A, sound_libs

ROOT, OUT = A.ROOT, A.ROOT + '/warsztat/porty/Linux_port'
ZIG = glob.glob(ROOT + '/warsztat/narzedzia/tools_ext/zig_dl/zig-*/zig.exe')[-1].replace('\\', '/')
TEST = '--test' in sys.argv
TARGET = 'x86_64-linux-musl' if TEST else 'x86_64-linux-gnu.2.28'
B = OUT + ('/build_test' if TEST else '/build')
BASE = ['-target', TARGET, '-mcpu=x86_64', '-O2', '-DNDEBUG', '-D_GNU_SOURCE', '-fno-sanitize=undefined', '-ffunction-sections', '-fdata-sections', '-fsigned-char', '-Wno-date-time', '-I' + B + '/inc']
CONFIG = '''#ifndef SDL_config_h_
#define SDL_config_h_
#include "SDL_platform.h"
#define SIZEOF_VOIDP 8
#define HAVE_GCC_ATOMICS 1
''' + ''.join(f'#define HAVE_{h}_H 1\n' for h in 'STDARG STDDEF STDINT STDIO STDLIB STRING STRINGS MATH LIMITS FLOAT CTYPE WCHAR SYS_TYPES INTTYPES SIGNAL'.split())
CONFIG_LIB = '#define HAVE_LIBC 1\n' + ''.join(f'#define HAVE_{f} 1\n' for f in (
    'MALLOC CALLOC REALLOC FREE GETENV SETENV PUTENV UNSETENV QSORT ABS MEMSET MEMCPY MEMMOVE MEMCMP STRLEN STRCHR STRRCHR STRSTR STRTOL STRTOUL STRTOLL STRTOULL '
    'STRTOD ATOI ATOF STRCMP STRNCMP STRCASECMP STRNCASECMP VSSCANF VSNPRINTF ACOS ACOSF ASIN ASINF ATAN ATANF ATAN2 ATAN2F CEIL CEILF COPYSIGN COPYSIGNF COS COSF '
    'EXP EXPF FABS FABSF FLOOR FLOORF FMOD FMODF LOG LOGF LOG10 LOG10F LROUND LROUNDF POW POWF ROUND ROUNDF SCALBN SCALBNF SIN SINF SQRT SQRTF TAN TANF TRUNC TRUNCF '
    'NANOSLEEP CLOCK_GETTIME SYSCONF SEM_TIMEDWAIT').split()) + '''#define SDL_AUDIO_DRIVER_DUMMY 1
#define SDL_JOYSTICK_DISABLED 1
#define SDL_HAPTIC_DISABLED 1
#define SDL_HIDAPI_DISABLED 1
#define SDL_SENSOR_DISABLED 1
#define SDL_LOADSO_DUMMY 1
#define SDL_THREAD_PTHREAD 1
#define SDL_THREAD_PTHREAD_RECURSIVE_MUTEX 1
#define SDL_TIMER_UNIX 1
#define SDL_VIDEO_DRIVER_DUMMY 1
#define SDL_VIDEO_RENDER_SW 1
#define SDL_FILESYSTEM_DUMMY 1
'''


def compile_all():
    inc = B + '/inc'; os.makedirs(inc, exist_ok=True)
    for h in glob.glob(A.SDL + '/include/*.h'):
        if 'SDL_config' not in h: shutil.copy2(h, inc)
    cfg = CONFIG + (CONFIG_LIB if TEST else '') + '#endif\n'
    if not os.path.exists(inc + '/SDL_config.h') or open(inc + '/SDL_config.h').read() != cfg: open(inc + '/SDL_config.h', 'w').write(cfg)
    us = [(s, g, [f for f in fl if f != f'-I{A.SDL}/include']) for s, g, fl in A.units('pc')]
    if TEST:
        dirs = ('', 'atomic', 'audio', 'audio/dummy', 'cpuinfo', 'dynapi', 'events', 'file', 'filesystem/dummy', 'haptic', 'haptic/dummy', 'hidapi', 'joystick', 'joystick/dummy',
                'libm', 'loadso/dummy', 'locale', 'locale/dummy', 'misc', 'misc/dummy', 'power', 'render', 'render/software', 'sensor', 'sensor/dummy', 'stdlib',
                'thread', 'thread/pthread', 'timer', 'timer/unix', 'video', 'video/dummy', 'video/yuv2rgb')
        for d in dirs:
            for c in glob.glob(f'{A.SDL}/src/{d}/*.c' if d else f'{A.SDL}/src/*.c'):
                us.append((c.replace('\\', '/'), 'sdl_' + (d or 'root').replace('/', '_'), [f'-I{A.SDL}/src', f'-I{A.SDL}/src/video/khronos', '-D__clang_analyzer__', '-w']))
        us.append((A.SDL + '/src/core/linux/SDL_threadprio.c', 'sdl_core', [f'-I{A.SDL}/src', '-D__clang_analyzer__', '-w']))
    heads, jobs, objs = A.newest_header(), [], []
    for src, grp, fl in us:
        o = f'{B}/obj/{grp}/{os.path.basename(src)}.o'; os.makedirs(os.path.dirname(o), exist_ok=True); objs.append(o)
        old, sig = os.path.getmtime(o) if os.path.exists(o) else 0, ' '.join(fl)
        if old > os.path.getmtime(src) and (grp != 'game' or old > heads) and os.path.exists(o + '.sig') and open(o + '.sig').read() == sig: continue
        jobs.append(([ZIG, 'cc' if src.endswith('.c') else 'c++'] + BASE + fl + ['-c', src, '-o', o], o, sig))
    jobs.sort(key=lambda j: -os.path.getsize(j[0][-3]))
    def one(j):
        t = time.time(); A.run(j[0]); sound_libs.begun(j[1], t); open(j[1] + '.sig', 'w').write(j[2])
    if jobs:                                             # the first one alone: Zig prepares its own C++ library then
        one(jobs[-1])
        with cf.ThreadPoolExecutor(8) as ex: list(ex.map(one, jobs[:-1]))
    print(f'compiled {len(jobs)} files')
    return objs


def link(objs):
    exe = B + '/RustyWesternReboot'
    libs = []
    if not TEST:
        names = sorted(set(re.findall(r'\bU (SDL_\w+)', A.run([A.CL + 'llvm-nm.exe', '-u'] + objs))))
        open(B + '/sdl_stub.c', 'w').write(''.join(f'void {n}(void) {{}}\n' for n in names))
        so = B + '/libSDL2-2.0.so.0'
        A.run([ZIG, 'cc', '-target', TARGET, '-shared', '-fPIC', '-fno-builtin', '-w', '-Wl,-soname,libSDL2-2.0.so.0', B + '/sdl_stub.c', '-o', so])
        libs = [so]
        print(f'{len(names)} functions of SDL2 from the system')
    rsp = B + '/objs.rsp'; open(rsp, 'w').write('\n'.join(f'"{o}"' for o in objs))
    A.run([ZIG, 'c++', '-target', TARGET, '-mcpu=x86_64', '-O2', '@' + rsp] + libs + ['-Wl,--gc-sections', '-s', '-lpthread', '-lm', '-o', exe])
    print(A.run([A.CL + 'llvm-readelf.exe', '-d', '-l', exe]) if not TEST else exe, os.path.getsize(exe))
    return exe


README = '''RUSTY: Western Reboot / Eastern Remaster {v}, Linux x86_64 (test version)

Start:  ./rusty.sh        (or Rusty94 in a file manager)
Needs SDL2 from your system; Steam Deck has it already:
  Debian, Ubuntu, Mint:  sudo apt install libsdl2-2.0-0
  Fedora:                sudo dnf install SDL2
  Arch:                  sudo pacman -S sdl2-compat
Saves and settings are kept in this folder.

Free, non-commercial fan project. Rusty (C) 1993 C-Lab.
'''


def package(exe, ver):
    dist, top = f'{ROOT}/warsztat/wydania/dist-{ver}', f'Rusty94-West-{ver}-Linux'
    out = f'{OUT}/RustyWesternReboot-{ver}-Linux.tar.xz'
    def put(t, name, data, mode=0o644):
        i = tarfile.TarInfo(f'{top}/{name}'); i.size = len(data); i.mode = mode; i.mtime = int(os.path.getmtime(exe)); t.addfile(i, io.BytesIO(data))
    n = 0
    with tarfile.open(out, 'w:xz', preset=6) as t:                     # without assets/launcher: the launchers are for Windows
        put(t, 'Rusty94', open(exe, 'rb').read(), 0o755)
        put(t, 'rusty.sh', b'#!/bin/sh\ncd "$(dirname "$(readlink -f "$0")")" || exit 1\nexec ./Rusty94 "$@"\n', 0o755)
        put(t, 'README.txt', README.format(v=ver).encode())
        for f in ('CHANGELOG.txt', 'LICENSES.txt'): put(t, f, open(f'{dist}/{f}', 'rb').read().replace(b'\r\n', b'\n'))
        for r, ds, fs in os.walk(dist + '/assets'):
            ds[:] = sorted(d for d in ds if d != 'launcher')
            for f in sorted(fs):
                p = os.path.join(r, f); put(t, os.path.relpath(p, dist).replace('\\', '/'), open(p, 'rb').read()); n += 1
    print(f'{out}  {os.path.getsize(out) / 1e6:.0f} MB, {n} data files')


if __name__ == '__main__':
    ver = re.search(r'RUSTY_VERSION\s+"([^"]+)"', open(ROOT + '/src/version.h', encoding='utf-8').read()).group(1)
    exe = link(compile_all())
    if not TEST and '--native' not in sys.argv: package(exe, ver)
