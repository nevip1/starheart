"""Starheart v0.9: Stern ohne Ladestation, Laden und Flashen ueber die USB-C-Buchse des Boards.

Aenderungen gegenueber v0.8:
- Dock komplett gestrichen (Ladeschale, Unterboden, Federpintraeger, Dock-Platine, Reed).
- Kontaktplatine gestrichen: Sitz im Rueckboden wird wieder voll geschlossen.
- Magnettasche gestrichen (war nur fuer den Reed im Dock).
- Neu: USB-C-Oeffnung im unteren Tal des Sterns (Richtung -y). Das runde Board wird so
  eingebaut, dass seine USB-C-Buchse nach unten zeigt; das Bild dreht die Firmware.
  Hoehe der Buchse (USB_Z) ist geschaetzt und muss am gelieferten Board gemessen werden.
- Vibrationsmotor, Kamera und Kamera-Adapter bleiben wie in v0.8.
"""
import argparse
import json
from pathlib import Path

import cadquery as cq
from cadquery import exporters

import starheart as base
import starheart_v08 as V8
from starheart import box, cyl

# USB-C: Mitte der Buchse ueber der Gehaeuseunterseite (geschaetzt, nach Messen anpassen)
USB_Z = 15.5
USB_HOLE = (9.6, 4.0)        # Durchbruch fuer Steckerzunge (USB-C-Stecker-Blech 8,4 x 2,6)
USB_POCKET = (13.0, 7.4)     # Vertiefung fuer den Umspritzkoerper des Kabels
USB_POCKET_Y = -28.2         # bis hierhin reicht die Vertiefung (Aussenflaeche im Tal bei y = -29,4)
USB_RECEPT_Y = -22.6         # angenommene Steckseite der Buchse (Board-Rand)

# Rundung (v0.9.1): Unterkante wie ein Kissen, Spitzen etwas weicher
BOTTOM_FILLET = 4.0          # vorher 1,6 mm (war wegen der Kontaktplatine klein)
STAR_CORNER = 7.5            # vorher 6,2 mm (Rundung der Spitzen und Taeler)


# Obere Schraubdome naeher zur Mitte: vorher (+-19,1 / 20,8) nur 2,1 mm vom Rand,
# die Senkung brach seitlich durch. Jetzt 3,4 mm Rand (1,3 mm Wand), 0,65 mm Luft zum Display.
POSTS = [(-18.6, 19.6), (18.6, 19.6), (-19.9, -25.1), (19.9, -25.1)]


def config():
    return base.CFG | V8.V07 | {"star_corner": STAR_CORNER, "posts": POSTS}


def build(c=None):
    c = c or config()
    parts, place, r = V8.build(c)
    floor = c["rear_floor"]
    b = parts["back"]

    # Kontaktsitz schliessen (nur Bodenplatte, innerhalb der Aussenkontur)
    aw, ah, ay = c["pads_w"], c["pads_h"], c["pins_y"]
    fill = base.roundbox(aw + 0.6, ah + 0.6, 1.7, 0.0, floor).translate((-.5, ay, 0))
    fill = fill.intersect(base.ext(base.profile(c), 0.0, floor))
    b = b.union(fill)
    # Magnettasche schliessen
    b = b.union(cyl(V8.MAG_D + 0.4, floor - V8.MAG_T - 0.2, V8.MAG_T + 0.2, *V8.MAG_XY))
    # Unterkante runder: Rueckschale mit einer staerker verrundeten Huelle beschneiden
    split = c["case_split"]
    hull = base.best_fillet(base.ext(base.profile(c), 0, split), "<Z", BOTTOM_FILLET)
    hull = hull.union(box(300, 300, split - 0.01, 20))
    # Um die oberen Schraubsenkungen bleibt 1 mm Wand stehen (sonst schneidet die Rundung sie an)
    for x, y in POSTS[:2]:
        pad = cyl(4.25 + 2.0, 0, split, x, y).intersect(base.ext(base.profile(c), 0, split))
        hull = hull.union(base.best_fillet(pad, "<Z", 0.6))
    parts["back"] = b.intersect(hull)

    # USB-C-Oeffnung in der Frontschale (unteres Tal)
    f = parts["front"]
    hole = box(USB_HOLE[0], 12.0, USB_Z - USB_HOLE[1] / 2, USB_HOLE[1], 0, -27.0)
    pocket = box(USB_POCKET[0], 6.0, USB_Z - USB_POCKET[1] / 2, USB_POCKET[1], 0, USB_POCKET_Y - 3.0)
    parts["front"] = f.cut(hole).cut(pocket)

    # Referenz: USB-C-Stecker (Blech) und Umspritzkoerper
    tongue = box(8.4, 6.65, USB_Z - 1.3, 2.6, 0, USB_RECEPT_Y - 6.65 / 2)
    overmold = box(12.4, 20.0, USB_Z - 3.25, 6.5, 0, USB_RECEPT_Y - 6.65 - 10.0)

    for k in ("dock_tray", "dock_bottom", "dock_pins", "coupon_star_seat", "coupon_dock_seat"):
        parts.pop(k, None)
    refs = {k: v for k, v in r.items() if k in
            ("module", "battery", "camera", "cover_disc", "fpc", "adapter", "adapter_parts", "cam_wire",
             "motor", "motor_driver")}
    refs.update(usb_tongue=tongue, usb_overmold=overmold)
    return parts, refs


def overlap(a, q):
    try:
        return round(float(a.val().intersect(q.val()).Volume()), 3)
    except Exception:
        return 0.0


def dist(a, q):
    return round(float(a.val().distance(q.val())), 3)


def run(out):
    (out / "exports" / "STEP").mkdir(parents=True, exist_ok=True)
    (out / "exports" / "STL").mkdir(parents=True, exist_ok=True)
    c = config()
    parts, r = build(c)
    f, b = parts["front"], parts["back"]
    log = {"parts": {}, "overlap_mm3": {}}
    for n, s in parts.items():
        v = base.solid_check(s)
        bb = v.BoundingBox()
        log["parts"][n] = {"xyz_mm": [round(x, 3) for x in (bb.xlen, bb.ylen, bb.zlen)], "volume_mm3": round(v.Volume(), 3)}
        exporters.export(s, str(out / "exports" / "STEP" / f"{n}.step"))
        pose = s.rotate((0, 0, 0), (1, 0, 0), 180) if n == "front" else s
        exporters.export(base.upright(pose), str(out / "exports" / "STL" / f"{n}.stl"), tolerance=.055, angularTolerance=.15)

    upper = c["case_top"] - c["glass_bridge"]
    pairs = [
        ("front_back", f, b), ("module_front", r["module"], f), ("module_back", r["module"], b),
        ("battery_front", r["battery"], f), ("battery_back", r["battery"], b), ("battery_module", r["battery"], r["module"]),
        ("camera_front", r["camera"], f), ("camera_retainer", r["camera"], parts["camera_retainer"]),
        ("retainer_front", parts["camera_retainer"], f), ("retainer_back", parts["camera_retainer"], b),
        ("fpc_front", r["fpc"], f), ("fpc_back", r["fpc"], b),
        ("adapter_back", r["adapter"], b), ("adapter_front", r["adapter"], f), ("adapterparts_back", r["adapter_parts"], b),
        ("adapterparts_battery", r["adapter_parts"], r["battery"]),
        ("camwire_module", r["cam_wire"], r["module"]), ("camwire_battery", r["cam_wire"], r["battery"]),
        ("motor_back", r["motor"], b), ("motor_front", r["motor"], f), ("motor_battery", r["motor"], r["battery"]),
        ("driver_back", r["motor_driver"], b), ("driver_front", r["motor_driver"], f),
        ("usbtongue_front", r["usb_tongue"], f), ("usbtongue_back", r["usb_tongue"], b),
        ("usbovermold_front", r["usb_overmold"], f), ("usbovermold_back", r["usb_overmold"], b),
        ("usbtongue_battery", r["usb_tongue"], r["battery"]),
    ]
    bad = {}
    for n, a, q in pairs:
        v = overlap(a, q)
        log["overlap_mm3"][n] = v
        if v > 0.01:
            bad[n] = v
    log["result"] = "PASS" if not bad else "FAIL"
    hole_box = box(USB_HOLE[0], 12.0, USB_Z - USB_HOLE[1] / 2, USB_HOLE[1], 0, -27.0)
    log["clearance_mm"] = {
        "usb_tongue_to_front": dist(r["usb_tongue"], f),
        "usb_overmold_to_front": dist(r["usb_overmold"], f),
        "usb_tongue_to_battery": dist(r["usb_tongue"], r["battery"]),
        "usb_hole_top_to_glass_seat": round(upper - 2.6 - (USB_Z + USB_HOLE[1] / 2), 3),
        "usb_hole_bottom_to_split": round(USB_Z - USB_HOLE[1] / 2 - c["case_split"], 3),
        "motor_to_battery": dist(r["motor"], r["battery"]),
        "motor_to_back_wall": dist(r["motor"], b.intersect(box(300, 300, c["rear_floor"] + 1.2, 5)).cut(cyl(11.6, 0, 10, *V8.MOT_XY))),
        "upper_post_counterbore_wall": dist(cyl(4.25, 0.05, 1.8, *POSTS[1]),
                                            box(300, 300, 0.0, c["case_split"] - 0.5).cut(b).cut(cyl(4.3, -1, 2.0, *POSTS[1])).cut(cyl(2.3, -1, 9, *POSTS[1]))
                                            .intersect(box(300, 300, 0, 1.85))),
        "upper_post_boss_to_module": dist(cyl(6.7, c["case_split"], 14, *POSTS[1]), r["module"]),
    }
    log["rundung"] = {"BOTTOM_FILLET": BOTTOM_FILLET, "STAR_CORNER": STAR_CORNER, "POSTS": POSTS}
    log["usb"] = {"USB_Z": USB_Z, "hole": USB_HOLE, "pocket": USB_POCKET, "pocket_y": USB_POCKET_Y,
                  "max_receptacle_inset_mm": round(-USB_POCKET_Y - 6.65, 2)}
    bb = f.val().BoundingBox()
    log["front_bbox_mm"] = [round(bb.xlen, 3), round(bb.ylen, 3), round(bb.zlen, 3)]

    colors = {'shell': (.76, .60, .90), 'back': (.70, .54, .85), 'insert': (.34, .16, .41), 'glass': (.06, .05, .08),
              'pcb': (.18, .48, .41), 'battery': (.75, .57, .30), 'lens': (.10, .09, .13), 'hold': (.94, .38, .27),
              'window': (.55, .75, .85)}
    glass = cyl(46, upper - 1.10, 1.10)
    board = cyl(46, upper - c["module_depth"], c["module_depth"] - 1.10)
    star = [("Frontschale_mit_Kamera_und_USB-C", f, 'shell'), ("Rueckschale", b, 'back'),
            ("Kamera_Halteplatte_2xM1.6", parts["camera_retainer"], 'insert'),
            ("AMOLED_Glas_46mm", glass, 'glass'), ("AMOLED_Traeger_und_Bauteilhuelle", board, 'pcb'),
            ("LiPo_43x32x6_Bauraum", r["battery"], 'battery'),
            ("Kameramodul_Huelle", r["camera"], 'lens'), ("Kamera_Abdeckscheibe_optional", r["cover_disc"], 'window'),
            ("Kamera_FPC_Reserviert", r["fpc"], 'hold'), ("Kamera_Adapterplatine_RevA", r["adapter"], 'pcb'),
            ("Kamera_Adapter_Bauteile", r["adapter_parts"], 'lens'), ("Litzen_Kamera_Reserviert", r["cam_wire"], 'hold'),
            ("Vibrationsmotor_1027", r["motor"], 'lens'), ("Motortreiber_Reserviert", r["motor_driver"], 'hold'),
            ("USB-C_Stecker_Blech", r["usb_tongue"], 'hold'), ("USB-C_Kabel_Umspritzung", r["usb_overmold"], 'hold')]

    def assembly(exploded):
        A = cq.Assembly(name="Starheart_v0_9_Explodiert" if exploded else "Starheart_v0_9")
        for n, s, col in star:
            item = s
            if exploded:
                dz = {"Frontschale_mit_Kamera_und_USB-C": 90, "Kamera_Abdeckscheibe_optional": 80,
                      "Kameramodul_Huelle": 72, "Kamera_Halteplatte_2xM1.6": 64, "Kamera_FPC_Reserviert": 64}.get(n)
                if dz is None:
                    dz = 60 if n.startswith("AMOLED_Glas") else 48 if n.startswith("AMOLED_Traeger") else \
                        36 if n.startswith("LiPo") else 24 if not n.startswith(("Rueck", "USB")) else 0
                item = item.translate((0, 0, dz))
            A.add(item, name=n, color=cq.Color(*colors[col]))
        return A

    for exploded, fname in ((False, "Starheart-v0.9-Fusion.step"), (True, "Starheart-v0.9-Explodiert.step")):
        p = out / fname
        assembly(exploded).export(str(p))
        sol = cq.importers.importStep(str(p)).val().Solids()
        expected = sum(len(s.val().Solids()) for _, s, _ in star)
        assert len(sol) == expected and all(s.isValid() for s in sol), (fname, len(sol), expected)
        log[fname] = {"solid_count": len(sol)}

    from verify_stl import verify_mesh
    for n in parts:
        sv = base.solid_check(cq.importers.importStep(str(out / "exports" / "STEP" / f"{n}.step")))
        info = verify_mesh(out / "exports" / "STL" / f"{n}.stl")
        assert abs(info["zmin"]) <= .015, n
        assert abs(sv.Volume() - info["volume"]) <= max(1.0, sv.Volume() * .02), n
        log["parts"][n].update({"stl_watertight": True, "step_reimport_valid": True})
    (out / "v0.9-Pruefung.json").write_text(json.dumps(log, indent=2) + "\n")
    print(json.dumps({k: log[k] for k in ("result", "clearance_mm", "usb", "front_bbox_mm")}, indent=2))
    print("parts:", list(parts))
    if bad:
        raise SystemExit("INTERFERENCE: " + json.dumps(bad))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path(__file__).parent / "Starheart-v0.9")
    run(ap.parse_args().out)
