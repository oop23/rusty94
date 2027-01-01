#!/usr/bin/env python3
"""The game's data for the New Nintendo 3DS: assets/ -> warsztat/porty/N3DSPort/romfs/assets.
CD tracks as 32 kHz Ogg Vorbis, other sounds as Ogg (the voices of 1993 stay wav), pictures as R16C: 16 bits a dot in runs, as the
card of the console takes them (platforms/n3ds/n3ds.cpp reads them), without the 400-line set. Only what has changed is done again."""
import concurrent.futures
import glob
import os
import shutil
import struct
import subprocess
import sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack_common

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PORT_ROOT = os.path.join(REPO_ROOT, "warsztat/porty/N3DSPort")
ROMFS = os.path.join(PORT_ROOT, "romfs")


def convert_audio_to_ogg(task):
    src, dst, rate, quality, channels = task
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst) and os.path.getmtime(dst) >= os.path.getmtime(src) and os.path.getsize(dst) > 256:
        return (os.path.getsize(src), os.path.getsize(dst), "cached")
    cmd = [
        "ffmpeg", "-y", "-loglevel", "error",
        "-i", src,
        "-ar", str(rate),
        "-ac", str(channels),
        "-c:a", "libvorbis",
        "-q:a", str(quality),
        dst,
    ]
    res = subprocess.run(cmd, capture_output=True, text=True, creationflags=0x08000000 if os.name == "nt" else 0)
    if res.returncode != 0:
        raise RuntimeError(f"ffmpeg failed on {src}: {res.stderr}")
    return (os.path.getsize(src), os.path.getsize(dst), "ok")


def packbits16_encode(pixels_u16: np.ndarray) -> bytes:
    arr = pixels_u16.ravel()
    n = int(arr.size)
    if n == 0:
        return b""
    diffs = np.flatnonzero(arr[1:] != arr[:-1]) + 1
    starts = np.concatenate(([0], diffs))
    ends = np.concatenate((diffs, [n]))
    lengths = ends - starts
    vals = arr[starts]

    out = bytearray()
    lit_start = -1
    lit_len = 0

    def flush_lit():
        nonlocal lit_start, lit_len
        if lit_len <= 0:
            return
        pos = lit_start
        rem = lit_len
        while rem > 0:
            chunk = min(rem, 32768)
            out.extend(struct.pack("<H", chunk - 1))
            out.extend(arr[pos : pos + chunk].tobytes())
            pos += chunk
            rem -= chunk
        lit_start = -1
        lit_len = 0

    for st, ln, v in zip(starts.tolist(), lengths.tolist(), vals.tolist()):
        if ln >= 3:
            flush_lit()
            rem = ln
            while rem > 0:
                chunk = min(rem, 32768)
                out.extend(struct.pack("<HH", 0x8000 | (chunk - 1), v))
                rem -= chunk
        else:
            if lit_len == 0:
                lit_start = st
            lit_len += ln
    flush_lit()
    return bytes(out)


def convert_rgba_to_r16c(task):
    src, dst = task
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst) and os.path.getmtime(dst) >= os.path.getmtime(src) and os.path.getsize(dst) > 16:
        return (os.path.getsize(src), os.path.getsize(dst), "cached")
    raw = open(src, "rb").read()
    w, h = struct.unpack_from("<II", raw, 0)
    rgba = np.frombuffer(raw, dtype=np.uint8, offset=8).reshape(h, w, 4)
    r = rgba[:, :, 0].astype(np.uint16)
    g = rgba[:, :, 1].astype(np.uint16)
    b = rgba[:, :, 2].astype(np.uint16)
    a = rgba[:, :, 3].astype(np.uint16)

    has_translucent = bool(np.any((a > 16) & (a < 240)))
    if has_translucent:
        fmt = 1  # RGBA4444
        p16 = (((r >> 4) << 12) | ((g >> 4) << 8) | ((b >> 4) << 4) | (a >> 4)).astype("<u2")
    else:
        fmt = 0  # RGBA5551
        p16 = (((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (a >= 128).astype(np.uint16)).astype("<u2")

    payload = packbits16_encode(p16)
    hdr = struct.pack("<4sIII", b"R16C", w, h, fmt)
    with open(dst, "wb") as f:
        f.write(hdr)
        f.write(payload)
    return (len(raw), len(hdr) + len(payload), "ok")


def sync_file(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst) and os.path.getmtime(dst) >= os.path.getmtime(src) and os.path.getsize(dst) == os.path.getsize(src):
        return False
    shutil.copy2(src, dst)
    return True


def main():
    assets_src = os.path.join(REPO_ROOT, "assets")
    assets_dst = os.path.join(ROMFS, "assets")

    print("=== [1/4] Audio: CD Tracks (29), Voices CD (72), effects ===")
    # Remove obsolete old capitalized CD tracks so there are no duplicates in RomFS
    cd_dst_dir = os.path.join(assets_dst, "cd_audio")
    os.makedirs(cd_dst_dir, exist_ok=True)
    cd_src_dir = os.path.join(assets_src, "cd_audio")
    valid_cd = {os.path.basename(p) for p in glob.glob(os.path.join(cd_src_dir, "*.ogg"))}
    for old_f in glob.glob(os.path.join(cd_dst_dir, "*.ogg")):
        if os.path.basename(old_f) not in valid_cd:
            os.remove(old_f)

    audio_tasks = []
    # 29 PS1 CD tracks -> 32 kHz stereo Vorbis q2 (~96 kbps, crisp & compact for N3DS RomFS!)
    for p in sorted(glob.glob(os.path.join(cd_src_dir, "*.ogg"))):
        audio_tasks.append((p, os.path.join(cd_dst_dir, os.path.basename(p)), 32000, 2, 2))

    # 72 restored CD voices -> 24 kHz mono Vorbis q2 (~3.5 MB total)
    for p in sorted(glob.glob(os.path.join(assets_src, "voices_cd", "*.wav"))):
        base = os.path.splitext(os.path.basename(p))[0] + ".ogg"
        audio_tasks.append((p, os.path.join(assets_dst, "voices_cd", base), 24000, 2, 1))

    # The effects (PC-98 and the restored voices of the CD set) lie packed in memory and are unpacked while they sound:
    # as whole recordings they took 18 MB there, and their Vorbis had to be decoded at every start.
    effects = [(p, os.path.join(assets_dst, d, os.path.splitext(os.path.basename(p))[0] + ".brr")) for d in ("sfx_cd", "sfx_pc98") for p in sorted(glob.glob(os.path.join(assets_src, d, "*.wav")))]
    for d in ("sfx_cd", "sfx_pc98"):
        for p in glob.glob(os.path.join(assets_dst, d, "*.*")):
            if p.endswith(".ogg") or (p.endswith(".brr") and p not in {b for _, b in effects}):
                os.remove(p)
    made = pack_common.brr_sounds(effects)
    print(f"Effects BRR: {len(effects)} files ({made} new) | {sum(os.path.getsize(b) for _, b in effects) / 1e6:.2f} MB")

    a_in = a_out = a_new = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
        for sz_in, sz_out, st in ex.map(convert_audio_to_ogg, audio_tasks):
            a_in += sz_in
            a_out += sz_out
            if st == "ok":
                a_new += 1
    print(f"Audio OGG: {len(audio_tasks)} files ({a_new} new) | {a_in/1e6:.2f} MB -> {a_out/1e6:.2f} MB")

    pack_common.brr_pack(os.path.join(assets_dst, "snes_brr.bin"))

    print("\n=== [2/4] Textures: Packing ALL RGBA (west/**, orig/**, root, meta) -> 16-bit R16C ===")
    tex_tasks = []
    # Recursive west/ and orig/ (including ANI/ and portraits/)
    for ed in ("west", "orig"):
        ed_src = os.path.join(assets_src, ed)
        for root, _, files in os.walk(ed_src):
            rel = os.path.relpath(root, ed_src)
            for fn in sorted(files):
                if not fn.lower().endswith(".rgba") or (fn.startswith(("CAMP", "ROAD", "AFTER")) and fn.endswith("t.rgba")):   # 200-line set: not for 240 lines
                    continue
                if fn == "BEZEL_4_3.rgba":
                    continue
                src_p = os.path.join(root, fn)
                dst_dir = os.path.join(assets_dst, ed) if rel == "." else os.path.join(assets_dst, ed, rel)
                dst_p = os.path.join(dst_dir, os.path.splitext(fn)[0] + ".r16c")
                tex_tasks.append((src_p, dst_p))

    # Root assets/*.rgba (fonts, CLAB_MARK, icon)
    for p in sorted(glob.glob(os.path.join(assets_src, "*.rgba"))):
        dst_p = os.path.join(assets_dst, os.path.splitext(os.path.basename(p))[0] + ".r16c")
        tex_tasks.append((p, dst_p))

    # Any meta/*.rgba
    for p in sorted(glob.glob(os.path.join(assets_src, "meta", "*.rgba"))):
        dst_p = os.path.join(assets_dst, "meta", os.path.splitext(os.path.basename(p))[0] + ".r16c")
        tex_tasks.append((p, dst_p))

    t_in = t_out = t_new = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
        for sz_in, sz_out, st in ex.map(convert_rgba_to_r16c, tex_tasks):
            t_in += sz_in
            t_out += sz_out
            if st == "ok":
                t_new += 1
    print(f"Textures R16C: {len(tex_tasks)} files ({t_new} new) | {t_in/1e6:.2f} MB -> {t_out/1e6:.2f} MB")

    print("\n=== [3/4] Syncing SVGM (29), Scripts, Meta, Stages, Music PC-98, Backdrops, ANI ===")
    copied = 0
    # UltimaChip R (.svgm)
    uc_dst = os.path.join(assets_dst, "ultimachip_r")
    os.makedirs(uc_dst, exist_ok=True)
    for p in sorted(glob.glob(os.path.join(assets_src, "ultimachip_r", "*.svgm"))):
        if sync_file(p, os.path.join(uc_dst, os.path.basename(p))):
            copied += 1

    # Scripts (.tsv)
    for p in sorted(glob.glob(os.path.join(assets_src, "scripts", "*.tsv"))):
        if sync_file(p, os.path.join(assets_dst, "scripts", os.path.basename(p))):
            copied += 1

    # Small scenes (scripts/scenes/*.tsv)
    os.makedirs(os.path.join(assets_dst, "scripts", "scenes"), exist_ok=True)
    for p in sorted(glob.glob(os.path.join(assets_src, "scripts", "scenes", "*.tsv"))):
        if sync_file(p, os.path.join(assets_dst, "scripts", "scenes", os.path.basename(p))):
            copied += 1

    # Stages (.cfg)
    for p in sorted(glob.glob(os.path.join(assets_src, "stages", "*.cfg"))):
        if sync_file(p, os.path.join(assets_dst, "stages", os.path.basename(p))):
            copied += 1

    # Music PC-98 (PMD / PPS / ADPCM)
    for p in sorted(glob.glob(os.path.join(assets_src, "music_pc98", "*"))):
        if os.path.isfile(p) and sync_file(p, os.path.join(assets_dst, "music_pc98", os.path.basename(p))):
            copied += 1

    # Meta (skip cuts_base/ editor backups and raw .rgba which are already packed to .r16c)
    for p in sorted(glob.glob(os.path.join(assets_src, "meta", "*"))):
        if os.path.isfile(p) and not p.lower().endswith(".rgba"):
            if sync_file(p, os.path.join(assets_dst, "meta", os.path.basename(p))):
                copied += 1

    # West backdrops (BD*.bin) + West ANI/*.meta + Orig ANI/*.bin
    for p in sorted(glob.glob(os.path.join(assets_src, "west", "BD*.bin")) + glob.glob(os.path.join(assets_src, "west", "BG*_earth.top"))):
        if sync_file(p, os.path.join(assets_dst, "west", os.path.basename(p))):
            copied += 1
    for p in sorted(glob.glob(os.path.join(assets_src, "west", "ANI", "*.meta"))):
        if sync_file(p, os.path.join(assets_dst, "west", "ANI", os.path.basename(p))):
            copied += 1
    for p in sorted(glob.glob(os.path.join(assets_src, "orig", "ANI", "*.bin"))):
        if sync_file(p, os.path.join(assets_dst, "orig", "ANI", os.path.basename(p))):
            copied += 1

    # worldmap_nodes.cfg
    wm_cfg = os.path.join(assets_src, "worldmap_nodes.cfg")
    if os.path.exists(wm_cfg) and sync_file(wm_cfg, os.path.join(assets_dst, "worldmap_nodes.cfg")):
        copied += 1

    print(f"Synced {copied} data/SVGM/script/meta/backdrop files.")

    # Print total RomFS footprint
    total_bytes = sum(
        os.path.getsize(os.path.join(r, f))
        for r, _, fs in os.walk(ROMFS)
        for f in fs
    )
    print(f"\n=== [4/4] DONE! Total warsztat/porty/N3DSPort/romfs/ size: {total_bytes / (1024*1024):.2f} MB ===")


if __name__ == "__main__":
    main()
