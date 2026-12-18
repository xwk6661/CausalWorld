#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""修边：修补 UI 切图边缘的透明缺口（面板/条槽/按钮在合图里"角帽凸出顶边"造成的断口）

问题
----
AI 合图里，窗框/条槽的**斜切角帽会高出平直边线 4~6px**，那一带在纯黑底上被抠成透明。
等分切图后，这个透明带落在精灵的中段；9-slice 横向拉伸时它会变成一条贯穿整宽的透明缝，
叠在亮背景（天空/地面）上就表现为"边框断了一截 / 细节缺失"。

做法
----
只对**接近实心矩形**的精灵（不透明度 ≥ 0.7，即面板/条槽/按钮/卡片）做定向补边：
  * 上/下边带：逐行在"最左与最右不透明像素"之间补齐缺口，颜色取**该列下方/上方最近的
    不透明像素**（于是补出来的是边线本色，而不是凭空一块色）；
  * 左/右同理按列补。
不做全局矩形填充，因此**斜切角的透明外轮廓、中空框体的镂空区一律保留**。

用法：python Scripts/ui/fix_uikit_edges.py [--dry-run]
"""

import glob
import json
import os
import shutil

import numpy as np
from PIL import Image

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(os.path.dirname(SCRIPT_DIR))
ROOT = os.path.join(PROJECT, "ArtSource", "UI", "BlackRiver")
BACKUP = os.path.join(ROOT, "_before_fixedge")
FOLDERS = ("Chrome", "Controls", "HUD", "Composites")
MIN_FILL = 0.70        # 实心矩形判定阈值
BAND_RATIO = 0.14      # 边带厚度（相对短边）
MAX_GAP = 24           # 只补宽度不超过该值的透明缺口（保护中空与大镂空）


def _shallow(arr, y: int, x: int, depth: int, down: bool) -> bool:
    """缺口是否只是"浅口子"：在 depth 行内能碰到不透明像素。"""
    h = arr.shape[0]
    step = 1 if down else -1
    for i in range(1, depth + 1):
        yy = y + step * i
        if 0 <= yy < h and arr[yy, x, 3] > 8:
            return True
    return False


def _shallow_col(arr, y: int, x: int, depth: int, right: bool) -> bool:
    w = arr.shape[1]
    step = 1 if right else -1
    for i in range(1, depth + 1):
        xx = x + step * i
        if 0 <= xx < w and arr[y, xx, 3] > 8:
            return True
    return False


def fill_rows(arr, y0, y1, top: bool) -> int:
    """上/下边带：补齐同一行里"左右不透明像素之间、且是浅口子"的透明缺口。"""
    h, w = arr.shape[:2]
    fixed = 0
    for y in range(max(0, y0), min(h, y1)):
        row_a = arr[y, :, 3]
        idx = np.nonzero(row_a > 8)[0]
        if idx.size < 2:
            continue
        lo, hi = int(idx[0]), int(idx[-1])
        run_start = None
        for x in range(lo, hi + 2):
            is_gap = (x <= hi) and row_a[x] <= 8
            if is_gap and run_start is None:
                run_start = x
            elif not is_gap and run_start is not None:
                run_len = x - run_start
                mid = (run_start + x - 1) // 2
                # 短缺口一律补；长缺口仅在"浅口子"（12 行内能碰到不透明）时补，
                # 以保护中空框体的镂空区不被填死
                if run_len <= MAX_GAP or _shallow(arr, y, mid, 12, down=top):
                    for xx in range(run_start, x):
                        arr[y, xx, :3] = arr[y, max(0, run_start - 1), :3]
                        arr[y, xx, 3] = 255
                        fixed += 1
                run_start = None
    return fixed


def fill_cols(arr, x0, x1, left: bool) -> int:
    """左/右边带：补齐同一列里"上下不透明像素之间、且是浅口子"的透明缺口。"""
    h, w = arr.shape[:2]
    fixed = 0
    for x in range(max(0, x0), min(w, x1)):
        col_a = arr[:, x, 3]
        idx = np.nonzero(col_a > 8)[0]
        if idx.size < 2:
            continue
        lo, hi = int(idx[0]), int(idx[-1])
        run_start = None
        for y in range(lo, hi + 2):
            is_gap = (y <= hi) and col_a[y] <= 8
            if is_gap and run_start is None:
                run_start = y
            elif not is_gap and run_start is not None:
                run_len = y - run_start
                mid = (run_start + y - 1) // 2
                if run_len <= MAX_GAP or _shallow_col(arr, mid, x, 12, right=left):
                    for yy in range(run_start, y):
                        arr[yy, x, :3] = arr[max(0, run_start - 1), x, :3]
                        arr[yy, x, 3] = 255
                        fixed += 1
                run_start = None
    return fixed


def process(path, dry_run):
    img = Image.open(path).convert("RGBA")
    arr = np.array(img)
    h, w = arr.shape[:2]
    if min(h, w) < 16:
        return 0
    fill = (arr[:, :, 3] > 8).mean()
    if fill < MIN_FILL:
        return 0  # 图标/徽记类，透明是造型的一部分

    band = max(3, int(min(h, w) * BAND_RATIO))
    fixed = 0
    fixed += fill_rows(arr, 0, band, top=True)
    fixed += fill_rows(arr, h - band, h, top=False)
    fixed += fill_cols(arr, 0, band, left=True)
    fixed += fill_cols(arr, w - band, w, left=False)
    if fixed == 0 or dry_run:
        return fixed

    if not os.path.isdir(BACKUP):
        os.makedirs(BACKUP, exist_ok=True)
    rel = os.path.relpath(path, ROOT)
    dst = os.path.join(BACKUP, rel)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if not os.path.exists(dst):
        shutil.copy2(path, dst)

    Image.fromarray(arr, mode="RGBA").save(path)
    return fixed


def main():
    dry = "--dry-run" in os.sys.argv
    changed = []
    total = 0
    for folder in FOLDERS:
        for path in sorted(glob.glob(os.path.join(ROOT, folder, "*.png"))):
            n = process(path, dry)
            if n:
                changed.append((os.path.basename(path), n))
                total += n
    changed.sort(key=lambda x: -x[1])
    for name, n in changed:
        print("  %-34s 补 %d px" % (name, n))
    print("%s：%d 件，共补 %d px" % ("[dry-run]" if dry else "[已修边]", len(changed), total))

    if not dry:
        report = os.path.join(PROJECT, "Saved", "uikit_edge_fix_report.json")
        with open(report, "w", encoding="utf-8") as f:
            json.dump({"files": [{"name": n, "pixels": p} for n, p in changed]}, f, ensure_ascii=False, indent=2)
        print("报告：Saved/uikit_edge_fix_report.json")


if __name__ == "__main__":
    main()
