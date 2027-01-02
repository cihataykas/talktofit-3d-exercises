#!/usr/bin/env python3
"""Compares two folders of frame-NNN.png, e.g. the Swift and the Qt player.

    compare_frames.py swift/ qt/ --backdrop qt-bg/frame-000.png --out report/

Per frame: the silhouette of what is drawn over the backdrop (IoU, centroid
shift), the colour difference over the whole picture and over the body, and
a picture with both and their difference. Needs numpy and Pillow.
"""
import argparse
import csv
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


def load(path):
    return np.asarray(Image.open(path).convert('RGB')).astype(np.int16)


def mask(img, backdrop, threshold):
    return np.abs(img - backdrop).sum(axis=2) > threshold


def centroid(m):
    ys, xs = np.nonzero(m)
    return (xs.mean(), ys.mean()) if len(xs) else (math.nan, math.nan)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('a', type=Path, help='reference frames (Swift)')
    ap.add_argument('b', type=Path, help='frames to check (Qt)')
    ap.add_argument('--backdrop', type=Path, required=True, help='a frame with only the backdrop')
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--threshold', type=int, default=30, help='sum of |RGB| over the backdrop that counts as drawn')
    ap.add_argument('--labels', default='Swift,Qt')
    ap.add_argument('--also', nargs=3, type=Path, metavar=('A2', 'B2', 'BACKDROP2'),
                    help='the same frames on another backdrop, e.g. darkest: a pixel is drawn if it stands '
                         'out on either backdrop, so light and dark parts both count')
    ap.add_argument('--also-threshold', type=int, default=60)
    args = ap.parse_args()
    la, lb = args.labels.split(',')
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / 'frames').mkdir(exist_ok=True)

    backdrop = load(args.backdrop)
    names = sorted(p.name for p in args.a.glob('frame-*.png'))
    rows = []
    thumbs = []
    for name in names:
        a, b = load(args.a / name), load(args.b / name)
        if a.shape != b.shape:
            raise SystemExit(f'{name}: {a.shape} and {b.shape} differ')
        ma, mb = mask(a, backdrop, args.threshold), mask(b, backdrop, args.threshold)
        if args.also:
            a2, b2, bd2 = args.also
            backdrop2 = load(bd2)
            ma |= mask(load(a2 / name), backdrop2, args.also_threshold)
            mb |= mask(load(b2 / name), backdrop2, args.also_threshold)
        union, inter = (ma | mb).sum(), (ma & mb).sum()
        ca, cb = centroid(ma), centroid(mb)
        diff = np.abs(a - b)
        mse = (diff.astype(np.float64) ** 2).mean()
        body = ma | mb
        rows.append({
            'frame': int(name[6:9]),
            'iou': inter / union if union else 1.0,
            'only_a_px': int((ma & ~mb).sum()),
            'only_b_px': int((mb & ~ma).sum()),
            'centroid_dx': cb[0] - ca[0],
            'centroid_dy': cb[1] - ca[1],
            'mae': diff.mean(),
            'psnr': 10 * math.log10(255 ** 2 / mse) if mse else math.inf,
            'body_mae': diff[body].mean() if body.any() else 0.0,
            'body_mean_a': a[ma].mean(axis=0).round(1).tolist(),
            'body_mean_b': b[mb].mean(axis=0).round(1).tolist(),
        })
        # Both, the colour difference, and the silhouettes: white both,
        # red only in A, cyan only in B.
        heat = np.clip(diff.sum(axis=2) * 2, 0, 255).astype(np.uint8)
        sil = np.zeros_like(a, dtype=np.uint8)
        sil[ma & mb] = 255
        sil[ma & ~mb] = (255, 40, 40)
        sil[mb & ~ma] = (40, 220, 255)
        h, w = a.shape[:2]
        sheet = Image.new('RGB', (w * 4, h + 60), 'white')
        for i, im in enumerate([a.astype(np.uint8), b.astype(np.uint8), np.stack([heat] * 3, 2), sil]):
            sheet.paste(Image.fromarray(im), (w * i, 60))
        d = ImageDraw.Draw(sheet)
        r = rows[-1]
        d.text((10, 10), f'{name}   {la} | {lb} | |{la}-{lb}| x2 | silhouettes (red {la} only, cyan {lb} only)', fill='black')
        d.text((10, 32), f"IoU {r['iou']:.4f}   centroid shift {r['centroid_dx']:+.2f},{r['centroid_dy']:+.2f} px   "
                         f"PSNR {r['psnr']:.2f} dB   body MAE {r['body_mae']:.2f}", fill='black')
        small = sheet.resize((sheet.width // 4, sheet.height // 4))
        small.save(args.out / 'frames' / name)
        thumbs.append(small)

    with open(args.out / 'metrics.csv', 'w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)

    def stats(key):
        v = np.array([r[key] for r in rows], dtype=float)
        return {'min': float(v.min()), 'mean': float(v.mean()), 'max': float(v.max())}

    summary = {k: stats(k) for k in ('iou', 'centroid_dx', 'centroid_dy', 'mae', 'psnr', 'body_mae', 'only_a_px', 'only_b_px')}
    summary['frames'] = len(rows)
    summary['worst_iou_frame'] = min(rows, key=lambda r: r['iou'])['frame']
    summary['body_mean_a'] = np.mean([r['body_mean_a'] for r in rows], axis=0).round(1).tolist()
    summary['body_mean_b'] = np.mean([r['body_mean_b'] for r in rows], axis=0).round(1).tolist()
    (args.out / 'summary.json').write_text(json.dumps(summary, indent=2))

    # Every 10th frame in one picture.
    picks = thumbs[::10]
    tw, th = picks[0].size
    grid = Image.new('RGB', (tw * 2, th * math.ceil(len(picks) / 2)), 'white')
    for i, t in enumerate(picks):
        grid.paste(t, (tw * (i % 2), th * (i // 2)))
    grid.save(args.out / 'contact-sheet.png')
    print(json.dumps(summary, indent=2))


if __name__ == '__main__':
    main()
