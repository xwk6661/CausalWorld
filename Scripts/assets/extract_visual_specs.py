#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""extract_visual_specs.py —— 把白盒视觉装配代码里的硬编码数值抽取为结构化 JSON。

被抽取对象（改造前版本，可用 git show 定位历史提交）：
    Source/TheCovertWeb/Private/Interaction/CWInteractableVisualLibrary.cpp  (ApplyVisualStyling)
    Source/TheCovertWeb/Private/Inventory/CWItemActor.cpp                    (ApplyStyle)

产出：Scripts/data/visual_specs.json —— Phase 1 批次 B2 的 DataTable 真源。
抽取是**只读**的：不修改任何 C++ 文件。

用法：
    python Scripts/assets/extract_visual_specs.py                 # 从工作区当前文件抽取
    python Scripts/assets/extract_visual_specs.py --git <rev>     # 从历史提交抽取（等价性复核用）
"""
import argparse
import json
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "Scripts" / "data" / "visual_specs.json"

INTERACTABLE_FILE = "Source/TheCovertWeb/Private/Interaction/CWInteractableVisualLibrary.cpp"
ITEM_FILE = "Source/TheCovertWeb/Private/Inventory/CWItemActor.cpp"

MESH_KIND = {"CubeMesh": "Cube", "CylinderMesh": "Cylinder", "SphereMesh": "Sphere"}

INTERACTABLE_SLOTS = {
    "MeshComponent": "Body",
    "VisualLidOrRoofMesh": "LidOrRoof",
    "VisualLeftPostOrPillar": "LeftPost",
    "VisualRightPostOrPillar": "RightPost",
    "VisualTrimOrLock": "TrimOrLock",
    "VisualDetailPlacard": "DetailPlacard",
    "GateDoorMesh": "GateDoor",
}
ITEM_SLOTS = {
    "MeshComponent": "Body",
    "SubMeshComponent1": "Sub1",
    "SubMeshComponent2": "Sub2",
    "SubMeshComponent3": "Sub3",
}

NUM = r"[-+]?\d*\.?\d+f?"


def read_source(rel_path: str, rev: str) -> str:
    if rev:
        return subprocess.check_output(
            ["git", "show", "%s:%s" % (rev, rel_path)], cwd=str(ROOT)).decode("utf-8", "ignore")
    return (ROOT / rel_path).read_text(encoding="utf-8", errors="ignore")


def parse_floats(text: str):
    return [float(x.rstrip("f")) for x in re.findall(NUM, text)]


def default_part(slot: str, member: str):
    return {
        "slot": slot,
        "member": member,
        "shape": "",
        "visible": None,
        "loc": None,
        "rot": None,
        "scale": None,
        "color": None,
        "rough": 0.6,
        "metal": 0.0,
        "worldScale": False,
    }


def parse_blocks(text: str, block_header_re: str, member_map: dict, material_fn: str):
    """按块头切分，逐块收集 member → part 规格。"""
    matches = list(re.finditer(block_header_re, text))
    blocks = []
    for idx, m in enumerate(matches):
        end = matches[idx + 1].start() if idx + 1 < len(matches) else len(text)
        name = m.group(1)
        body = text[m.end():end]
        blocks.append((name, body))
    result = {}
    for name, body in blocks:
        parts = {}
        for line in body.splitlines():
            s = line.strip()
            if s.startswith("//"):
                continue

            m_member = re.search(r"(?:Target->|-\s*)?(" + "|".join(member_map) + r")(?:->|\.)", s)
            if not m_member:
                continue
            member = m_member.group(1)
            part = parts.setdefault(member, default_part(member_map[member], member))

            m_mesh = re.search(r"SetStaticMesh\((CubeMesh|CylinderMesh|SphereMesh)\)", s)
            if m_mesh:
                part["shape"] = MESH_KIND[m_mesh.group(1)]

            m_vis = re.search(r"SetVisibility\((true|false)\)", s)
            if m_vis:
                part["visible"] = (m_vis.group(1) == "true")

            m_loc = re.search(r"SetRelativeLocation\((FVector\(([^)]*)\))", s)
            if m_loc:
                part["loc"] = parse_floats(m_loc.group(2))

            m_rot = re.search(r"SetRelativeRotation\((FRotator\(([^)]*)\)|FRotator::ZeroRotator)", s)
            if m_rot:
                part["rot"] = parse_floats(m_rot.group(2)) if m_rot.group(2) else [0.0, 0.0, 0.0]

            m_wscale = re.search(r"SetWorldScale3D\((FVector\(([^)]*)\))", s)
            if m_wscale:
                part["scale"] = parse_floats(m_wscale.group(2))
                part["worldScale"] = True

            m_scale = re.search(r"SetRelativeScale3D\((FVector\(([^)]*)\))", s)
            if m_scale:
                part["scale"] = parse_floats(m_scale.group(2))

            m_mat = re.search(
                r"%s\(\s*(?:this|Target)\s*,\s*(?:FLinearColor\(([^)]*)\)|Color)\s*(?:,\s*(%s)\s*,\s*(%s))?\)"
                % (material_fn, NUM, NUM), s)
            if m_mat:
                rgba = parse_floats(m_mat.group(1))
                while len(rgba) < 4:
                    rgba.append(1.0)
                part["color"] = rgba
                if m_mat.group(2):
                    part["rough"] = float(m_mat.group(2).rstrip("f"))
                if m_mat.group(3):
                    part["metal"] = float(m_mat.group(3).rstrip("f"))

        ordered = [parts[m] for m in member_map if m in parts]
        result[name] = {"parts": ordered}
    return result


def parse_item_blocks(text: str):
    """道具分支：if/else if 链（单或双关键词）+ else 兜底。"""
    header_re = re.compile(r'(?:else\s+)?if\s*\(ItemIdStr\.Contains\(TEXT\("(\w+)"\)\)[^\n]*\)')
    else_re = re.compile(r'^\s*else\s*$', re.MULTILINE)
    headers = [(m.start(), m.end(), re.findall(r'Contains\(TEXT\("(\w+)"\)\)', m.group(0))) for m in header_re.finditer(text)]
    blocks = []
    for idx, (start, end, keys) in enumerate(headers):
        stop = headers[idx + 1][0] if idx + 1 < len(headers) else len(text)
        blocks.append((keys[0], keys, text[end:stop]))
    # else 兜底：以最后一个 header 之后的 else 块为准
    m_else = None
    for m in else_re.finditer(text):
        if headers and m.start() > headers[-1][1]:
            m_else = m
            break
    if m_else is not None:
        tail = text[m_else.end():]
        blocks.append(("Default", [], tail))

    result = {}
    for name, keys, body in blocks:
        parts = {}
        for line in body.splitlines():
            s = line.strip()
            if s.startswith("//"):
                continue

            m_member = re.search(r"(" + "|".join(ITEM_SLOTS) + r")(?:->|\.)", s)
            if not m_member:
                continue
            member = m_member.group(1)
            part = parts.setdefault(member, default_part(ITEM_SLOTS[member], member))

            m_mesh = re.search(r"SetStaticMesh\((CubeMesh|CylinderMesh|SphereMesh)\)", s)
            if m_mesh:
                part["shape"] = MESH_KIND[m_mesh.group(1)]
            m_vis = re.search(r"SetVisibility\((true|false)\)", s)
            if m_vis:
                part["visible"] = (m_vis.group(1) == "true")
            m_loc = re.search(r"SetRelativeLocation\((FVector\(([^)]*)\)|FVector::ZeroVector)", s)
            if m_loc:
                part["loc"] = parse_floats(m_loc.group(2)) if m_loc.group(2) else [0.0, 0.0, 0.0]
            m_rot = re.search(r"SetRelativeRotation\((FRotator\(([^)]*)\)|FRotator::ZeroRotator)", s)
            if m_rot:
                part["rot"] = parse_floats(m_rot.group(2)) if m_rot.group(2) else [0.0, 0.0, 0.0]
            m_wscale = re.search(r"SetWorldScale3D\((FVector\(([^)]*)\))\)", s)
            if m_wscale:
                part["scale"] = parse_floats(m_wscale.group(2))
                part["worldScale"] = True
            m_scale = re.search(r"SetRelativeScale3D\((FVector\(([^)]*)\))\)", s)
            if m_scale:
                part["scale"] = parse_floats(m_scale.group(2))
            m_mat = re.search(r"CreateItemMaterial\(\s*(?:this|Target)\s*,\s*(?:FLinearColor\(([^)]*)\)|Color)\s*(?:,\s*(%s)\s*,\s*(%s))?\)" % (NUM, NUM), s)
            if m_mat:
                if m_mat.group(1):
                    rgba = parse_floats(m_mat.group(1))
                    while len(rgba) < 4:
                        rgba.append(1.0)
                    part["color"] = rgba
                    if m_mat.group(2):
                        part["rough"] = float(m_mat.group(2).rstrip("f"))
                    if m_mat.group(3):
                        part["metal"] = float(m_mat.group(3).rstrip("f"))
                else:
                    # 兜底分支用 bIsStolen 三元色：主色写 color，赃物色写 colorStolen
                    part["color"] = [0.2, 0.75, 1.0, 1.0]
                    part["colorStolen"] = [0.95, 0.15, 0.15, 1.0]
                    part["rough"] = 0.5
                    part["metal"] = 0.1

        ordered = [parts[m] for m in ITEM_SLOTS if m in parts]
        result[name] = {"keywords": keys or ["Default"], "parts": ordered}
    return result


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--git", default="", help="从指定提交抽取（例如 7d80201）")
    ap.add_argument("--out", default=str(OUT))
    args = ap.parse_args()

    inter_src = read_source(INTERACTABLE_FILE, args.git)
    item_src = read_source(ITEM_FILE, args.git)

    interactables = parse_blocks(
        inter_src,
        r"case ECWInteractableType::(\w+):",
        INTERACTABLE_SLOTS,
        "CreateInteractableMaterial",
    )
    items = parse_item_blocks(item_src)

    payload = {
        "note": "由 Scripts/assets/extract_visual_specs.py 从改造前 C++ 抽取；Phase 1 批次 B2 的 DataTable 真源。",
        "source_rev": args.git or "working-tree",
        "interactables": interactables,
        "items": items,
    }

    out_path = pathlib.Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    print("interactables: %d 类 / %d 部件" % (
        len(interactables), sum(len(v["parts"]) for v in interactables.values())))
    print("items:         %d 型 / %d 部件" % (
        len(items), sum(len(v["parts"]) for v in items.values())))
    print("written:", out_path)
    return 0


if __name__ == "__main__":
    sys.exit(main())
