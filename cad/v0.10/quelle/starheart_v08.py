"""Starheart v0.8: v0.7 plus Sitzerkennung (Reedkontakt + Magnet) und Vibrationsmotor.

Aenderungen gegenueber v0.7:
- Rueckboden: Tasche fuer Neodym-Scheibe 6 x 1 mm von innen (Stern x 4,5 / y 4),
  1,3 mm Restwand nach aussen, Magnet buendig unter dem Akku.
- Ladeschale: Schlitz 18 x 2,8 mm von der Elektronikbucht nach oben fuer einen
  Glas-Reedkontakt 2 x 14 mm (laengs x, Mitte unter Stern x 0 / y 4), 1,0 mm
  Restwand zum Nest. Magnet sitzt ueber einem Ende der Glasroehre, nicht mittig.
- Rechter oberer Arm: Flachvibrationsmotor 1027 (10 x 2,7 mm) auf dem Rueckboden
  in einem 1-mm-Zentrierring mit Kabelluecke, Treiberplaetzchen 6 x 4 mm darueber.


Aenderungen gegenueber v0.6:
- Kamera-Adapterplatine (Trapez 32/18,8 x 12 mm, 0,8 mm) liegt auf dem Rueckboden
  in der oberen Spitze (Stern-y 17..29); FPC-Buchse an der schmalen Oberkante.
- Kameramodul um 180 Grad gedreht: das Flexkabel laeuft an der Spitzenseite nach
  unten und von der Spitze her in die Buchse (63/75-mm-Flexkabel, Schlaufe).
- Kontaktplatine 18 x 7,5 x 1,0 mm ersetzt den gedruckten Kontakttraeger,
  Sitz entsprechend flacher, Kodierstift des Docks mittig (x -0,5, pins_y + 2,25).
- Akku-Anschlagrippe oben in der Mitte ausgespart (Platz fuer die Adapterplatine).


Millimetres. Builds on starheart.py (v0.5, unchanged). Mechanical study only:
no validated schematic, camera module dimensions are a nominal 24-pin DVP CCM
envelope (8.5 x 8.5 x 6.5 mm, e.g. OV2640/OV5640) and must be measured.

Axes as in v0.5: +Y = upper star point, +Z = front (display side), z=0 = back.
"""
from pathlib import Path
import json
import argparse
import cadquery as cq
from cadquery import exporters
import starheart as base
from starheart import cyl, box, ext, off

CAM = {
    "cam_y": 29.7,          # lens axis, upper point centre line (x=0)
    "cam_w": 8.5,           # CCM lens-holder footprint
    "cam_h": 6.5,           # CCM height incl. lens barrel
    "cam_clear": 0.15,      # per side in pocket
    "fpc_gap": 0.6,         # FPC runs down along the -Y pocket wall
    "frame_wall": 1.4, "frame_wall_inner": 1.0,  # -Y wall towards the display
    "disc_d": 8.6, "disc_t": 0.7,   # optional cover window (acrylic/glass)
    "win_r_in": 1.95, "win_r_out": 2.95,  # conical window through 1.25 mm skin
    "plate_t": 1.2,
    "ear_x": 7.3, "ear_y": 28.4, "ear_d": 3.4, "pilot_d": 1.3, "plate_hole_d": 1.8,
    "fov_half_deg": 36.0,   # check cone for ~72 deg diagonal lenses
    # Rev-A-Kamera-Adapter (KiCad: Starheart-Kamera-Adapter), lokale Koordinaten -> Stern: y = 23 - ly
    "pcb_t": 0.8, "pcb_z0": 2.6, "pcb_yc": 23.0,
    "pcb_poly": [(-9.4, -6.0), (9.4, -6.0), (16.0, 6.0), (-16.0, 6.0)],
    "conn_h": 2.0,
}

V07 = {
    # Kontaktplatine 1,0 mm, Unterseite 0,02 mm hinter der Rueckflaeche
    "pad_seat_h": 1.22, "pad_inner_z0": 1.0,
    "key_x": -0.5, "key_dy": 2.25,
}
CONTACT_T = 1.0
CONTACT_Z0 = 0.02


# v0.8 Sitzerkennung und Vibration
MAG_D, MAG_T, MAG_XY = 6.0, 1.0, (4.5, 4.0)          # N52-Scheibe 6 x 1 mm, axial magnetisiert
REED_XY, REED_D, REED_L = (0.0, 4.0), 2.0, 14.0       # Glas-Reedkontakt (Schliesser), laengs x
REED_SLOT, REED_SKIN = (18.0, 2.8), 1.0               # Schlitz im Dock, Restwand zum Nest
MOT_XY, MOT_D, MOT_H = (29.5, 9.6), 10.0, 2.7         # Flachvibrationsmotor 1027
MOT_CLR, MOT_RING_H = 0.25, 1.0


def adapter_pcb(c, k):
    """Bestueckte Adapterplatine als Huellkoerper (Platine + Bauteile)."""
    yc, z0, t = k["pcb_yc"], k["pcb_z0"], k["pcb_t"]
    pts = [(x, yc - ly) for (x, ly) in k["pcb_poly"]]
    board = cq.Workplane("XY").workplane(offset=z0).polyline(pts).close().extrude(t)
    for i in range(17):
        board = board.cut(cyl(0.6, z0 - 0.1, t + 0.2, -8.0 + i, yc - (3.65 if i % 2 == 0 else 5.05)))
    zt = z0 + t
    def part(x, ly, w, l, h):
        return box(w, l, zt, h, x, yc - ly)
    conn = box(16.9, 6.6, zt, k["conn_h"], 0, yc - (-6.0 + 0.6) / 2)
    parts = conn
    for x in (-10.4, 10.4):
        parts = parts.union(part(x, 1.6, 3.0, 3.0, 1.25))
    for (x, ly, w, l) in [(11.54, 4.3, 0.6, 1.1), (9.26, 4.3, 0.6, 1.1), (-11.54, 4.3, 0.6, 1.1),
                          (-10.3, -0.7, 1.1, 0.6), (13.4, 4.4, 1.1, 0.6), (-13.2, 4.2, 1.1, 0.6), (-13.2, 5.25, 1.1, 0.6)]:
        parts = parts.union(part(x, ly, w, l, 0.6))
    return board, parts


DOCK_PCB_Z0 = 2.05     # 0,5-mm-Abstandshalter auf dem Unterboden (Oberseite z = 1,55)
DOCK_PCB_HOLES = [(-21.5, -16.5), (21.5, -16.5), (-21.5, 17.0), (21.5, 16.5)]


def dock_xy(kx, ky):
    """KiCad-Koordinaten der Dock-Platine (Mitte 0/0, y nach unten) -> Dock-Koordinaten."""
    return kx, 17.5 - ky


def dock_pcb():
    z0, t = DOCK_PCB_Z0, 1.6
    board = base.roundbox(50.0, 40.0, 3.0, z0, t).translate((0, 17.5, 0))
    for (kx, ky) in DOCK_PCB_HOLES:
        x, y = dock_xy(kx, ky)
        board = board.cut(cyl(2.2, z0 - .1, t + .2, x, y))
    zt = z0 + t
    def part(kx, ky, w, l, h):
        x, y = dock_xy(kx, ky)
        return box(w, l, zt, h, x, y)
    parts = part(0, -16.3, 8.94, 7.35, 3.26)                      # USB-C-Buchse
    for spec in [(-13.0, 5.5, 21.0, 17.5, 4.2),                  # XIAO ESP32-C3 aufgeloetet
                 (9.0, -8.0, 3.0, 3.0, 1.3), (15.0, 6.0, 3.0, 3.0, 1.3), (-16.0, -6.5, 3.7, 1.8, 1.35),
                 (-7.5, -9.0, 1.3, 2.0, 1.3),
                 (9.81, 15.5, 10.6, 2.6, 1.5), (20.27, 11.0, 5.5, 2.6, 1.5), (0.97, 15.5, 5.5, 2.6, 1.5)]:
        parts = parts.union(part(*spec))
    # USB-C-Stecker mit Kabel (Umspritzung 12,5 x 6,5 mm) durch den hinteren Kanal
    x, y = dock_xy(0, -20.0)
    plug_zc = zt + 1.63
    plug = box(12.4, 24.0, plug_zc - 3.25, 6.5, 0, y + 1.0 + 12.0).union(box(8.3, 1.2, plug_zc - 1.25, 2.5, 0, y + 0.6))
    return board, parts, plug


def contact_pcb(c):
    ay = c["pins_y"]
    z0 = CONTACT_Z0
    board = base.roundbox(c["pads_w"], c["pads_h"], 1.6, z0, CONTACT_T).translate((-.5, ay, 0))
    board = board.cut(cyl(2.2, z0 - .1, CONTACT_T + .2, -.5 + 0.0, ay + 2.25))
    for i in range(4):
        board = board.cut(cyl(0.6, z0 - .1, CONTACT_T + .2, -.5 - 4.5 + 3 * i, ay - 2.1))
    zt = z0 + CONTACT_T
    parts = box(2.7, 1.6, zt, 1.35, -.5 - 4.0, ay + 1.9)
    for x in (3.2, 5.6):
        parts = parts.union(box(1.0, 0.5, zt, 0.35, -.5 + x, ay + 1.9))
    pads = None
    for i in range(4):
        p = cyl(2.4, z0, 0.04, -.5 - 4.5 + 3 * i, ay)
        pads = p if pads is None else pads.union(p)
    return board, parts, pads


def build(c=None, k=CAM):
    c = c or (base.CFG | V07)
    parts, place, module, battery, led = base.make(c)
    w = base.profile(c)
    top, split = c["case_top"], c["case_split"]
    seat = top - c["glass_bridge"]            # underside of front skin, 22.25
    y = k["cam_y"]
    half = k["cam_w"] / 2 + k["cam_clear"]
    disc_z0 = seat - k["disc_t"]
    cam_top = disc_z0                          # module presses the cover disc
    cam_z0 = cam_top - k["cam_h"]
    pocket_z0 = cam_z0 - 0.30                  # room for a 0.3-0.5 mm foam pad
    # v0.8: Flexkabel auf der Spitzenseite (+Y)
    py0, py1 = y - half, y + half + k["fpc_gap"]
    fw = k["frame_wall"]

    outer = base.best_fillet(ext(w, split, top - split), ">Z", 4.45)

    # Holder frame hanging from the front skin, clipped to the outer body so it
    # never breaks through the rounded top edge near the tip.
    fwi = k["frame_wall_inner"]
    fy0, fy1 = py0 - fw, py1 + fwi
    frame = cq.Workplane("XY").workplane(offset=pocket_z0).center(0, (fy0 + fy1) / 2) \
        .rect(2 * (half + fw), fy1 - fy0).extrude(seat - pocket_z0 + 0.05)
    for s in (-1, 1):
        frame = frame.union(cyl(k["ear_d"], pocket_z0, 18.4 - pocket_z0, s * k["ear_x"], k["ear_y"]))
        frame = frame.union(box(2.2, k["ear_d"], pocket_z0, 18.4 - pocket_z0, s * (half + fw + 0.2), k["ear_y"]))
    frame = frame.intersect(outer)

    pocket = cq.Workplane("XY").workplane(offset=pocket_z0 - 0.1).center(0, (py0 + py1) / 2) \
        .rect(2 * half, py1 - py0).extrude(seat - pocket_z0 + 0.1)
    window = cq.Solid.makeCone(k["win_r_in"], k["win_r_out"], top - seat + 0.002,
                               cq.Vector(0, y, seat - 0.001), cq.Vector(0, 0, 1))
    window = cq.Workplane("XY").add(window)
    # Also clips the two upper v0.5 screw posts, which poked ~8.8 mm3 each
    # through the rounded top edge near the upper valleys.
    front = parts["front"].union(frame).cut(pocket).cut(window).intersect(outer)
    for s in (-1, 1):
        front = front.cut(cyl(k["pilot_d"], pocket_z0 - 0.1, 3.3, s * k["ear_x"], k["ear_y"]))

    # Retainer plate, screwed with 2x M1.6x4 self-tapping into the ears.
    pz0 = pocket_z0 - k["plate_t"]
    plate = cq.Workplane("XY").workplane(offset=pz0).center(0, (fy0 + fy1) / 2) \
        .rect(2 * (half + fw), fy1 - fy0).extrude(k["plate_t"])
    for s in (-1, 1):
        plate = plate.union(cyl(k["ear_d"], pz0, k["plate_t"], s * k["ear_x"], k["ear_y"]))
        plate = plate.union(box(2.2, k["ear_d"], pz0, k["plate_t"], s * (half + fw + 0.2), k["ear_y"]))
        plate = plate.cut(cyl(k["plate_hole_d"], pz0 - 0.1, k["plate_t"] + 0.2, s * k["ear_x"], k["ear_y"]))
    plate = plate.intersect(ext(off(w, -c["wall"] - 0.30), pz0 - 0.1, k["plate_t"] + 0.2))
    fpc_slot = box(9.5, k["fpc_gap"] + 0.2, pz0 - 0.1, k["plate_t"] + 0.2, 0, py1 - k["fpc_gap"] / 2)
    plate = plate.cut(fpc_slot)

    # Reference volumes (not printed).
    cam = box(k["cam_w"], k["cam_w"], cam_z0, k["cam_h"], 0, y)
    disc = cyl(k["disc_d"], disc_z0, k["disc_t"], 0, y)
    pcb, pcb_parts = adapter_pcb(c, k)
    zt = k["pcb_z0"] + k["pcb_t"]
    # Flexkabel: an der Spitzenseite senkrecht nach unten, dann waagerecht in die Buchse (Eingang y = 29)
    fpc_y = py1 - k["fpc_gap"] / 2
    fz = zt + 0.6
    fpc = box(8.4, 0.45, fz, cam_z0 + 0.6 - fz, 0, fpc_y).union(
        box(8.4, fpc_y + 0.225 - (k["pcb_yc"] + 6.0), fz, 0.45, 0, (fpc_y + 0.225 + k["pcb_yc"] + 6.0) / 2))
    # Litzen: von den Pads senkrecht hoch, dann ueber dem Akku zum Board-Header (wie v0.6)
    wire = box(17.0, 2.2, zt + 0.1, 10.0 - zt - 0.1, 0, 18.65).union(box(9.0, 17.0, 9.0, 1.0, 7.7, 10.5))
    cpcb, cparts, cpads = contact_pcb(c)
    dpcb, dparts, dplug = dock_pcb()
    # Abstandshalter 0,5 mm mit Loch fuer M2x3-Blechschrauben auf dem Unterboden
    for (kx, ky) in DOCK_PCB_HOLES:
        x, y = dock_xy(kx, ky)
        parts_bottom_boss = cyl(4.6, 1.55 - 0.05, 0.55, x, y).cut(cyl(1.6, 1.0, 1.2, x, y))
        parts = dict(parts) if not isinstance(parts, dict) else parts
        parts["dock_bottom"] = parts["dock_bottom"].union(parts_bottom_boss).cut(cyl(1.6, 0.6, 1.6, x, y))
    contact_wire = box(10.0, 1.6, CONTACT_Z0 + CONTACT_T + 0.05, 1.6, -.5, c["pins_y"] - 2.1)
    # Kabelkanal hinten fuer USB-C-Stecker bis 12,5 mm Breite aufweiten (v0.5: 12 x 7,3 mm)
    parts["dock_tray"] = parts["dock_tray"].cut(box(13.4, 25.0, 1.7, 8.0, 0, 48.0))
    # Akku-Anschlagrippe in der Mitte aussparen (Adapterplatine liegt davor)
    parts = dict(parts)
    floor = c["rear_floor"]
    parts["back"] = parts["back"].cut(box(33.4, 1.6, floor + 0.001, 2.2, 0, c["battery_cy"] + c["battery_y"] / 2 + 1.2))
    # Zentrierlippe an der Spitze ausklinken, damit das Flexkabel senkrecht vorbeilaeuft
    parts["back"] = parts["back"].cut(box(9.0, 2.8, split - 0.7, 2.0, 0, fpc_y - 0.4))
    import math
    t = math.tan(math.radians(k["fov_half_deg"]))
    pupil_z, pupil_r = cam_top - 0.5, 0.9
    fov = cq.Workplane("XY").add(cq.Solid.makeCone(pupil_r + t * (seat + 0.02 - pupil_z), pupil_r + t * (top + 0.3 - pupil_z),
                                                   top + 0.3 - seat - 0.02, cq.Vector(0, y, seat + 0.02), cq.Vector(0, 0, 1)))
    # --- v0.8: Sitzerkennung ---
    mag = cyl(MAG_D, floor - MAG_T - 0.1, MAG_T + 0.05, *MAG_XY)          # Magnet-Referenz (Oberkante 0,05 unter Boden)
    parts["back"] = parts["back"].cut(cyl(MAG_D + 0.2, floor - MAG_T - 0.1, MAG_T + 0.2, *MAG_XY))
    sx, sy = REED_XY
    slot = box(REED_SLOT[0], REED_SLOT[1], -5.8, 5.8 - REED_SKIN, sx, sy)   # Sternkoordinaten, unter dem Nest
    parts["dock_tray"] = parts["dock_tray"].cut(place(slot))
    rz = -REED_SKIN - 0.15 - REED_D / 2
    reed = cq.Workplane("YZ").workplane(offset=sx - REED_L / 2).center(sy, rz).circle(REED_D / 2).extrude(REED_L)
    reed = place(reed)
    reed_leads = place(box(REED_SLOT[0] - 0.4, 0.6, -5.8, 5.8 - REED_SKIN - 0.3, sx, sy)).cut(reed)
    # --- v0.8: Vibrationsmotor ---
    mx, my = MOT_XY
    ring = cyl(MOT_D + 1.6 + 2 * MOT_CLR, floor - 0.05, MOT_RING_H + 0.05, mx, my).cut(cyl(MOT_D + 2 * MOT_CLR, floor - 0.1, 2, mx, my))
    gap_dir = (-0.951, -0.309)   # Kabelluecke zur Sternmitte
    ring = ring.cut(box(3.0, 4.0, floor - 0.1, 2, mx + gap_dir[0] * (MOT_D / 2 + 1), my + gap_dir[1] * (MOT_D / 2 + 1))
                    .rotate((mx + gap_dir[0] * 6, my + gap_dir[1] * 6, 0), (mx + gap_dir[0] * 6, my + gap_dir[1] * 6, 1), 18))
    parts["back"] = parts["back"].union(ring)
    motor = cyl(MOT_D, floor + 0.1, MOT_H, mx, my)                          # 0,1 mm Klebepad
    driver = box(6.0, 4.0, floor + 0.1 + MOT_H + 0.4, 1.6, mx, my).rotate((mx, my, 0), (mx, my, 1), 18)
    parts["front"] = front
    del parts["star_pads"]
    parts["camera_retainer"] = plate
    refs = dict(camera=cam, cover_disc=disc, adapter=pcb, adapter_parts=pcb_parts, fpc=fpc, cam_wire=wire, fov=fov,
                module=module, battery=battery, led=led, contact=cpcb, contact_parts=cparts, contact_pads=cpads,
                contact_wire=contact_wire, dock_pcb=dpcb, dock_parts=dparts, dock_plug=dplug,
                magnet=mag, reed=reed, reed_leads=reed_leads, motor=motor, motor_driver=driver)
    return parts, place, refs


def overlap(a, b):
    return float(a.val().intersect(b.val()).Volume())


def run(out):
    out.mkdir(parents=True, exist_ok=True)
    (out / "exports" / "STEP").mkdir(parents=True, exist_ok=True)
    (out / "exports" / "STL").mkdir(parents=True, exist_ok=True)
    c = base.CFG | V07
    parts, place, r = build(c)
    print("geometry ok", flush=True)
    log = {"parts": {}, "overlap_mm3": {}}
    for n, s in parts.items():
        v = base.solid_check(s)
        bb = v.BoundingBox()
        log["parts"][n] = {"xyz_mm": [round(x, 3) for x in (bb.xlen, bb.ylen, bb.zlen)], "volume_mm3": round(v.Volume(), 3)}
        exporters.export(s, str(out / "exports" / "STEP" / f"{n}.step"))
        pose = s.rotate((0, 0, 0), (1, 0, 0), 180) if n in {"front", "coupon_display", "camera_retainer"} else s
        if n == "camera_retainer":
            pose = s  # prints flat on its underside
        exporters.export(base.upright(pose), str(out / "exports" / "STL" / f"{n}.stl"), tolerance=.055, angularTolerance=.15)
    upper = c["case_top"] - c["glass_bridge"]
    glass = cyl(46, upper - 1.10, 1.10)
    board = cyl(46, upper - c["module_depth"], c["module_depth"] - 1.10)
    star_wire = box(5.5, 35, 10.10, 1.2, 0, 4)
    f, b = parts["front"], parts["back"]
    pairs = [
        # v0.5 checks kept
        ("front_back", f, b), ("glass_front", r["module"], f), ("module_back", r["module"], b),
        ("battery_front", r["battery"], f), ("battery_back", r["battery"], b),
        ("docked_front_tray", place(f), parts["dock_tray"]), ("docked_back_tray", place(b), parts["dock_tray"]),
        # Kontaktplatine
        ("contact_back", r["contact"], b), ("contactparts_back", r["contact_parts"], b),
        ("contactparts_battery", r["contact_parts"], r["battery"]), ("contactwire_battery", r["contact_wire"], r["battery"]),
        ("contactwire_back", r["contact_wire"], b),
        ("contact_dockpins", r["contact"], parts["dock_pins"]),
        ("docked_contact_tray", place(r["contact"]), parts["dock_tray"]),
        # camera
        ("camera_front", r["camera"], f), ("camera_back", r["camera"], b), ("camera_module", r["camera"], r["module"]),
        ("camera_retainer", r["camera"], parts["camera_retainer"]), ("disc_front", r["cover_disc"], f),
        ("disc_camera", r["cover_disc"], r["camera"]), ("retainer_front", parts["camera_retainer"], f),
        ("retainer_back", parts["camera_retainer"], b), ("retainer_module", parts["camera_retainer"], r["module"]),
        ("fpc_front", r["fpc"], f), ("fpc_back", r["fpc"], b), ("fpc_retainer", r["fpc"], parts["camera_retainer"]),
        ("fpc_module", r["fpc"], r["module"]), ("fpc_battery", r["fpc"], r["battery"]), ("fpc_camera", r["fpc"], r["camera"]),
        ("fpc_adapterparts", r["fpc"], r["adapter_parts"]), ("fpc_adapter", r["fpc"], r["adapter"]),
        # Adapterplatine
        ("adapter_back", r["adapter"], b), ("adapter_front", r["adapter"], f), ("adapter_battery", r["adapter"], r["battery"]),
        ("adapterparts_back", r["adapter_parts"], b), ("adapterparts_front", r["adapter_parts"], f),
        ("adapterparts_module", r["adapter_parts"], r["module"]), ("adapterparts_battery", r["adapter_parts"], r["battery"]),
        ("adapterparts_retainer", r["adapter_parts"], parts["camera_retainer"]),
        ("wire_back", r["cam_wire"], b), ("wire_front", r["cam_wire"], f), ("wire_battery", r["cam_wire"], r["battery"]),
        ("wire_board", r["cam_wire"], board), ("wire_starwire", r["cam_wire"], star_wire), ("wire_adapterparts", r["cam_wire"], r["adapter_parts"]),
        ("wire_fpc", r["cam_wire"], r["fpc"]),
        ("fov_cone_front", r["fov"], f),
        ("docked_retainer_tray", place(parts["camera_retainer"]), parts["dock_tray"]),
        # Dock-Platine
        ("dockpcb_tray", r["dock_pcb"], parts["dock_tray"]), ("dockpcb_bottom", r["dock_pcb"], parts["dock_bottom"]),
        ("dockparts_tray", r["dock_parts"], parts["dock_tray"]), ("dockparts_pins", r["dock_parts"], place(parts["dock_pins"])),
        ("dockpcb_pins", r["dock_pcb"], place(parts["dock_pins"])),
        ("usbplug_tray", r["dock_plug"], parts["dock_tray"]), ("usbplug_bottom", r["dock_plug"], parts["dock_bottom"]),
        # v0.8 Sitzerkennung
        ("magnet_back", r["magnet"], b), ("magnet_battery", r["magnet"], r["battery"]),
        ("reed_tray", r["reed"], parts["dock_tray"]), ("reedleads_tray", r["reed_leads"], parts["dock_tray"]),
        ("reed_dockparts", r["reed"], r["dock_parts"]), ("reedleads_dockparts", r["reed_leads"], r["dock_parts"]),
        ("reed_docked_back", r["reed"], place(b)),
        # v0.8 Vibrationsmotor
        ("motor_back", r["motor"], b), ("motor_front", r["motor"], f), ("motor_battery", r["motor"], r["battery"]),
        ("motor_module", r["motor"], r["module"]), ("driver_back", r["motor_driver"], b), ("driver_front", r["motor_driver"], f),
        ("driver_motor", r["motor_driver"], r["motor"]), ("driver_module", r["motor_driver"], r["module"]),
        ("motor_wire", r["motor"], r["cam_wire"]), ("docked_motor_tray", place(r["motor"]), parts["dock_tray"]),
    ]
    for n, a, bb in pairs:
        val = overlap(a, bb)
        log["overlap_mm3"][n] = round(val, 4)
        print(n, round(val, 4), flush=True)
    bad = {n: v for n, v in log["overlap_mm3"].items() if v > 0.025}
    log["result"] = "OK" if not bad else {"interference": bad}
    # Minimum distances that matter for fit and wall strength.
    def dist(a, bb):
        return round(float(a.val().distance(bb.val())), 3)
    log["clearance_mm"] = {
        "camera_to_display_envelope": dist(r["camera"], r["module"]),
        "fpc_to_display_envelope": dist(r["fpc"], r["module"]),
        "fpc_to_battery": dist(r["fpc"], r["battery"]),
        "adapter_to_battery": dist(r["adapter"], r["battery"]),
        "adapter_to_back_wall": dist(r["adapter"].translate((0, 0, 0.5)), b.intersect(box(80, 40, 3.0, 4.0, 0, 25))),
        "adapterparts_to_display_envelope": dist(r["adapter_parts"], r["module"]),
        "contactparts_to_battery": dist(r["contact_parts"], r["battery"]),
        "fpc_to_tip_wall": dist(r["fpc"], f.union(b)),
        "dockparts_to_bay_ceiling": dist(r["dock_parts"], parts["dock_tray"]),
        "usbplug_to_channel": dist(r["dock_plug"], parts["dock_tray"]),
        "reed_to_docked_star": dist(r["reed"], place(b)),
        "magnet_to_reed_axis": round(dist(place(r["magnet"]), r["reed"]) + REED_D / 2, 3),
        "reed_to_dockparts": dist(r["reed"], r["dock_parts"]),
        "magnet_outer_skin": round(c["rear_floor"] - MAG_T - 0.1, 3),
        "motor_to_battery": dist(r["motor"], r["battery"]),
        "motor_to_wall": dist(r["motor"], b.cut(box(200, 200, -1, c["rear_floor"] + 0.01))),
        "driver_to_front": dist(r["motor_driver"], f),
        "window_to_glass_aperture_edge": round(CAM["cam_y"] - CAM["win_r_out"] - c["glass_aperture"] / 2, 3),
    }
    # Exterior is unchanged except the window: compare bounding boxes with v0.5.
    fb = f.val().BoundingBox()
    log["front_bbox_mm"] = [round(fb.xlen, 3), round(fb.ylen, 3), round(fb.zlen, 3)]

    colors = {'shell': (.76, .60, .90), 'back': (.70, .54, .85), 'tray': (.80, .68, .92), 'insert': (.34, .16, .41),
              'glass': (.06, .05, .08), 'pcb': (.18, .48, .41), 'battery': (.75, .57, .30), 'lens': (.10, .09, .13),
              'hold': (.94, .38, .27), 'metal': (.78, .60, .24), 'led': (.98, .87, .62), 'window': (.55, .75, .85)}
    star = [("Frontschale_mit_Kamerafenster", f, 'shell'), ("Rueckschale", b, 'back'),
            ("Kontaktplatine_18x7.5x1.0", r["contact"], 'pcb'), ("Kontaktplatine_Bauteile", r["contact_parts"], 'lens'),
            ("Kontaktplatine_Goldpads", r["contact_pads"], 'metal'),
            ("Kamera_Halteplatte_2xM1.6", parts["camera_retainer"], 'insert'),
            ("AMOLED_Glas_46mm", glass, 'glass'), ("AMOLED_Traeger_und_Bauteilhuelle", board, 'pcb'),
            ("LiPo_43x32x6_Bauraum_kein_Kaufteil", r["battery"], 'battery'), ("Kabelweg_Stern_Reserviert", star_wire, 'hold'),
            ("Kameramodul_DVP24_8.5x8.5x6.5_Huelle", r["camera"], 'lens'), ("Kamera_Abdeckscheibe_8.6x0.7_optional", r["cover_disc"], 'window'),
            ("Kamera_FPC_Schlaufe_Reserviert", r["fpc"], 'hold'), ("Kamera_Adapterplatine_RevA", r["adapter"], 'pcb'),
            ("Kamera_Adapter_Bauteile", r["adapter_parts"], 'lens'),
            ("Litzen_Kamera_zu_Header_Reserviert", r["cam_wire"], 'hold'), ("Litzen_Kontaktplatine_Reserviert", r["contact_wire"], 'hold'),
            ("Magnet_N52_6x1", r["magnet"], 'metal'), ("Vibrationsmotor_1027_10x2.7", r["motor"], 'lens'),
            ("Motortreiber_6x4_Reserviert", r["motor_driver"], 'hold')]
    dock = [("Ladeschale", parts['dock_tray'], 'tray'), ("Unterboden", parts['dock_bottom'], 'back'),
            ("Federpintraeger", place(parts['dock_pins']), 'insert'), ("Lade_LED_3mm_Platzhalter", r["led"], 'led'),
            ("Dock_Platine_RevA", r["dock_pcb"], 'pcb'), ("Dock_Platine_Bauteile", r["dock_parts"], 'lens'),
            ("USB-C_Stecker_Reserviert", r["dock_plug"], 'hold'),
            ("Reedkontakt_2x14_Glas", r["reed"], 'window'), ("Reed_Anschlussdraehte_Reserviert", r["reed_leads"], 'hold')]

    def assembly(exploded, with_dock=True):
        A = cq.Assembly(name="Starheart_v0_8_Explodiert" if exploded else "Starheart_v0_8")
        S = cq.Assembly(name="Stern")
        for n, s, col in star:
            item = place(s) if with_dock else s
            if exploded:
                dz = {"Frontschale_mit_Kamerafenster": 130, "Kamera_Abdeckscheibe_8.6x0.7_optional": 118,
                      "Kameramodul_DVP24_8.5x8.5x6.5_Huelle": 108, "Kamera_Halteplatte_2xM1.6": 98,
                      "Kamera_FPC_Schlaufe_Reserviert": 98}.get(n)
                if dz is None:
                    dz = 103 if n.startswith('AMOLED_Glas') else 83 if n.startswith('AMOLED_Traeger') else 68 if n.startswith('LiPo') else 41
                item = item.translate((0, 0, dz))
            S.add(item, name=n, color=cq.Color(*colors[col]))
        A.add(S, name="Stern")
        if with_dock:
            D = cq.Assembly(name="Dock")
            for n, s, col in dock:
                if exploded and n == "Unterboden":
                    s = s.translate((0, 0, -12))
                D.add(s, name=n, color=cq.Color(*colors[col]))
            A.add(D, name="Dock")
        return A

    for exploded, fname in ((False, "Starheart-v0.8-Fusion.step"), (True, "Starheart-v0.8-Explodiert.step")):
        p = out / fname
        assembly(exploded).export(str(p))
        sol = cq.importers.importStep(str(p)).val().Solids()
        expected = sum(len(s.val().Solids()) for _, s, _ in star) + sum(len(s.val().Solids()) for _, s, _ in dock)
        assert len(sol) == expected and all(s.isValid() for s in sol), (fname, len(sol), expected)
        log[fname] = {"solid_count": len(sol)}
    p = out / "exports" / "Starheart-v0.8-Stern-einzeln.step"
    assembly(False, with_dock=False).export(str(p))

    from verify_stl import verify_mesh
    for n in parts:
        sv = base.solid_check(cq.importers.importStep(str(out / "exports" / "STEP" / f"{n}.step")))
        info = verify_mesh(out / "exports" / "STL" / f"{n}.stl")
        if abs(info["zmin"]) > .015:
            raise AssertionError(f"{n}: not on bed")
        if abs(sv.Volume() - info["volume"]) > max(1.0, sv.Volume() * .02):
            raise AssertionError(f"{n}: mesh/STEP mismatch")
        log["parts"][n].update({"stl_watertight": True, "step_reimport_valid": True})
    (out / "v0.8-Pruefung.json").write_text(json.dumps(log, indent=2) + "\n")
    print(json.dumps({k: log[k] for k in ("result", "clearance_mm", "front_bbox_mm")}, indent=2))
    if bad:
        raise SystemExit("INTERFERENCE: " + json.dumps(bad))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=Path(__file__).parent / "Starheart-v0.8")
    run(ap.parse_args().out)
