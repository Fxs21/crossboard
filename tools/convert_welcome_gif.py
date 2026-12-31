#!/usr/bin/env python3
"""Convert Welcome.gif into the compact RGB565 welcome animation resource.

The input is a transparent-background animated GIF. Frames are composited on
black, cropped to the union of all visible pixels, mapped to a per-animation
RGB565 palette and stored as sparse deltas against the previous frame. Small
gaps between changed spans on the same row are merged to reduce header
overhead. The raw bundle is compressed as one LZ4 block with a deterministic
pure-Python encoder so the generated resource is reproducible everywhere.

Output: xtrack/resource/anim/welcome_anim_resource.c (generated, do not hand-edit).
Requires: Pillow and numpy.

Usage:
    python3 tools/convert_welcome_gif.py [--input GIF] [--output C]
"""

import argparse
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_INPUT = ROOT / "xtrack" / "assets" / "Welcome.gif"
DEFAULT_OUTPUT = ROOT / "xtrack" / "resource" / "anim" / "welcome_anim_resource.c"

SPAN_MERGE_GAP = 4
LZ4_HASH_BITS = 21
LZ4_HASH_MULT = 2654435761
LZ4_CHAIN_DEPTH = 32


def _write_ext_len(out, value):
    while value >= 255:
        out.append(255)
        value -= 255
    out.append(value)


def lz4_compress_block(src):
    """Greedy hash-chain LZ4 block encoder (raw block, no size prefix)."""
    size = len(src)
    out = bytearray()
    table = {}
    pos = 0
    anchor = 0

    def emit_match(literals, match_len, offset):
        lit_len = len(literals)
        code = match_len - 4
        out.append((min(lit_len, 15) << 4) | min(code, 15))
        if lit_len >= 15:
            _write_ext_len(out, lit_len - 15)
        out.extend(literals)
        out.extend(struct.pack("<H", offset))
        if code >= 15:
            _write_ext_len(out, code - 15)

    def emit_last(literals):
        lit_len = len(literals)
        out.append(min(lit_len, 15) << 4)
        if lit_len >= 15:
            _write_ext_len(out, lit_len - 15)
        out.extend(literals)

    while pos + 12 < size:
        key = (int.from_bytes(src[pos:pos + 4], "little") * LZ4_HASH_MULT) & ((1 << LZ4_HASH_BITS) - 1)
        candidates = table.get(key)
        best_len = 0
        best_ref = -1
        if candidates is not None:
            max_len = size - pos - 5
            for ref in reversed(candidates[-LZ4_CHAIN_DEPTH:]):
                offset = pos - ref
                if offset <= 0 or offset > 65535:
                    continue
                if src[ref:ref + 4] != src[pos:pos + 4]:
                    continue
                length = 4
                while length < max_len and src[ref + length] == src[pos + length]:
                    length += 1
                if length > best_len:
                    best_len = length
                    best_ref = ref
        entries = table.setdefault(key, [])
        entries.append(pos)
        if len(entries) > LZ4_CHAIN_DEPTH:
            del entries[0]
        if best_len >= 4:
            emit_match(src[anchor:pos], best_len, pos - best_ref)
            pos += best_len
            anchor = pos
        else:
            pos += 1
    emit_last(src[anchor:size])
    return bytes(out)


def rgb565(rgb):
    a = rgb.astype("uint16")
    return ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)


def parse_gif(path):
    im = Image.open(path)
    frames = []
    durations = []
    for i in range(im.n_frames):
        im.seek(i)
        duration = im.info.get("duration", 0)
        if duration <= 0:
            raise ValueError(f"frame {i} has no positive duration")
        frames.append(np.asarray(im.convert("RGBA")).copy())
        durations.append(int(duration))
    return frames, durations


def build_indices(frames):
    bbox = None
    for frame in frames:
        ys, xs = np.where(frame[:, :, 3] > 0)
        if len(xs) == 0:
            continue
        box = [int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1]
        if bbox is None:
            bbox = box
        else:
            bbox[0] = min(bbox[0], box[0]); bbox[1] = min(bbox[1], box[1])
            bbox[2] = max(bbox[2], box[2]); bbox[3] = max(bbox[3], box[3])
    if bbox is None:
        raise ValueError("GIF has no visible pixels")
    x0, y0, x1, y1 = bbox
    width, height = x1 - x0, y1 - y0
    colors = set()
    for frame in frames:
        alpha = frame[:, :, 3]
        if np.any((alpha != 0) & (alpha != 255)):
            raise ValueError("semi-transparent GIF pixels are not supported")
        rgb = frame[alpha == 255][:, :3]
        if len(rgb):
            colors.update(int(v) for v in np.unique(rgb565(rgb)))
    colors.discard(0)
    palette = [0] + sorted(colors)
    lut = np.full(65536, 255, dtype=np.uint8)
    for i, value in enumerate(palette):
        lut[value] = i
    indices = []
    for frame in frames:
        crop = frame[y0:y1, x0:x1]
        rgb = crop[:, :, :3].copy()
        rgb[crop[:, :, 3] == 0] = 0
        idx = lut[rgb565(rgb)]
        if int(idx.max(initial=0)) >= len(palette):
            raise ValueError("palette mapping failed")
        indices.append(idx)
    return width, height, palette, indices


def append_varint(out, value):
    while True:
        byte = value & 0x7F
        value >>= 7
        if value:
            out.append(byte | 0x80)
        else:
            out.append(byte)
            return


def encode_delta(frame, prev, gap):
    diff = frame != prev
    spans = []
    for y in np.flatnonzero(diff.any(axis=1)):
        d = np.diff(np.r_[False, diff[y], False].astype(np.int8))
        starts = np.flatnonzero(d == 1); ends = np.flatnonzero(d == -1)
        merged = []
        for start, end in zip(starts, ends):
            if merged and start - merged[-1][1] <= gap:
                merged[-1][1] = int(end)
            else:
                merged.append([int(start), int(end)])
        for start, end in merged:
            spans.append((int(y), start, end))
    out = bytearray()
    append_varint(out, len(spans))
    last_y = -1
    for y, start, end in spans:
        append_varint(out, y - last_y)
        append_varint(out, start)
        append_varint(out, end - start)
        out.extend(frame[y, start:end].tobytes())
        last_y = y
    return bytes(out)


def build_bundle(width, height, palette, durations, frames_raw):
    header = bytearray(b"WLCM")
    header += struct.pack("<HHHHHH", 1, width, height, len(palette), len(frames_raw), 0)
    header += struct.pack(f"<{len(palette)}H", *palette)
    header += struct.pack(f"<{len(durations)}H", *durations)
    header += struct.pack(f"<{len(frames_raw)}I", *[len(p) for p in frames_raw])
    return bytes(header), b"".join(frames_raw)


def write_c(path, compressed, raw_size, width, height, palette, durations, frame_count):
    lines = []
    lines.append("/**")
    lines.append(" * @file welcome_anim_resource.c")
    lines.append(" * @brief Generated Welcome boot animation resource (do not hand-edit)")
    lines.append(" *")
    lines.append(" * Source: xtrack/assets/Welcome.gif -> tools/convert_welcome_gif.py")
    lines.append(" * Format: WLCM v1 raw bundle in one LZ4 block. Raw bundle header:")
    lines.append(" *   magic[4] version u16 width u16 height u16 palette_count u16 frame_count u16 reserved u16")
    lines.append(" *   + palette RGB565 u16[palette_count] + durations u16[frame_count]")
    lines.append(" *   + frame_sizes u32[frame_count] + per-frame sparse delta payloads.")
    lines.append(" */")
    lines.append('#include "welcome_anim.h"')
    lines.append("")
    lines.append(f"#define WELCOME_ANIM_RAW_SIZE {raw_size}u")
    lines.append(f"#define WELCOME_ANIM_COMPRESSED_SIZE {len(compressed)}u")
    lines.append("")
    lines.append("const uint8_t welcome_anim_lz4[] = {")
    for off in range(0, len(compressed), 16):
        chunk = compressed[off:off + 16]
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in chunk) + ",")
    lines.append("};")
    lines.append("")
    lines.append("const welcome_anim_info_t welcome_anim_info = {")
    lines.append(f"    .width = {width},")
    lines.append(f"    .height = {height},")
    lines.append(f"    .palette_count = {len(palette)},")
    lines.append(f"    .frame_count = {frame_count},")
    lines.append(f"    .total_duration_ms = {sum(durations)},")
    lines.append(f"    .raw_size = WELCOME_ANIM_RAW_SIZE,")
    lines.append(f"    .compressed_size = WELCOME_ANIM_COMPRESSED_SIZE,")
    lines.append("};")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n", encoding="ascii")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--input", type=Path, default=DEFAULT_INPUT)
    ap.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    args = ap.parse_args()
    source, durations = parse_gif(args.input)
    width, height, palette, indices = build_indices(source)
    frames_raw = []
    prev = np.zeros((height, width), dtype=np.uint8)
    for frame in indices:
        frames_raw.append(encode_delta(frame, prev, SPAN_MERGE_GAP))
        prev = frame
    header, payload = build_bundle(width, height, palette, durations, frames_raw)
    raw = header + payload
    compressed = lz4_compress_block(raw)
    write_c(args.output, compressed, len(raw), width, height, palette, durations, len(indices))
    print(f"source: {args.input.name}, {len(indices)} frames, {sum(durations)} ms")
    print(f"content: {width}x{height}, {len(palette)} RGB565 colors")
    print(f"raw bundle: {len(raw)} bytes, LZ4: {len(compressed)} bytes")
    print(f"wrote: {args.output}")


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"error: {exc}", file=sys.stderr)
        sys.exit(1)
