#!/usr/bin/env python3
"""Convert X-Track PNG map tiles to LVGL binary tiles (LVGL 9.x, RGB565 + LZ4).

Input : <src>/<level>/<tileX>/<tileY>.png  (any subset of levels)
Output: <dst>/<level>/<tileX>/<tileY>.bin

The generated file layout is the one described in docs/app/map-tiles.md:
12-byte lv_image_header_t + 12-byte compression header + LZ4 block payload.
Requires Pillow, numpy and lz4 (pip install pillow numpy lz4).
"""
import argparse
import os
import struct
import sys
import time
from concurrent.futures import ProcessPoolExecutor, as_completed

# Size of the tile in pixels; all X-Track PNG tiles are 256x256.
TILE_SIZE = 256

# LVGL 9.x image header constants: magic 0x19, color format RGB565 (0x12),
# flags with LV_IMAGE_FLAGS_COMPRESSED (0x0008).
MAGIC = 0x19
CF_RGB565 = 0x12
FLAGS_COMPRESSED = 0x0008
# Compression method id in lv_image_compressed_t: LZ4.
METHOD_LZ4 = 0x02


def parse_levels(spec):
    levels = []
    for part in spec.split(','):
        part = part.strip()
        if not part:
            continue
        if '-' in part:
            lo, hi = part.split('-', 1)
            levels.extend(range(int(lo), int(hi) + 1))
        else:
            levels.append(int(part))
    return sorted(set(levels))


def existing_tile_valid(path):
    """A tile is skippable only if it is at least a full header and has the expected magic/dims."""
    try:
        if os.path.getsize(path) <= 24:
            return False
        with open(path, 'rb') as fp:
            hdr = fp.read(12)
        magic, cf, flags, w, h, stride, _ = struct.unpack('<BBHHHHH', hdr)
        return (magic == MAGIC and cf == CF_RGB565 and flags == FLAGS_COMPRESSED and
                w == TILE_SIZE and h == TILE_SIZE and stride == TILE_SIZE * 2)
    except (OSError, struct.error):
        return False


def convert_one(src):
    import lz4.block
    import numpy as np
    from PIL import Image

    im = Image.open(src).convert('RGB')
    w, h = im.size
    if w != TILE_SIZE or h != TILE_SIZE:
        raise ValueError('expected %dx%d tile, got %dx%d' % (TILE_SIZE, TILE_SIZE, w, h))
    arr = np.asarray(im, dtype=np.uint16)  # h x w x 3, RGB order
    rgb565 = ((arr[:, :, 0] >> 3) << 11) | ((arr[:, :, 1] >> 2) << 5) | (arr[:, :, 2] >> 3)
    data = rgb565.astype('<u2').tobytes()  # little-endian RGB565
    comp = lz4.block.compress(data, store_size=False)

    header = struct.pack('<BBHHHHH', MAGIC, CF_RGB565, FLAGS_COMPRESSED, w, h, w * 2, 0)
    compressed = struct.pack('<III', METHOD_LZ4, len(comp), len(data))
    return header + compressed + comp


def convert_group(args):
    level, tx, files, src_root, dst_root = args
    ok = skip = fail = 0
    errs = []
    for name in files:
        src = os.path.join(src_root, str(level), tx, name)
        dst_dir = os.path.join(dst_root, str(level), tx)
        dst = os.path.join(dst_dir, name[:-4] + '.bin')
        if existing_tile_valid(dst):
            skip += 1
            continue
        try:
            blob = convert_one(src)
            os.makedirs(dst_dir, exist_ok=True)
            tmp = dst + '.tmp'
            with open(tmp, 'wb') as fp:
                fp.write(blob)
            os.replace(tmp, dst)
            ok += 1
        except Exception as exc:  # noqa: BLE001 - report per-tile failure
            fail += 1
            if len(errs) < 3:
                errs.append('%s: %s' % (src, exc))
    return ok, skip, fail, errs


def main():
    ap = argparse.ArgumentParser(description='Convert X-Track PNG map tiles to LVGL RGB565+LZ4 .bin tiles')
    ap.add_argument('--src', required=True, help='source root containing <level>/<tileX>/<tileY>.png')
    ap.add_argument('--dst', required=True, help='output root, e.g. E:\\MAP or /media/sd/MAP')
    ap.add_argument('--levels', default='0-18', help='levels to convert, e.g. 0-18 or 12,16,18 (default 0-18)')
    ap.add_argument('--jobs', type=int, default=min(12, os.cpu_count() or 1), help='worker processes')
    ap.add_argument('--dry-run', action='store_true', help='list tile count only')
    args = ap.parse_args()
    args.jobs = max(1, args.jobs)

    levels = parse_levels(args.levels)
    tasks = []
    total = 0
    for lv in levels:
        lvp = os.path.join(args.src, str(lv))
        if not os.path.isdir(lvp):
            print('WARN: level directory missing: %s' % lvp, file=sys.stderr)
            continue
        for tx in sorted(os.listdir(lvp)):
            tp = os.path.join(lvp, tx)
            if not os.path.isdir(tp):
                continue
            files = sorted(f for f in os.listdir(tp) if f.lower().endswith('.png'))
            if files:
                tasks.append((lv, tx, files, args.src, args.dst))
                total += len(files)

    print('levels=%s tasks=%d tiles=%d src=%s dst=%s' % (levels, len(tasks), total, args.src, args.dst), flush=True)
    if args.dry_run:
        return 0

    t0 = time.time()
    total_ok = total_skip = total_fail = 0
    with ProcessPoolExecutor(max_workers=args.jobs) as ex:
        futures = [ex.submit(convert_group, t) for t in tasks]
        for done, fut in enumerate(as_completed(futures), 1):
            ok, skip, fail, errs = fut.result()
            total_ok += ok
            total_skip += skip
            total_fail += fail
            for e in errs:
                print('ERR %s' % e, flush=True)
            if done % 200 == 0 or done == len(tasks):
                elapsed = max(1e-9, time.time() - t0)
                print('progress groups=%d/%d ok=%d skip=%d fail=%d elapsed=%.0fs rate=%.1f tiles/s' % (
                    done, len(tasks), total_ok, total_skip, total_fail, elapsed,
                    (total_ok + total_skip) / elapsed), flush=True)

    print('DONE ok=%d skip=%d fail=%d elapsed=%.1fs' % (total_ok, total_skip, total_fail, time.time() - t0), flush=True)
    return 0 if total_fail == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
