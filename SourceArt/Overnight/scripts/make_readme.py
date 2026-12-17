"""Writes SourceArt/Overnight/Props/README.md from stats.json + the notes below. Run: blender -b --python make_readme.py"""
import json, os

ROOT = r"Z:\PM Journey\Game\MemoryRoom\SourceArt\Overnight"
stats = json.load(open(os.path.join(ROOT, "scripts", "stats.json")))

NOTES = {
    "album": {
        "title": "Photo album (closed + open set + turning page)",
        "pivot": "Closed: hinge line at the spine, mid-thickness (book spans x 0 to +33.4 cm, spine bulges to -0.9 cm; head of the book is +Y, front cover +Z). "
                 "Open set (Left, Right, Page): shared origin on the hinge line at the bottom of the gutter; page surfaces rise to z = +0.8 cm away from the gutter. "
                 "The turning page rests on the right block; rotate it about local Y by 0 to -180 deg to turn it onto the left block.",
        "weak": "No deboss geometry for the title (the leather label on the front cover is where the gold-foiled folder name goes, as a decal or material). "
                "Page block is one solid; leaf lines on the edges should come from the material. The turning page rest pose follows the gutter curve; "
                "bending it while it turns is left to a vertex shader or morph (8 width segments, dense near the spine).",
    },
    "stand": {"title": "Album stand / lectern", "pivot": "Floor, centre of the column. The top tilts 20 deg down toward -Y (the reader sits at -Y); top surface centre at (0, 0, 85 cm); the book ledge runs along the low edge.", "weak": ""},
    "armchair": {"title": "Armchair", "pivot": "Floor, centre of the seat footprint, front of the chair faces -Y.", "weak": ""},
    "fireplace": {"title": "Stone fireplace + logs + flame cards", "pivot": "All six meshes share one origin: floor level, centred on the opening, on the wall plane (back face of the surround, y = 0); the fire faces -Y. "
                      "Surround 180 x 45 x 150 cm plus a 196 cm oak mantel on top; opening 90 x 70 cm with the firebox floor at 10 cm; hearth flags 200 x 46 cm in front. "
                      "Log stack sits to the right of the surround (x = +99 to +150 cm).", "weak": ""},
    "sidetable": {"title": "Side table", "pivot": "Floor, centre of the table.", "weak": ""},
    "glasses": {"title": "Whiskey tumbler + milk glass (kid mode)", "pivot": "Each glass and its liquid share one origin: centre of the glass base (put it on the table top at z = 55 cm).", "weak": ""},
    "clothesline": {"title": "Clothes peg + clothesline post", "pivot": "Peg: modelled in use (tail up, jaw down, the two halves at -Y and +Y so it straddles a print facing -Y); origin at the rope notch in the jaw, 1.5 cm above the jaw tip, so place it on the rope point. "
                        "Post: ground centre; crossbar 62 cm along X at 193 cm, eye hooks under its ends at 188 cm.", "weak": ""},
    "rug": {"title": "Oval woven rug", "pivot": "Floor, rug centre.", "weak": ""},
    "extras": {"title": "Radio, firefly jar, wooden crate (optional extras)", "pivot": "Each: centre of its base, at the contact surface. Radio front (grille, dial, knob) faces -Y.", "weak": ""},
}

ORDER = ["album", "stand", "armchair", "fireplace", "sidetable", "glasses", "clothesline", "rug", "extras"]
L = ["# MemoryRoom overnight props", "",
     "Made in Blender 5.3 (scripts in `../scripts/`, working file `../MemoryRoom_Props.blend`, scene `MemoryRoom_Overnight`).",
     "Every FBX: metres in Blender exported with FBX_SCALE_ALL (1 m = 100 Unreal cm), forward -Y, up Z, smoothing Face, mesh only, transforms applied, smart-project UVs in channel 0.",
     "Materials are plain Principled BSDF colours; rebuild them in Unreal by slot name (colours below are sRGB hex).",
     "Check renders: `docs/design/overnight/renders/props/<prop>_<view>.png` (three-quarter with a 170 cm grey-blue reference box, side and top orthographic, plus a detail view for small props).",
     "",
     "**Not verified:** none of these has been imported into Unreal or seen in the headset. The FBX files were re-imported into an empty Blender scene (`scripts/verify_fbx.py`): sizes, triangle counts, slots and identity transforms match the table. "
     "EEVEE preview renders read lighter than the hex colours, and the liquids are hidden by the refracting glass in the glasses/jar renders (their fit inside the glass was checked by numbers only). "
     "Lightmap UVs are not authored (let Unreal generate channel 1).",
     ""]
for key in ORDER:
    if key not in stats:
        continue
    s = stats[key]
    n = NOTES[key]
    L += [f"## {n['title']}", ""]
    L += ["| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |", "|---|---|---|---|---|"]
    for o in s["objects"]:
        f = next((os.path.basename(p) for p in s["files"] if os.path.basename(p)[:-4] == o["name"]), "-")
        sz = " x ".join(f"{v:g}" for v in o["size_cm"])
        L.append(f"| {o['name']} | {f} | {sz} | {o['tris']} | {', '.join(o['mats'])} |")
    L += ["", "| Material | Colour | Roughness | Metallic |", "|---|---|---|---|"]
    for m, v in s["mats"].items():
        L.append(f"| {m} | `{v['hex']}` | {v['rough']} | {v['metal']} |")
    L += ["", f"**Pivot:** {n['pivot']}", ""]
    weak = s.get("weak") or n["weak"]
    if weak:
        L += [f"**Known weaknesses:** {weak}", ""]
open(os.path.join(ROOT, "Props", "README.md"), "w", encoding="utf-8").write("\n".join(L) + "\n")
print("README INFO written")
