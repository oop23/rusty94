#!/usr/bin/env python3
"""The sound libraries of every platform, from one place: libsvgm (UltimaChip R), pmdmini (PC-98 songs) and our cores (cores/*.cpp).
A build script takes units() and compiles them with its own compiler; no platform has a copy of a library or a list of its own.
Run alone, it makes the libraries of the PC build: third_party/pmdmini/libpmdmini.a, third_party/svgm/libsvgm_rusty.a, third_party/svgm/cores.o.
--cmake: prints the list for CMakeLists.txt."""
import concurrent.futures as cf, glob, hashlib, os, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
T = ROOT + '/third_party/'
S, P = T + 'svgm/', T + 'pmdmini/src/'

# for the game's own files
GAME_INC = [f'-I{S}libsvgm/include', f'-I{S}spec', f'-I{S}third_party/snes_spc', f'-I{P[:-1]}', f'-I{ROOT}/cores']
GAME_DEF = ['-DSVGM_STATIC']

# No YM2612 (Nuked-OPN2) on purpose: UltimaChip R has the YM2608 of the PC-98.
SVGM_DEF = ['-DSVGM_STATIC', '-DSVGM_NO_SVGZ', '-DSVGM_NO_YM2612', '-DSVGM_WITH_YMFM', '-DSVGM_WITH_SDSP', '-DSVGM_WITH_LIBVGM',
            '-DSVGM_YMFM_BUILTIN=1', '-DSVGM_SDSP_BUILTIN=1', '-DSVGM_LIBVGM_BUILTIN=1', '-DEC_C6280_MAME=1', '-DNDEBUG']
SVGM_INC = [f'-I{S}libsvgm/include', f'-I{S}spec', f'-I{S}third_party/ymfm', f'-I{S}third_party/snes_spc', f'-I{S}third_party/libvgm']
SVGM_SRC = '''backends/ymfm/svgm_ymfm.cpp third_party/ymfm/ymfm_opn.cpp third_party/ymfm/ymfm_adpcm.cpp third_party/ymfm/ymfm_ssg.cpp
third_party/ymfm/ymfm_misc.cpp third_party/ymfm/ymfm_opm.cpp third_party/ymfm/ymfm_opl.cpp third_party/ymfm/ymfm_pcm.cpp
backends/spc/svgm_sdsp.cpp third_party/snes_spc/SPC_DSP.cpp
libsvgm/src/svgm_core.c libsvgm/src/svgm_registry.c libsvgm/src/svgm_unpack.c libsvgm/src/backend_gpcm.c libsvgm/src/backend_sn76489.c
libsvgm/src/backend_rf5c68.c libsvgm/src/backend_nes.c backends/libvgm/svgm_libvgm.c
third_party/libvgm/emu/cores/gb_mame.c third_party/libvgm/emu/cores/c6280_mame.c'''.split()
PMD_FLAGS = ['-w', '-fpermissive', '-Wno-narrowing', '-UWIN32', f'-I{P}fmgen', f'-I{P}pmdwin']


def begun(obj, t):
    """an object is as old as the moment its compiling began: a source changed meanwhile is newer and is compiled again"""
    if os.path.exists(obj): os.utime(obj, (t, t))


def units(console=False):
    """(source, group, flags): group svgm, pmd or cores. The objects of cores have to reach the linker as they are, not from an archive:
    each adds itself to the list before main(). console: a machine without loadable modules (cores/no_modules has its <dlfcn.h>)."""
    here = [f'-I{ROOT}/cores/no_modules'] if console else []
    u = [(S + c, 'svgm', ['-w', '-std=c++14' if c.endswith('.cpp') else '-std=gnu11'] + SVGM_DEF + SVGM_INC + here) for c in SVGM_SRC if os.path.exists(S + c)]
    u += [(c.replace('\\', '/'), 'pmd', PMD_FLAGS) for c in sorted(glob.glob(P + 'fmgen/*.cpp') + glob.glob(P + 'pmdwin/*.cpp'))]
    u.append((P + 'pmdmini.c', 'pmd', [f for f in PMD_FLAGS if f not in ('-fpermissive', '-Wno-narrowing')] + ['-std=gnu11']))
    u += [(c.replace('\\', '/'), 'cores', ['-std=c++17', '-w', '-UWIN32'] + GAME_DEF + GAME_INC) for c in sorted(glob.glob(ROOT + '/cores/*.cpp'))]
    if not any(g == 'svgm' for _, g, _ in u):
        raise SystemExit('third_party/svgm is missing (README.md tells where the libraries come from)')
    return u


def headers():
    """newest change of a header of the sound libraries"""
    h = [f for d in (S, P, ROOT + '/cores') for f in glob.glob(d + '/**/*.h', recursive=True)]
    return max(map(os.path.getmtime, h))


def cmake():
    """the same list for CMakeLists.txt"""
    q = lambda x: '"' + x.replace('"', '\\"') + '"'
    us = units()
    print('set(SOUND_GAME_FLAGS ' + q(';'.join(GAME_DEF + GAME_INC)) + ')')
    print('set(SOUND_SRC\n    ' + '\n    '.join(q(s) for s, _, _ in us) + ')')
    for s, _, flags in us: print(f'set_source_files_properties({q(s)} PROPERTIES COMPILE_OPTIONS {q(";".join(flags))})')


def pc():
    nowin = 0x08000000 if os.name == 'nt' else 0
    out, heads, jobs, objs = S + 'obj', headers(), [], {'svgm': [], 'pmd': [], 'cores': []}
    os.makedirs(out, exist_ok=True)
    for src, group, flags in units():
        o = f'{out}/{group}_{os.path.basename(src)}.o'
        cmd = ['g++' if src.endswith('.cpp') else 'gcc', '-O2', '-D_WIN32_WINNT=0x0601'] + flags + ['-c', src, '-o', o]
        sig = hashlib.md5(' '.join(cmd).encode()).hexdigest()
        objs[group].append(o)
        fresh = os.path.exists(o) and os.path.getmtime(o) > max(heads, os.path.getmtime(src)) and os.path.exists(o + '.sig') and open(o + '.sig').read() == sig
        if not fresh: jobs.append((cmd, o, sig))

    def one(j):
        r = subprocess.run(j[0], capture_output=True, text=True, creationflags=nowin)
        if r.returncode: raise SystemExit(r.stderr[-3000:])
        open(j[1] + '.sig', 'w').write(j[2])
    with cf.ThreadPoolExecutor(8) as ex: list(ex.map(one, jobs))
    libs = {'svgm': S + 'libsvgm_rusty.a', 'pmd': T + 'pmdmini/libpmdmini.a', 'cores': S + 'cores.o'}
    if jobs or not all(map(os.path.exists, libs.values())):
        for g in ('svgm', 'pmd'):
            if os.path.exists(libs[g]): os.remove(libs[g])
            subprocess.run(['ar', 'rcs', libs[g]] + objs[g], check=True, creationflags=nowin)
        subprocess.run(['ld', '-r', '-o', libs['cores']] + objs['cores'], check=True, creationflags=nowin)
    print(f'sound libraries: {len(jobs)} files compiled')


if __name__ == '__main__':
    cmake() if '--cmake' in sys.argv else pc()
