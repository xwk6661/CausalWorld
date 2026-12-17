import unreal, os

MAP_PATH = "/Game/World/Maps/L_BlackRiverTrade"
unreal.EditorLevelLibrary.load_level(MAP_PATH)
actors = list(unreal.EditorLevelLibrary.get_all_level_actors())

KEYS = ("Terrain", "Road", "Plaza", "Floor", "Deck", "Medallion", "Terrace",
        "Quay", "Bank", "Step", "Path", "Dock", "Apron", "Waystone")

def flat_surface(a):
    label = str(a.get_actor_label())
    if not any(k in label for k in KEYS):
        return False
    if not isinstance(a, unreal.StaticMeshActor):
        return False
    o, e = a.get_actor_bounds(False)
    return e.z <= 40.0

rows = []
for a in actors:
    if not flat_surface(a):
        continue
    o, e = a.get_actor_bounds(False)
    rows.append((str(a.get_actor_label()), o.x, o.y, o.z - e.z, o.z + e.z, e.x, e.y))

rows.sort(key=lambda r: (r[3], r[0]))
out = []
for label, x, y, bottom, top, ex, ey in rows:
    out.append("%-42s cx=%8.1f cy=%8.1f z=[%7.1f,%7.1f] ext=(%7.1f,%7.1f)" %
               (label, x, y, bottom, top, ex, ey))

# Report overlapping thin surfaces whose top faces are within 2 cm.
def overlap(a, b):
    ax0, ax1 = a[1] - a[5], a[1] + a[5]
    ay0, ay1 = a[2] - a[6], a[2] + a[6]
    bx0, bx1 = b[1] - b[5], b[1] + b[5]
    by0, by1 = b[2] - b[6], b[2] + b[6]
    ox = min(ax1, bx1) - max(ax0, bx0)
    oy = min(ay1, by1) - max(ay0, by0)
    return ox, oy

out.append("")
out.append("== near-coplanar overlaps (top delta <= 2cm) ==")
count = 0
for i, a in enumerate(rows):
    for b in rows[i + 1:]:
        ox, oy = overlap(a, b)
        if ox <= 10.0 or oy <= 10.0:
            continue
        if abs(a[4] - b[4]) <= 2.0:
            out.append("%s  <->  %s  overlap=(%.0f,%.0f) top=%.1f/%.1f" %
                       (a[0], b[0], ox, oy, a[4], b[4]))
            count += 1

out.append("coplanar_pairs=%d" % count)
path = os.path.join(unreal.Paths.project_saved_dir(), "blackriver_surface_report.txt")
open(path, "w", encoding="utf-8").write("\n".join(out))
print("written", path)
