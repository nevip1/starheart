"""Starheart v0.10: nur Amazon-Teile. Stern ohne Kamera, ohne eigene Platine, Laden ueber USB-C.

Aenderungen gegenueber v0.9:
- Kamera gestrichen (sie braucht 1,2 V und 2,8 V; dafuer gibt es auf Amazon keine passend
  kleine Fertigloesung, der Kamera-Adapter muesste bei JLCPCB bestellt werden).
- Damit entfallen: Kamerafenster, Kameratasche, Rahmen, Halteplatte, FPC-Schlitz und
  die Kamera-Adapterplatine. Die obere Spitze ist wieder geschlossen wie in v0.5.
- Bleibt aus v0.9: USB-C-Oeffnung unten, runde Unterkante (R 4), weichere Spitzen (R 7,5),
  versetzte obere Schraubdome, Vibrationsmotor 1027 im rechten oberen Arm.
"""
import argparse
import json
from pathlib import Path

import cadquery as cq
from cadquery import exporters

import starheart as base
import starheart_v08 as V8
import starheart_v09 as V9
from starheart import box, cyl


def config():
    return V9.config()


def build(c=None):
    c = c or config()
    items, place, module, battery, led = base.make(c)
    floor, split = c["rear_floor"], c["case_split"]
    b, f = items["back"], items["front"]

    # Kontaktsitz der alten Dock-Variante schliessen
    aw, ah, ay = c["pads_w"], c["pads_h"], c["pins_y"]
    fill = base.roundbox(aw + 0.6, ah + 0.6, 1.7, 0.0, floor).translate((-.5, ay, 0))
    b = b.union(fill.intersect(base.ext(base.profile(c), 0.0, floor)))

    # Vibrationsmotor wie v0.8
    mx, my = V8.MOT_XY
    ring = cyl(V8.MOT_D + 1.6 + 2 * V8.MOT_CLR, floor - 0.05, V8.MOT_RING_H + 0.05, mx, my) \
        .cut(cyl(V8.MOT_D + 2 * V8.MOT_CLR, floor - 0.1, 2, mx, my))
    gx, gy = -0.951, -0.309
    ring = ring.cut(box(3.0, 4.0, floor - 0.1, 2, mx + gx * (V8.MOT_D / 2 + 1), my + gy * (V8.MOT_D / 2 + 1))
                    .rotate((mx + gx * 6, my + gy * 6, 0), (mx + gx * 6, my + gy * 6, 1), 18))
    b = b.union(ring)
    motor = cyl(V8.MOT_D, floor + 0.1, V8.MOT_H, mx, my)
    driver = box(6.0, 4.0, floor + 0.1 + V8.MOT_H + 0.4, 1.6, mx, my).rotate((mx, my, 0), (mx, my, 1), 18)

    # Runde Unterkante wie v0.9, mit Wand um die oberen Schraubsenkungen
    hull = base.best_fillet(base.ext(base.profile(c), 0, split), "<Z", V9.BOTTOM_FILLET)
    hull = hull.union(box(300, 300, split - 0.01, 20))
    for x, y in V9.POSTS[:2]:
        pad = cyl(4.25 + 2.0, 0, split, x, y).intersect(base.ext(base.profile(c), 0, split))
        hull = hull.union(base.best_fillet(pad, "<Z", 0.6))
    b = b.intersect(hull)

    # USB-C-Oeffnung wie v0.9
    hole = box(V9.USB_HOLE[0], 12.0, V9.USB_Z - V9.USB_HOLE[1] / 2, V9.USB_HOLE[1], 0, -27.0)
    pocket = box(V9.USB_POCKET[0], 6.0, V9.USB_Z - V9.USB_POCKET[1] / 2, V9.USB_POCKET[1], 0, V9.USB_POCKET_Y - 3.0)
    f = f.cut(hole).cut(pocket)
    tongue = box(8.4, 6.65, V9.USB_Z - 1.3, 2.6, 0, V9.USB_RECEPT_Y - 6.65 / 2)
    overmold = box(12.4, 20.0, V9.USB_Z - 3.25, 6.5, 0, V9.USB_RECEPT_Y - 6.65 - 10.0)

    parts = {"front": f, "back": b, "coupon_display": items["coupon_display"]}
    refs = dict(module=module, battery=battery, motor=motor, motor_driver=driver,
                usb_tongue=tongue, usb_overmold=overmold)
    return parts, refs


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
        exporters.export(base.print_pose(n, s), str(out / "exports" / "STL" / f"{n}.stl"), tolerance=.055, angularTolerance=.15)
    pairs = [("front_back", f, b), ("module_front", r["module"], f), ("module_back", r["module"], b),
             ("battery_front", r["battery"], f), ("battery_back", r["battery"], b), ("battery_module", r["battery"], r["module"]),
             ("motor_back", r["motor"], b), ("motor_front", r["motor"], f), ("motor_battery", r["motor"], r["battery"]),
             ("driver_back", r["motor_driver"], b), ("driver_front", r["motor_driver"], f),
             ("usbtongue_front", r["usb_tongue"], f), ("usbtongue_back", r["usb_tongue"], b),
             ("usbovermold_front", r["usb_overmold"], f), ("usbovermold_back", r["usb_overmold"], b)]
    bad = {}
    for n, a, q in pairs:
        v = V9.overlap(a, q)
        log["overlap_mm3"][n] = v
        if v > 0.01:
            bad[n] = v
    log["result"] = "PASS" if not bad else "FAIL"
    tip = f.intersect(box(30, 20, 0, 30, 0, 38)).val().Volume()
    log["checks"] = {"usb_tongue_to_front": V9.dist(r["usb_tongue"], f), "usb_overmold_to_front": V9.dist(r["usb_overmold"], f),
                     "motor_to_battery": V9.dist(r["motor"], r["battery"]), "top_tip_volume_mm3": round(tip, 1)}
    bb = f.val().BoundingBox()
    log["outer_mm"] = [round(bb.xlen, 2), round(bb.ylen, 2), round(c["case_top"], 2)]

    colors = {'shell': (.76, .60, .90), 'back': (.70, .54, .85), 'glass': (.06, .05, .08), 'pcb': (.18, .48, .41),
              'battery': (.75, .57, .30), 'lens': (.10, .09, .13), 'hold': (.94, .38, .27)}
    upper = c["case_top"] - c["glass_bridge"]
    star = [("Frontschale_mit_USB-C", f, 'shell'), ("Rueckschale", b, 'back'),
            ("AMOLED_Glas_46mm", cyl(46, upper - 1.10, 1.10), 'glass'),
            ("AMOLED_Traeger_und_Bauteilhuelle", cyl(46, upper - c["module_depth"], c["module_depth"] - 1.10), 'pcb'),
            ("LiPo_43x32x6_Bauraum", r["battery"], 'battery'), ("Vibrationsmotor_1027", r["motor"], 'lens'),
            ("Motortreiber_Reserviert", r["motor_driver"], 'hold'), ("USB-C_Stecker_Blech", r["usb_tongue"], 'hold'),
            ("USB-C_Kabel_Umspritzung", r["usb_overmold"], 'hold')]
    for exploded, fname in ((False, "Starheart-v0.10-Fusion.step"), (True, "Starheart-v0.10-Explodiert.step")):
        A = cq.Assembly(name="Starheart_v0_10_Explodiert" if exploded else "Starheart_v0_10")
        for n, s, col in star:
            dz = 0
            if exploded:
                dz = {"Frontschale_mit_USB-C": 80, "AMOLED_Glas_46mm": 60, "AMOLED_Traeger_und_Bauteilhuelle": 48,
                      "LiPo_43x32x6_Bauraum": 30, "Vibrationsmotor_1027": 20, "Motortreiber_Reserviert": 24}.get(n, 0)
            A.add(s.translate((0, 0, dz)), name=n, color=cq.Color(*colors[col]))
        p = out / fname
        A.export(str(p))
        sol = cq.importers.importStep(str(p)).val().Solids()
        assert len(sol) == len(star) and all(s.isValid() for s in sol), (fname, len(sol))
        log[fname] = {"solid_count": len(sol)}
    from verify_stl import verify_mesh
    for n in parts:
        info = verify_mesh(out / "exports" / "STL" / f"{n}.stl")
        assert abs(info["zmin"]) <= .015, n
        log["parts"][n]["stl_watertight"] = True
    (out / "v0.10-Pruefung.json").write_text(json.dumps(log, indent=2) + "\n")
    print(json.dumps({k: log[k] for k in ("result", "checks", "outer_mm")}, indent=2))
    if bad:
        raise SystemExit("INTERFERENCE: " + json.dumps(bad))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path(__file__).parent / "Starheart-v0.10")
    run(ap.parse_args().out)
