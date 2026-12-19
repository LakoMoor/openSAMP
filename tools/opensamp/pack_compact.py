#!/usr/bin/env python3
"""
pack_compact.py - Build a self-contained, ultra-compact playable GTA:SA folder.

Compresses:
  1. models/*.img & anim/*.img -> Hybrid VER2 + ZIMG (Seekable Zstd-15/19, 100% lossless)
  2. audio/SFX/*               -> ZSFX (Seekable Opus 16-28 kbps, decoded on the fly in cdstream_linux.cpp)
  3. audio/streams/*           -> Re-encoded Ogg Vorbis (32-48 kbps, or optional --no-radio) + updated TrakLkup.dat
  4. movies/*.mpg              -> Re-encoded low-bitrate MPEG-1
  5. Skips Windows-only binaries/junk (gta_sa.exe, *.dll, sa-port, ReadMe, desktop.ini)
"""

import argparse
import array
import concurrent.futures
import ctypes
import os
import shutil
import struct
import subprocess
import sys
import time

ZSTD_LIB_PATH = "/opt/homebrew/lib/libzstd.dylib"
OPUS_LIB_PATH = "/opt/homebrew/lib/libopus.dylib"
FFMPEG_BIN = "/opt/homebrew/bin/ffmpeg"

STREAM_KEY = bytes(
    [
        b ^ i
        for i, b in enumerate(
            [
                0xEA, 0x3B, 0xC6, 0xA2, 0x9E, 0xAD, 0x12, 0xF4,
                0x40, 0xB9, 0xDD, 0x28, 0x91, 0xE5, 0xF1, 0xFE,
            ]
        )
    ]
)

RADIO_PACKS = {"CH", "CO", "CR", "DS", "HC", "MH", "MR", "NJ", "RE", "RG", "TK", "ADVERTS"}
SPEECH_SFX_PACKS = {"SPC_GA", "SPC_NA", "SPC_PA", "SPC_EA", "SPC_FA", "SCRIPT"}
SKIP_TOP_LEVEL = {
    "gta_sa.exe", "sa-port", "vorbis.dll", "vorbisfile.dll", "ogg.dll",
    "eax.dll", "readme", "desktop.ini", "stream.ini", "audio", "models", "anim", "movies",
}


def load_zstd():
    lib = ctypes.CDLL(ZSTD_LIB_PATH)
    lib.ZSTD_compressBound.argtypes = [ctypes.c_size_t]
    lib.ZSTD_compressBound.restype = ctypes.c_size_t
    lib.ZSTD_compress.argtypes = [
        ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_int
    ]
    lib.ZSTD_compress.restype = ctypes.c_size_t
    lib.ZSTD_isError.argtypes = [ctypes.c_size_t]
    lib.ZSTD_isError.restype = ctypes.c_uint
    return lib


def zstd_compress_bytes(lib, data: bytes, level: int = 15) -> bytes:
    if not data:
        return b""
    bound = lib.ZSTD_compressBound(len(data))
    dst = ctypes.create_string_buffer(bound)
    res = lib.ZSTD_compress(dst, bound, data, len(data), level)
    if lib.ZSTD_isError(res):
        raise RuntimeError(f"ZSTD_compress failed: {res}")
    return dst.raw[:res]


def load_opus():
    lib = ctypes.CDLL(OPUS_LIB_PATH)
    lib.opus_encoder_create.argtypes = [ctypes.c_int32, ctypes.c_int, ctypes.c_int, ctypes.POINTER(ctypes.c_int)]
    lib.opus_encoder_create.restype = ctypes.c_void_p
    lib.opus_encoder_destroy.argtypes = [ctypes.c_void_p]
    lib.opus_encoder_destroy.restype = None
    lib.opus_encoder_ctl.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int32]
    lib.opus_encoder_ctl.restype = ctypes.c_int
    lib.opus_encode.argtypes = [
        ctypes.c_void_p, ctypes.POINTER(ctypes.c_int16), ctypes.c_int, ctypes.c_void_p, ctypes.c_int32
    ]
    lib.opus_encode.restype = ctypes.c_int32
    return lib


# ---- 1. ZIMG (Seekable Zstd for .img archives) ----
def _compress_zimg_chunk(args):
    chunk, level = args
    lib = load_zstd()
    return zstd_compress_bytes(lib, chunk, level)


def pack_zimg(src_path: str, dst_path: str, block_size: int = 262144, level: int = 15, workers: int = 8):
    orig_size = os.path.getsize(src_path)
    with open(src_path, "rb") as f:
        head = f.read(8)
        dir_end = 0
        if head[:4] == b"VER2":
            num_entries = struct.unpack("<I", head[4:8])[0]
            dir_end = ((8 + num_entries * 32) + 2047) & ~2047
            if dir_end > orig_size:
                dir_end = 0
        f.seek(0)
        prefix = f.read(dir_end) if dir_end > 0 else b""
        body_size = orig_size - dir_end
        num_blocks = (body_size + block_size - 1) // block_size
        chunks = []
        for _ in range(num_blocks):
            chunks.append((f.read(block_size), level))

    with concurrent.futures.ProcessPoolExecutor(max_workers=workers) as ex:
        comp_blocks = list(ex.map(_compress_zimg_chunk, chunks, chunksize=8))

    header_size = 24 + (num_blocks + 1) * 8
    cur_off = dir_end + header_size
    offsets = []
    for cb in comp_blocks:
        offsets.append(cur_off)
        cur_off += len(cb)
    offsets.append(cur_off)

    os.makedirs(os.path.dirname(dst_path), exist_ok=True)
    with open(dst_path, "wb") as out:
        if prefix:
            out.write(prefix)
        out.write(struct.pack("<4sIIIQ", b"ZIMG", 1, block_size, num_blocks, orig_size))
        out.write(struct.pack(f"<{len(offsets)}Q", *offsets))
        for cb in comp_blocks:
            out.write(cb)

    new_size = os.path.getsize(dst_path)
    print(f"  [ZIMG] {os.path.basename(src_path):16s}: {orig_size/1e6:6.1f} MB -> {new_size/1e6:6.1f} MB ({new_size/orig_size*100:4.1f}%)")


# ---- 2. ZSFX (Seekable Opus-SFX for audio/SFX/*) ----
def _resample_to_48k(pcm_bytes: bytes, src_rate: int):
    src = array.array("h")
    src.frombytes(pcm_bytes)
    n_src = len(src)
    if n_src == 0 or src_rate <= 0:
        return array.array("h"), 0
    if src_rate == 48000:
        return src, n_src
    n_dst = max(1, int(round(n_src * 48000.0 / float(src_rate))))
    dst = array.array("h", [0]) * n_dst
    if n_src == 1:
        v = src[0]
        for i in range(n_dst):
            dst[i] = v
        return dst, n_dst
    ratio = float(n_src - 1) / float(n_dst - 1) if n_dst > 1 else 0.0
    for i in range(n_dst):
        pos = i * ratio
        i0 = int(pos)
        if i0 + 1 >= n_src:
            dst[i] = src[n_src - 1]
        else:
            frac = pos - i0
            v = int(src[i0] * (1.0 - frac) + src[i0 + 1] * frac)
            if v > 32767:
                v = 32767
            elif v < -32768:
                v = -32768
            dst[i] = v
    return dst, n_dst


def _encode_sfx_bank_worker(args):
    src_path, orig_off, orig_size, bitrate = args
    zstd = load_zstd()
    opus = load_opus()
    err = ctypes.c_int(0)
    # OPUS_APPLICATION_AUDIO = 2049, OPUS_SET_BITRATE_REQUEST = 4002, OPUS_SET_COMPLEXITY_REQUEST = 4010
    enc = opus.opus_encoder_create(48000, 1, 2049, ctypes.byref(err))
    if not enc or err.value != 0:
        raise RuntimeError(f"opus_encoder_create failed: {err.value}")
    opus.opus_encoder_ctl(enc, 4002, bitrate)
    opus.opus_encoder_ctl(enc, 4010, 5)
    out_pkt = ctypes.create_string_buffer(4096)

    with open(src_path, "rb") as f:
        f.seek(orig_off)
        bank_data = f.read(orig_size)

    hdr_bytes = bank_data[:4804]
    pcm_area = bank_data[4804:]
    num_sounds = struct.unpack("<H", hdr_bytes[:2])[0]
    if num_sounds > 400:
        num_sounds = 400

    z_hdr = zstd_compress_bytes(zstd, hdr_bytes, 15)
    parts = [struct.pack("<I", len(z_hdr)), z_hdr, struct.pack("<HH", num_sounds, 0)]

    for s in range(num_sounds):
        snd_off, loop_off, freq, headroom = struct.unpack("<iiHh", hdr_bytes[4 + s * 12 : 4 + (s + 1) * 12])
        if s + 1 < num_sounds:
            next_off = struct.unpack("<i", hdr_bytes[4 + (s + 1) * 12 : 8 + (s + 1) * 12])[0]
        else:
            next_off = len(pcm_area)
        snd_pcm = pcm_area[snd_off:next_off]
        orig_pcm_bytes = len(snd_pcm) & ~1  # even 16-bit samples
        snd_pcm = snd_pcm[:orig_pcm_bytes]

        if orig_pcm_bytes < 2048 or freq < 4000 or freq > 48000:
            payload = zstd_compress_bytes(zstd, snd_pcm, 15) if orig_pcm_bytes > 0 else b""
            parts.append(struct.pack("<IHBBI", orig_pcm_bytes, freq, 0, 0, len(payload)))
            parts.append(payload)
        else:
            # Reset encoder state (OPUS_RESET_STATE = 4028)
            opus.opus_encoder_ctl(enc, 4028, 0)
            pcm48, total48 = _resample_to_48k(snd_pcm, freq)
            # Append 312 lookahead samples + pad to multiple of 960
            pad_len = 312
            rem = (len(pcm48) + pad_len) % 960
            if rem != 0:
                pad_len += 960 - rem
            pcm48.extend([0] * pad_len)
            buf_type = ctypes.c_int16 * len(pcm48)
            c_pcm = buf_type.from_buffer(pcm48)
            pkts = [struct.pack("<I", total48)]
            n_frames = len(pcm48) // 960
            base_ptr = ctypes.addressof(c_pcm)
            for fi in range(n_frames):
                frame_ptr = ctypes.cast(base_ptr + fi * 960 * 2, ctypes.POINTER(ctypes.c_int16))
                nbytes = opus.opus_encode(enc, frame_ptr, 960, out_pkt, 4096)
                if nbytes < 0:
                    raise RuntimeError(f"opus_encode failed: {nbytes}")
                pkts.append(struct.pack("<H", nbytes))
                pkts.append(out_pkt.raw[:nbytes])
            payload = b"".join(pkts)
            parts.append(struct.pack("<IHBBI", orig_pcm_bytes, freq, 1, 0, len(payload)))
            parts.append(payload)

    opus.opus_encoder_destroy(enc)
    return orig_off, orig_size, b"".join(parts)


def pack_all_sfx(src_root: str, dst_root: str, workers: int = 8):
    with open(os.path.join(src_root, "audio/CONFIG/PakFiles.dat"), "rb") as f:
        pf = f.read()
    packs = [pf[i : i + 9].split(b"\0")[0].decode() for i in range(0, len(pf), 52)]

    with open(os.path.join(src_root, "audio/CONFIG/BankLkup.dat"), "rb") as f:
        bl = f.read()

    banks_by_pack = {i: [] for i in range(len(packs))}
    for idx in range(0, len(bl), 12):
        p, off, nbytes = struct.unpack("<BxxxII", bl[idx : idx + 12])
        if p < len(packs):
            # Bank size in file is 4804 (tBankHeader) + nbytes (PCM)
            banks_by_pack[p].append((off, 4804 + nbytes))

    os.makedirs(os.path.join(dst_root, "audio/SFX"), exist_ok=True)
    for p_idx, pname in enumerate(packs):
        if not pname:
            continue
        src_path = os.path.join(src_root, "audio/SFX", pname)
        dst_path = os.path.join(dst_root, "audio/SFX", pname)
        orig_file_size = os.path.getsize(src_path)
        banks = sorted(banks_by_pack[p_idx], key=lambda x: x[0])
        bitrate = 16000 if pname in SPEECH_SFX_PACKS else 28000

        tasks = [(src_path, off, sz, bitrate) for (off, sz) in banks]
        with concurrent.futures.ProcessPoolExecutor(max_workers=workers) as ex:
            results = list(ex.map(_encode_sfx_bank_worker, tasks, chunksize=2))

        header_size = 24 + len(results) * 24
        cur_off = header_size
        dir_entries = []
        for orig_off, orig_sz, blob in results:
            dir_entries.append((orig_off, orig_sz, cur_off, len(blob)))
            cur_off += len(blob)

        with open(dst_path, "wb") as out:
            out.write(struct.pack("<4sIQII", b"ZSFX", 1, orig_file_size, len(dir_entries), 0))
            for orig_off, orig_sz, comp_off, comp_sz in dir_entries:
                out.write(struct.pack("<QIQI", orig_off, orig_sz, comp_off, comp_sz))
            for _, _, blob in results:
                out.write(blob)

        new_size = os.path.getsize(dst_path)
        print(f"  [ZSFX] {pname:16s}: {orig_file_size/1e6:6.1f} MB -> {new_size/1e6:6.1f} MB ({new_size/orig_file_size*100:4.1f}%)")


# ---- 3. Re-encode audio/streams/* (Ogg Vorbis 32-48 kbps + TrakLkup.dat) ----
def xform_bytes(data: bytes, virtual_offset: int) -> bytes:
    ba = bytearray(data)
    key = STREAM_KEY
    for i in range(len(ba)):
        ba[i] ^= key[(virtual_offset + i) & 15]
    return bytes(ba)


def _make_silent_ogg(freq: int = 22050) -> bytes:
    cmd = [
        FFMPEG_BIN, "-v", "error", "-f", "lavfi", "-i", f"anullsrc=r={freq}:cl=mono",
        "-t", "0.25", "-c:a", "libvorbis", "-q:a", "-1", "-f", "ogg", "pipe:1",
    ]
    return subprocess.check_output(cmd)


def _reencode_ogg(raw_ogg: bytes, mono: bool, quality: str) -> bytes:
    cmd = [
        FFMPEG_BIN, "-v", "error", "-f", "ogg", "-i", "pipe:0",
        "-c:a", "libvorbis", "-q:a", quality,
    ]
    if mono:
        cmd += ["-ac", "1"]
    cmd += ["-f", "ogg", "pipe:1"]
    p = subprocess.run(cmd, input=raw_ogg, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.returncode != 0 or len(p.stdout) < 32:
        return raw_ogg
    return p.stdout


def _process_stream_track_worker(args):
    track_id, src_pack_path, orig_off, orig_nbytes, pname, no_radio = args
    with open(src_pack_path, "rb") as f:
        f.seek(orig_off)
        raw_hdr = f.read(8068)
        raw_body = f.read(orig_nbytes)

    hdr = bytearray(xform_bytes(raw_hdr, orig_off))
    body = xform_bytes(raw_body, orig_off + 8068)
    num_streams = struct.unpack("<h", hdr[8064:8066])[0]
    if num_streams < 1 or num_streams > 8:
        num_streams = 1

    # Re-encode each sub-stream
    new_streams = []
    cur = 0
    for s in range(num_streams):
        s_bytes, s_freq, s_hr = struct.unpack("<IHh", hdr[8000 + s * 8 : 8008 + s * 8])
        sub = body[cur : cur + s_bytes]
        cur += s_bytes
        if not sub:
            new_streams.append(b"")
            continue
        if no_radio and pname in RADIO_PACKS:
            re_sub = _make_silent_ogg(s_freq if s_freq >= 8000 else 22050)
        else:
            # Talk/Cutscenes/Adverts -> mono q=-1 (~32 kbps); Music radio -> stereo q=-1 (~48 kbps)
            is_mono = pname in {"CUTSCENE", "ADVERTS", "TK", "AA", "AMBIENCE"}
            re_sub = _reencode_ogg(sub, mono=is_mono, quality="-1")
            if len(re_sub) >= len(sub):
                re_sub = sub
        struct.pack_into("<I", hdr, 8000 + s * 8, len(re_sub))
        new_streams.append(re_sub)

    new_body = b"".join(new_streams)
    return track_id, bytes(hdr), new_body


def pack_all_streams(src_root: str, dst_root: str, no_radio: bool = False, workers: int = 8):
    with open(os.path.join(src_root, "audio/CONFIG/StrmPaks.dat"), "rb") as f:
        sp = f.read()
    packs = [sp[i : i + 9].split(b"\0")[0].decode() for i in range(0, len(sp), 16)]

    with open(os.path.join(src_root, "audio/CONFIG/TrakLkup.dat"), "rb") as f:
        tl = f.read()
    num_tracks = len(tl) // 12

    tracks_by_pack = {i: [] for i in range(len(packs))}
    orig_lookup = []
    for tid in range(num_tracks):
        p, off, nbytes = struct.unpack("<BxxxII", tl[tid * 12 : (tid + 1) * 12])
        orig_lookup.append([p, off, nbytes])
        if p < len(packs) and packs[p]:
            tracks_by_pack[p].append((tid, off, nbytes))

    new_lookup = [list(x) for x in orig_lookup]
    os.makedirs(os.path.join(dst_root, "audio/streams"), exist_ok=True)

    for p_idx, pname in enumerate(packs):
        if not pname:
            continue
        src_pack = os.path.join(src_root, "audio/streams", pname)
        dst_pack = os.path.join(dst_root, "audio/streams", pname)
        if not os.path.exists(src_pack):
            continue
        orig_file_size = os.path.getsize(src_pack)
        tlist = sorted(tracks_by_pack[p_idx], key=lambda x: x[1])
        tasks = [(tid, src_pack, off, nb, pname, no_radio) for (tid, off, nb) in tlist]

        with concurrent.futures.ProcessPoolExecutor(max_workers=workers) as ex:
            results = list(ex.map(_process_stream_track_worker, tasks, chunksize=4))

        cur_off = 0
        with open(dst_pack, "wb") as out:
            for tid, hdr_plain, body_plain in results:
                out.write(xform_bytes(hdr_plain, cur_off))
                out.write(xform_bytes(body_plain, cur_off + 8068))
                new_lookup[tid][1] = cur_off
                new_lookup[tid][2] = len(body_plain)
                cur_off += 8068 + len(body_plain)

        new_size = os.path.getsize(dst_pack)
        print(f"  [OGG ] {pname:16s}: {orig_file_size/1e6:6.1f} MB -> {new_size/1e6:6.1f} MB ({new_size/orig_file_size*100:4.1f}%)")

    # Write updated TrakLkup.dat
    dst_tl = os.path.join(dst_root, "audio/CONFIG/TrakLkup.dat")
    with open(dst_tl, "wb") as f:
        for p, off, nb in new_lookup:
            f.write(struct.pack("<BxxxII", p, off, nb))


# ---- 4. Copy small assets & compress movies ----
def copy_base_files(src_root: str, dst_root: str):
    os.makedirs(dst_root, exist_ok=True)
    for entry in os.listdir(src_root):
        if entry.lower() in SKIP_TOP_LEVEL:
            continue
        sp = os.path.join(src_root, entry)
        dp = os.path.join(dst_root, entry)
        if os.path.isdir(sp):
            if os.path.exists(dp):
                shutil.rmtree(dp)
            shutil.copytree(sp, dp)
        else:
            shutil.copy2(sp, dp)

    # Copy audio/CONFIG
    shutil.copytree(
        os.path.join(src_root, "audio/CONFIG"),
        os.path.join(dst_root, "audio/CONFIG"),
        dirs_exist_ok=True,
    )

    # Copy non-.img files in models/ and anim/
    for sub in ("models", "anim"):
        src_sub = os.path.join(src_root, sub)
        dst_sub = os.path.join(dst_root, sub)
        os.makedirs(dst_sub, exist_ok=True)
        for entry in os.listdir(src_sub):
            if entry.lower().endswith(".img"):
                continue
            sp = os.path.join(src_sub, entry)
            dp = os.path.join(dst_sub, entry)
            if os.path.isdir(sp):
                if os.path.exists(dp):
                    shutil.rmtree(dp)
                shutil.copytree(sp, dp)
            else:
                shutil.copy2(sp, dp)

    # Compress movies/*.mpg
    src_mov = os.path.join(src_root, "movies")
    dst_mov = os.path.join(dst_root, "movies")
    os.makedirs(dst_mov, exist_ok=True)
    for entry in os.listdir(src_mov):
        sp = os.path.join(src_mov, entry)
        dp = os.path.join(dst_mov, entry)
        if entry.lower().endswith(".mpg"):
            cmd = [
                FFMPEG_BIN, "-v", "error", "-y", "-i", sp,
                "-c:v", "mpeg1video", "-b:v", "600k", "-c:a", "mp2", "-b:a", "64k", dp,
            ]
            r = subprocess.run(cmd)
            if r.returncode != 0:
                shutil.copy2(sp, dp)
        else:
            shutil.copy2(sp, dp)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", default="/Users/lakomoor/ported/gtasa/GTA_SA_1.0")
    ap.add_argument("--dst", default="/Users/lakomoor/ported/gtasa/GTA_SA_Compact")
    ap.add_argument("--no-radio", action="store_true", help="Replace music radio stations with tiny silent stubs")
    ap.add_argument("--zstd-level", type=int, default=15)
    ap.add_argument("--workers", type=int, default=8)
    args = ap.parse_args()

    t0 = time.time()
    print(f"=== Packing GTA:SA Compact -> {args.dst} (no_radio={args.no_radio}, zstd={args.zstd_level}) ===")
    copy_base_files(args.src, args.dst)

    print("\n[1/3] Compressing .img archives (ZIMG lossless Zstd)...")
    img_list = [
        "models/gta3.img", "models/gta_int.img", "models/player.img", "models/cutscene.img",
        "anim/cuts.img", "anim/anim.img",
    ]
    for rel in img_list:
        sp = os.path.join(args.src, rel)
        dp = os.path.join(args.dst, rel)
        if os.path.exists(sp):
            pack_zimg(sp, dp, level=args.zstd_level, workers=args.workers)

    print("\n[2/3] Compressing audio/SFX banks (ZSFX Opus 16-28 kbps)...")
    pack_all_sfx(args.src, args.dst, workers=args.workers)

    print("\n[3/3] Re-encoding audio/streams (Ogg Vorbis 32-48 kbps)...")
    pack_all_streams(args.src, args.dst, no_radio=args.no_radio, workers=args.workers)

    elapsed = time.time() - t0
    print(f"\nDone in {elapsed:.1f}s!")


if __name__ == "__main__":
    main()
