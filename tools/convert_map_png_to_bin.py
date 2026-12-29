#!/usr/bin/env python3
"""Recursively convert PNG map tiles into LVGL 9 RGB565 + LZ4 .bin tiles.

Default mode is IN-PLACE: every PNG found under the root directory gets a
sibling .bin with the same stem (e.g. 16/53576/26913.png -> 16/53576/26913.bin).
The source PNG files are never modified or deleted.

The output format is the LVGL binary image format used by xtrack's map page
(256x256 pixels):
    12-byte lv_image_header_t
      + 12-byte lv_image_compressed_t
      + LZ4 block payload (decompresses to 256*256*2 = 131072 bytes of RGB565)
  header: magic=0x19, cf=0x12 (RGB565), flags=0x0008 (compressed),
          w=256, h=256, stride=512
  compression header: method=0x02 (LZ4), compressed_size, raw_size=131072

Dependencies:
    pip install pillow numpy lz4

Examples:
    # convert map/wuhan-level18 in-place (default root is relative to repo)
    python3 tools/convert_map_png_to_bin.py

    # only inspect what would be converted
    python3 tools/convert_map_png_to_bin.py --dry-run

    # write to another tree instead of in-place
    python3 tools/convert_map_png_to_bin.py --output-dir /path/to/MAP

    # regenerate already existing .bin files
    python3 tools/convert_map_png_to_bin.py --overwrite
"""
import argparse
import os
import struct
import sys
import time
from concurrent.futures import ProcessPoolExecutor, as_completed

TILE_SIZE = 256
MAGIC = 0x19            # LV_IMAGE_HEADER_MAGIC
CF_RGB565 = 0x12        # LV_COLOR_FORMAT_RGB565
FLAGS_COMPRESSED = 0x0008
METHOD_LZ4 = 0x02       # LV_IMAGE_COMPRESS_LZ4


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
    """Return the .bin byte string for one 256x256 PNG tile."""
    import lz4.block
    import numpy as np
    from PIL import Image

    im = Image.open(src).convert('RGB')
    w, h = im.size
    if w != TILE_SIZE or h != TILE_SIZE:
        raise ValueError('expected %dx%d tile, got %dx%d' % (TILE_SIZE, TILE_SIZE, w, h))

    arr = np.asarray(im, dtype=np.uint16)  # h x w x 3, RGB order
    rgb565 = ((arr[:, :, 0] >> 3) << 11) | ((arr[:, :, 1] >> 2) << 5) | (arr[:, :, 2] >> 3)
    raw = rgb565.astype('<u2').tobytes()  # little-endian RGB565
    compressed = lz4.block.compress(raw, store_size=False)

    header = struct.pack('<BBHHHHH', MAGIC, CF_RGB565, FLAGS_COMPRESSED, w, h, w * 2, 0)
    comp_header = struct.pack('<III', METHOD_LZ4, len(compressed), len(raw))
    return header + comp_header + compressed


def convert_group(args):
    """Process one directory's PNG files; returns (ok, skip, fail, errors)."""
    src_dir, files, dst_dir, overwrite = args
    ok = skip = fail = 0
    errors = []
    for name in files:
        src = os.path.join(src_dir, name)
        dst = os.path.join(dst_dir, os.path.splitext(name)[0] + '.bin')
        try:
            if not overwrite and existing_tile_valid(dst):
                skip += 1
                continue
            blob = convert_one(src)
            os.makedirs(dst_dir, exist_ok=True)
            tmp = dst + '.tmp'
            with open(tmp, 'wb') as fp:
                fp.write(blob)
            os.replace(tmp, dst)
            ok += 1
        except Exception as exc:  # noqa: BLE001 - report per-tile failure
            fail += 1
            if len(errors) < 3:
                errors.append('%s: %s' % (src, exc))
    return ok, skip, fail, errors


def main():
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    default_root = os.path.join(repo_root, 'map', 'wuhan-level18')

    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--root', default=default_root,
                    help='root directory to search recursively for PNG files '
                         '(default: <repo>/map/wuhan-level18)')
    ap.add_argument('--output-dir', default=None,
                    help='write .bin under this directory preserving the relative path; '
                         'default: None = in-place next to each PNG')
    ap.add_argument('--jobs', type=int, default=min(12, os.cpu_count() or 1),
                    help='number of worker processes (default: min(12, cpu_count))')
    ap.add_argument('--overwrite', action='store_true',
                    help='regenerate .bin even if it already exists')
    ap.add_argument('--dry-run', action='store_true',
                    help='only count files that would be processed, do not write anything')
    args = ap.parse_args()

    root = os.path.realpath(args.root)
    if not os.path.isdir(root):
        print('ERROR: root directory not found: %s' % root, file=sys.stderr)
        return 2

    dst_root = os.path.realpath(args.output_dir) if args.output_dir else None
    tasks = []
    total_png = 0
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        files = sorted(f for f in filenames if f.lower().endswith('.png'))
        if not files:
            continue
        if dst_root is not None:
            rel = os.path.relpath(dirpath, root)
            dst_dir = os.path.join(dst_root, rel) if rel != '.' else dst_root
        else:
            dst_dir = dirpath
        tasks.append((dirpath, files, dst_dir, args.overwrite))
        total_png += len(files)

    print('root=%s output=%s png=%d dirs=%d' % (
        root, dst_root if dst_root else 'in-place next to each PNG', total_png, len(tasks)), flush=True)
    if args.dry_run:
        return 0

    t0 = time.time()
    total_ok = total_skip = total_fail = 0
    with ProcessPoolExecutor(max_workers=max(1, args.jobs)) as ex:
        futures = [ex.submit(convert_group, t) for t in tasks]
        for done, fut in enumerate(as_completed(futures), 1):
            ok, skip, fail, errors = fut.result()
            total_ok += ok
            total_skip += skip
            total_fail += fail
            for err in errors:
                print('ERR %s' % err, flush=True)
            if done % 50 == 0 or done == len(tasks):
                elapsed = max(1e-9, time.time() - t0)
                print('progress dirs=%d/%d ok=%d skip=%d fail=%d elapsed=%.0fs rate=%.1f tiles/s' % (
                    done, len(tasks), total_ok, total_skip, total_fail, elapsed,
                    (total_ok + total_skip) / elapsed), flush=True)

    print('DONE ok=%d skip=%d fail=%d elapsed=%.1fs' % (
        total_ok, total_skip, total_fail, time.time() - t0), flush=True)
    return 0 if total_fail == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
