#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""TheCovertWeb · 2D UI 结构件对称重构、条槽镂空与自动质检脚本

解决四类素材层根因：
  1. AI 合图格内偏移导致 UI_Panel_ModalGold / ModalBlue / Card 右侧金边被裁切缺失
     → 以完好一侧做水平/四象限对称重建，恢复四边完整金框；
  2. UI_Panel_HeaderBanner 左侧孤立凸出尖刺导致左上角突兀错位
     → 裁去左端孤立尖刺并左右对称化；
  3. UI_Card_DialogueNormal/Hover 左侧画死凹槽，迫使 9-slice 左边距拉到 96px 产生畸变
     → 抹平内腔凹槽并左右对称化（Hover 态保留左侧亮金强调竖条）；
  4. UI_Bar_TrackFrame 实心内腔导致满血/满耐力时 FillSegment 盖死金边
     → 镂空内腔像素（Alpha=0），配合 CWHUD::DrawUIKitBar 顶层叠框实现永不吞边。

用法：
  python Scripts/ui/rebuild_uikit_chrome.py [--dry-run] [--restore]
"""

import argparse
import os
import shutil
from typing import Dict, List, Tuple

import numpy as np
from PIL import Image, ImageDraw

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.dirname(os.path.dirname(SCRIPT_DIR))
UI_ROOT = os.path.join(PROJECT_DIR, "ArtSource", "UI", "BlackRiver")
BACKUP_DIR = os.path.join(UI_ROOT, "_before_symfix")
PREVIEW_OUT = os.path.join(UI_ROOT, "_Preview", "SymFix_BeforeAfter.png")


def _ensure_backup(rel_path: str) -> str:
    """首次运行把原图备份到 _before_symfix，后续重跑始终以备份为源（幂等）。"""
    src = os.path.join(UI_ROOT, rel_path)
    bak = os.path.join(BACKUP_DIR, rel_path)
    if not os.path.exists(bak):
        os.makedirs(os.path.dirname(bak), exist_ok=True)
        shutil.copy2(src, bak)
    return bak


def _mirror_lr_from_left(arr: np.ndarray) -> np.ndarray:
    """以完好的左半边镜像重建右半边。"""
    out = arr.copy()
    h, w, _ = out.shape
    half = w // 2
    out[:, w - half :] = out[:, :half][:, ::-1]
    return out


def _mirror_quadrant_tl(arr: np.ndarray) -> np.ndarray:
    """以左上象限做四象限对称（适用于四角完全对称的框体）。"""
    out = arr.copy()
    h, w, _ = out.shape
    hh, hw = h // 2, w // 2
    out[:, w - hw :] = out[:, :hw][:, ::-1]
    out[h - hh :, :] = out[:hh, :][::-1, :]
    return out


def _mirror_quadrant_bl(arr: np.ndarray) -> np.ndarray:
    """以左下象限做四象限对称（当底边比顶边更完整时使用）。"""
    out = arr.copy()
    h, w, _ = out.shape
    hh, hw = h // 2, w // 2
    out[:, w - hw :] = out[:, :hw][:, ::-1]
    out[:hh, :] = out[h - hh :, :][::-1, :]
    return out


def _boost_gold_rim(arr: np.ndarray, factor: float = 1.18) -> np.ndarray:
    """适度提亮哑金/暖色边框像素（不动深色黑曜石内腔），提升暗底可读性。"""
    out = arr.astype(np.float32)
    r, g, b, a = out[:, :, 0], out[:, :, 1], out[:, :, 2], out[:, :, 3]
    luma = 0.299 * r + 0.587 * g + 0.114 * b
    # 选中可见且偏亮/暖色的边框像素（避开深蓝黑内腔 luma < 45）
    mask = (a > 60) & (luma >= 45) & ((r - b > 12) | (luma >= 75))
    for ch in range(3):
        out[:, :, ch] = np.where(mask, np.clip(out[:, :, ch] * factor, 0, 255), out[:, :, ch])
    return out.astype(np.uint8)


def _fix_modal_panel(arr: np.ndarray) -> np.ndarray:
    """主模态金框/蓝框：左半边与底边完整，右半边被裁切 → 先左右镜像，再修齐顶边。"""
    # 先取左半边镜像补齐右边框
    sym = _mirror_lr_from_left(arr)
    # 若底边比顶边更厚更完整，用底半边镜像到顶半边保证上下对称
    h = sym.shape[0]
    top_gold = np.mean(sym[:12, :, 0].astype(np.float32) - sym[:12, :, 2].astype(np.float32))
    bot_gold = np.mean(sym[h - 12 :, :, 0].astype(np.float32) - sym[h - 12 :, :, 2].astype(np.float32))
    if bot_gold > top_gold + 3.0:
        sym = _mirror_quadrant_bl(arr)
    return _boost_gold_rim(sym, 1.10)


def _fix_header_banner(arr: np.ndarray) -> np.ndarray:
    """标题横幅：裁掉左端孤立透明/尖刺区，再用右半边对称重建。"""
    h, w, _ = arr.shape
    alpha = arr[:, :, 3]
    # 找到主矩形左起点（该列超过 70% 行不透明）
    col_cov = (alpha > 40).mean(axis=0)
    solid_cols = np.where(col_cov > 0.70)[0]
    if len(solid_cols) > 20:
        x0 = int(solid_cols[0])
        cropped = arr[:, x0:]
        # 缩放回原始宽度并从右半边镜像保证两端一致
        pil_crop = Image.fromarray(cropped, "RGBA").resize((w, h), Image.Resampling.LANCZOS)
        sym = np.array(pil_crop)
        half = w // 2
        sym[:, :half] = sym[:, w - half :][:, ::-1]
        return _boost_gold_rim(sym, 1.10)
    return _mirror_lr_from_left(arr)


def _fix_dialogue_card(arr: np.ndarray, is_hover: bool) -> np.ndarray:
    """对话选项卡片：抹平左侧画死凹槽，镜像修复右边框，Hover 态叠加清晰左金竖条。"""
    h, w, _ = arr.shape
    # 先用中段干净内腔颜色（x=45%~55%, y=35%~65%）填充内部凹槽区域
    cx0, cx1 = int(w * 0.45), int(w * 0.55)
    cy0, cy1 = int(h * 0.35), int(h * 0.65)
    cavity_col = np.median(arr[cy0:cy1, cx0:cx1].reshape(-1, 4), axis=0).astype(np.uint8)
    cavity_col[3] = 255

    # Hover 态源图左侧自带粗金竖条，若从左镜像会变成双侧粗条 → 改用干净的右半边镜像到左侧
    if is_hover:
        sym = arr.copy()
        half = w // 2
        sym[:, :half] = sym[:, w - half :][:, ::-1]
    else:
        sym = _mirror_lr_from_left(arr)

    # 把内腔（避开四边 16px 边框）平滑填充，去除左侧画死凹槽的杂色
    pad_x, pad_y = 18, 14
    if h > pad_y * 2 + 4 and w > pad_x * 2 + 4:
        sym[pad_y : h - pad_y, pad_x : w - pad_x] = cavity_col

    sym = _boost_gold_rim(sym, 1.22 if is_hover else 1.18)

    if is_hover:
        # 仅左侧内嵌 5px 哑金亮条（悬停视觉焦点清晰，右侧保持对称细金边）
        bar_x0, bar_x1 = 6, 11
        bar_y0, bar_y1 = 12, h - 12
        sym[bar_y0:bar_y1, bar_x0:bar_x1] = np.array([240, 198, 86, 255], dtype=np.uint8)
    return sym


def _fix_bar_track_hollow(arr: np.ndarray) -> np.ndarray:
    """条槽：先四象限对称，再把内腔深色区域镂空（Alpha=0）以便顶层叠框永不吞边。"""
    sym = _mirror_quadrant_tl(arr)
    sym = _boost_gold_rim(sym, 1.18)
    h, w, _ = sym.shape
    r, g, b, a = sym[:, :, 0].astype(np.float32), sym[:, :, 1].astype(np.float32), sym[:, :, 2].astype(np.float32), sym[:, :, 3]
    luma = 0.299 * r + 0.587 * g + 0.114 * b
    # 仅在内腔盒内镂空暗像素（保留四周至少 12% 高度与 24px 端帽边框）
    iy0, iy1 = max(6, int(h * 0.24)), min(h - 6, int(h * 0.76))
    ix0, ix1 = max(14, int(w * 0.08)), min(w - 14, int(w * 0.92))
    cavity = np.zeros((h, w), dtype=bool)
    cavity[iy0:iy1, ix0:ix1] = True
    # 暗像素（非金色边框）设为透明
    dark_inside = cavity & (luma < 68) & ((r - b) < 22)
    sym[dark_inside, 3] = 0
    return sym


def _fix_generic_sym(arr: np.ndarray, boost: float = 1.18) -> np.ndarray:
    """通用按钮/列表行/标签：左右镜像对称 + 边框提亮。"""
    sym = _mirror_lr_from_left(arr)
    return _boost_gold_rim(sym, boost)


def _audit_symmetry(arr: np.ndarray) -> Tuple[float, float, bool]:
    """检测左右边缘与上下边缘不透明覆盖率对称度。"""
    h, w, _ = arr.shape
    a = arr[:, :, 3] > 20
    left_cov = a[:, :3].any(axis=1).mean()
    right_cov = a[:, w - 3 :].any(axis=1).mean()
    top_cov = a[:3, :].any(axis=0).mean()
    bot_cov = a[h - 3 :, :].any(axis=0).mean()
    lr_diff = abs(left_cov - right_cov)
    tb_diff = abs(top_cov - bot_cov)
    ok = (lr_diff <= 0.12) and (tb_diff <= 0.15)
    return lr_diff, tb_diff, ok


TASKS: List[Tuple[str, str]] = [
    ("Chrome/UI_Panel_ModalGold.png", "modal"),
    ("Chrome/UI_Panel_ModalBlue.png", "modal"),
    ("Chrome/UI_Panel_HeaderBanner.png", "header"),
    ("Chrome/UI_Panel_SubContainer.png", "quad"),
    ("Chrome/UI_Panel_SideCard.png", "quad"),
    ("Chrome/UI_Card_DialogueNormal.png", "card_normal"),
    ("Chrome/UI_Card_DialogueHover.png", "card_hover"),
    ("Chrome/UI_Row_ListCard.png", "sym_hi"),
    ("Chrome/UI_Box_InfoCyan.png", "sym_hi"),
    ("Chrome/UI_Box_AlertRed.png", "sym_hi"),
    ("Controls/UI_Btn_PrimaryNormal.png", "sym_hi"),
    ("Controls/UI_Btn_PrimaryHover.png", "sym_hi"),
    ("Controls/UI_Btn_ActionPositive.png", "sym_hi"),
    ("Controls/UI_Btn_DangerNormal.png", "sym_hi"),
    ("Controls/UI_Btn_DangerHover.png", "sym_hi"),
    ("Controls/UI_Tab_NavActive.png", "sym"),
    ("Controls/UI_Tab_NavInactive.png", "sym"),
    ("Controls/UI_Tab_FilterSelected.png", "sym"),
    ("Controls/UI_Pill_Tag.png", "sym_hi"),
    ("Controls/UI_Badge_HotkeySquare.png", "quad"),
    ("HUD/UI_Bar_TrackFrame.png", "bar_hollow"),
    ("HUD/UI_Compass_Track.png", "sym"),
    ("HUD/UI_Prompt_FloatingBar.png", "sym_hi"),
    ("HUD/UI_Toast_Notification.png", "sym_hi"),
]


def _render_preview(pairs: List[Tuple[str, Image.Image, Image.Image]]) -> None:
    """输出修复前后对比图，便于人眼核验。"""
    if not pairs:
        return
    col_w = 340
    row_h = 120
    pad = 16
    w = pad * 3 + col_w * 2
    h = pad + len(pairs) * (row_h + pad) + 32
    canvas = Image.new("RGBA", (w, h), (22, 26, 34, 255))
    draw = ImageDraw.Draw(canvas)
    draw.text((pad, 8), "BEFORE (Original)", fill=(255, 160, 140, 255))
    draw.text((pad * 2 + col_w, 8), "AFTER (Symmetry + Rim Boost / Hollow Track)", fill=(140, 255, 180, 255))

    y = 32
    for label, im_before, im_after in pairs:
        for idx, im in enumerate((im_before, im_after)):
            x = pad + idx * (col_w + pad)
            # 浅灰棋盘背景方便看清透明与残缺边缘
            draw.rectangle([x, y, x + col_w, y + row_h - 18], fill=(48, 52, 62, 255))
            fit = im.copy()
            fit.thumbnail((col_w - 12, row_h - 26), Image.Resampling.LANCZOS)
            ox = x + (col_w - fit.width) // 2
            oy = y + (row_h - 18 - fit.height) // 2
            canvas.alpha_composite(fit, (ox, oy))
        draw.text((pad, y + row_h - 16), label, fill=(210, 220, 235, 255))
        y += row_h + pad

    os.makedirs(os.path.dirname(PREVIEW_OUT), exist_ok=True)
    canvas.save(PREVIEW_OUT)


def main() -> int:
    parser = argparse.ArgumentParser(description="TheCovertWeb UI Chrome 对称重构与质检")
    parser.add_argument("--dry-run", action="store_true", help="仅统计与质检，不写回 PNG")
    parser.add_argument("--restore", action="store_true", help="从 _before_symfix 恢复原图")
    args = parser.parse_args()

    if args.restore:
        if not os.path.exists(BACKUP_DIR):
            print("[SymFix] 未找到备份目录:", BACKUP_DIR)
            return 1
        restored = 0
        for rel_path, _ in TASKS:
            bak = os.path.join(BACKUP_DIR, rel_path)
            dst = os.path.join(UI_ROOT, rel_path)
            if os.path.exists(bak):
                shutil.copy2(bak, dst)
                restored += 1
        print(f"[SymFix] 已恢复 {restored} 件原图")
        return 0

    preview_keys = {
        "Chrome/UI_Panel_ModalGold.png",
        "Chrome/UI_Panel_HeaderBanner.png",
        "Chrome/UI_Card_DialogueNormal.png",
        "Chrome/UI_Card_DialogueHover.png",
        "Controls/UI_Btn_PrimaryNormal.png",
        "HUD/UI_Bar_TrackFrame.png",
    }
    preview_pairs: List[Tuple[str, Image.Image, Image.Image]] = []

    passed = 0
    failed = 0
    for rel_path, mode in TASKS:
        dst = os.path.join(UI_ROOT, rel_path)
        if not os.path.exists(dst):
            print(f"[SymFix] 跳过缺失文件: {rel_path}")
            continue
        src = _ensure_backup(rel_path) if not args.dry_run else (
            os.path.join(BACKUP_DIR, rel_path) if os.path.exists(os.path.join(BACKUP_DIR, rel_path)) else dst
        )
        im_orig = Image.open(src).convert("RGBA")
        arr = np.array(im_orig)

        if mode == "modal":
            repaired = _fix_modal_panel(arr)
        elif mode == "header":
            repaired = _fix_header_banner(arr)
        elif mode == "quad":
            repaired = _boost_gold_rim(_mirror_quadrant_tl(arr), 1.15)
        elif mode == "card_normal":
            repaired = _fix_dialogue_card(arr, is_hover=False)
        elif mode == "card_hover":
            repaired = _fix_dialogue_card(arr, is_hover=True)
        elif mode == "bar_hollow":
            repaired = _fix_bar_track_hollow(arr)
        elif mode == "sym_hi":
            repaired = _fix_generic_sym(arr, boost=1.22)
        else:
            repaired = _fix_generic_sym(arr, boost=1.12)

        lr_diff, tb_diff, ok = _audit_symmetry(repaired)
        status = "PASS" if ok else "WARN"
        if ok:
            passed += 1
        else:
            failed += 1
        print(f"[{status}] {rel_path:38s} mode={mode:11s} lr_diff={lr_diff:.3f} tb_diff={tb_diff:.3f}")

        im_new = Image.fromarray(repaired, "RGBA")
        if not args.dry_run:
            im_new.save(dst)
        if rel_path in preview_keys:
            preview_pairs.append((rel_path, im_orig, im_new))

    if not args.dry_run:
        _render_preview(preview_pairs)
        print(f"[SymFix] 对比预览已生成: {PREVIEW_OUT}")

    print(f"[SymFix] 完成: PASS={passed}, WARN={failed}, Total={passed + failed}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
