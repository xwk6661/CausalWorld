#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""TheCovertWeb Content 目录规范门禁（静态、纯文件系统，可离线/CI 运行）。

顶层按「资产性质」统一分为 6 个目录（不再混用领域/类型，也禁止再建项目大外罩目录）：
  Gameplay/    运行期蓝图（BP_ / WBP_ 等，按 Core / Camera / Interaction / Inventory 分）
  Characters/  角色美术（模型 / 骨骼 / 动画 / 材质 / 贴图）
  Combat/      战斗美术（Animations / Meshes）
  World/       场景美术（Environments / Materials / Maps）
  UI/          界面（UIKit 贴图 Common/BlackRiver + Widgets）
  Data/        全部数据资产与非资产源（子目录见 ALLOWED_LAYOUT）

规则：
1. 顶层与二级目录必须在 ALLOWED_LAYOUT 白名单内；
2. 资产文件名必须带类别前缀（BP_ / WBP_ / DA_ / DT_ / MI_ / T_ / UI_ / AM_ / MM_ ...）；
3. 全库禁止同名资产；
4. Content 内只允许三类非 uasset 源数据：Data/ContentPacks/*.json、Data/SceneDefs/*.json、
   Data/Narrative/*.csv；
5. 禁止空目录；禁止未登记的第三方整包目录（_ThirdParty）；禁止导入临时文件残留；
   UE 启动时自动生成且不含资产的 Content/Collections、Content/Developers 不参与校验；
6. 按需导入：新增资产必须被配置/C++/数据表/其他资产实际引用，禁止一次性整包导入未用资源。
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CONTENT = ROOT / "Content"

ALLOWED_LAYOUT: dict[str, set[str]] = {
    "Gameplay": {"Core", "Camera", "Interaction", "Inventory"},
    "Characters": {"Mannequins"},
    "Combat": {"Animations", "Meshes"},
    "World": {"Environments", "Materials", "Maps"},
    "UI": {"BlackRiver", "Common", "Widgets"},
    "Data": {
        "AI",
        "Characters",
        "Combat",
        "Input",
        "Interaction",
        "Inventory",
        "Narrative",
        "ContentPacks",
        "SceneDefs",
        "UI",
    },
}

ASSET_PREFIXES = (
    "ABP_",
    "AM_",
    "BP_",
    "BS_",
    "CMP_",
    "CR_",
    "DA_",
    "Doc_",
    "DT_",
    "IA_",
    "IMC_",
    "Item_",
    "L_",
    "M_",
    "MF_",
    "MI_",
    "MM_",
    "PA_",
    "POI_",
    "Portrait_",
    "SK_",
    "SKM_",
    "SM_",
    "T_",
    "UI_",
    "WBP_",
)

NON_ASSET_ALLOWED = (
    re.compile(r"^Data/ContentPacks/[^/]+\.json$"),
    re.compile(r"^Data/SceneDefs/[^/]+\.json$"),
    re.compile(r"^Data/Narrative/[^/]+\.csv$"),
)

# 已登记的第三方整包来源（目录名 -> 允许用途）。当前项目不保留整包第三方内容。
THIRD_PARTY_ORIGINS: dict[str, str] = {}

# UE 编辑器/运行时启动时自动生成的空目录（个人收藏夹等），不属于项目资产布局。
IGNORED_ENGINE_DIRS = frozenset({"Collections", "Developers"})


def audit(content_dir: Path = CONTENT) -> list[str]:
    errors: list[str] = []
    if not content_dir.is_dir():
        return [f"Content directory missing: {content_dir}"]

    seen_names: dict[str, str] = {}
    for path in sorted(content_dir.rglob("*")):
        rel = path.relative_to(content_dir).as_posix()
        parts = rel.split("/")
        top = parts[0]
        if top in IGNORED_ENGINE_DIRS:
            continue
        if path.is_dir():
            if not any(path.iterdir()):
                errors.append(f"empty directory: Content/{rel}")
            if path.parent == content_dir and top.startswith("_") and top not in THIRD_PARTY_ORIGINS:
                errors.append(
                    f"unregistered third-party root: Content/{rel} "
                    "(第三方素材须按需导入业务域并在 THIRD_PARTY_ORIGINS 登记来源)"
                )
            if path.parent == content_dir and top not in ALLOWED_LAYOUT and not (
                top.startswith("_") and top in THIRD_PARTY_ORIGINS
            ):
                errors.append(f"disallowed top-level folder: Content/{rel}")
            continue

        if top not in ALLOWED_LAYOUT:
            errors.append(f"disallowed top-level folder: Content/{rel}")
            continue
        if len(parts) < 2 or parts[1] not in ALLOWED_LAYOUT[top]:
            allowed = ", ".join(sorted(ALLOWED_LAYOUT[top]))
            errors.append(f"asset outside allowed section (expected {top}/<{allowed}>): Content/{rel}")

        suffix = path.suffix.lower()
        if suffix in {".uasset", ".umap"}:
            stem = path.stem
            if not stem.startswith(ASSET_PREFIXES):
                errors.append(f"asset missing class prefix: Content/{rel}")
            if stem in seen_names:
                errors.append(f"duplicate asset name '{stem}': Content/{rel} vs Content/{seen_names[stem]}")
            else:
                seen_names[stem] = rel
        else:
            if not any(pattern.match(rel) for pattern in NON_ASSET_ALLOWED):
                errors.append(f"unexpected non-asset file in Content: Content/{rel}")
    return errors


def main() -> int:
    errors = audit()
    if errors:
        for line in errors:
            print(f"[content-policy] FAIL: {line}")
        print(f"[content-policy] {len(errors)} violation(s)")
        return 1
    print("[content-policy] ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
