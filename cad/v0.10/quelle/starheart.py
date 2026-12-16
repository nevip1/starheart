"""Starheart prototype CAD source, all dimensions mm. See README."""
from pathlib import Path
import math
import argparse
import json
import cadquery as cq
from cadquery import exporters

CFG = {
    # Board drawing: 46.00 outer glass, 36.75 active, 6.20+4.00 overall.
    "glass_od":46.0, "glass_aperture":43.0, "module_depth":10.2,
    "glass_clearance":0.35, "case_top":23.5, "case_split":8.0,
    "wall":2.35, "glass_bridge":1.25,
    "star_tip":45.0, "star_valley":29.4, "star_corner":6.2,
    "rear_floor":2.4, "seam_clearance":0.30,
    "battery_x":43.0, "battery_y":32.0, "battery_z":6.0,
    "battery_cy":0.0,
    "pins_pitch":3.0, "pins_dia":1.65, "pads_dia":2.10,
    "pads_w":18.0, "pads_h":7.5, "pins_y":-17.5,
    "tray_w":105.0,"tray_l":112.0,"tray_r":12.0,"tray_h":22.6,
    "nest_z":15.4, "nest_tilt":5.0,"nest_clearance":0.75,
    
}

def cyl(d,z,h,x=0,y=0):
    return cq.Workplane("XY").workplane(offset=z).center(x,y).circle(d/2).extrude(h)

def box(w,l,z,h,x=0,y=0):
    return cq.Workplane("XY").workplane(offset=z).center(x,y).rect(w,l).extrude(h)

def profile(c):
    points=[]
    for j in range(10):
        a=j*math.pi/5
        r=c["star_tip"] if j%2==0 else c["star_valley"]
        points.append((-r*math.sin(a), r*math.cos(a)))
    polygon=cq.Workplane("XY").polyline(points).close().val()
    face=cq.Face.makeFromWires(polygon)
    return face.fillet2D(c["star_corner"],face.Vertices()).outerWire()

def off(wire,d):
    if not d: return wire
    wires=wire.offset2D(d,kind="intersection")
    if len(wires)!=1 or not wires[0].isValid(): raise ValueError(f"Bad outline offset {d}")
    return wires[0]

def ext(wire,z,h):
    return cq.Workplane("XY").add(wire.translate(cq.Vector(0,0,z))).toPending().extrude(h)

def best_fillet(obj, select, radius):
    return obj.edges(select).fillet(radius)

def roundbox(w,l,r,z,h):
    return box(w,l,z,h).edges("|Z").fillet(r)

def xz(rect, start, depth):
    # XZ normal is -Y. start is the actual Y at that plane.
    return cq.Workplane("XZ",origin=(0,start,0)).center(rect[0],rect[1]).rect(rect[2],rect[3]).extrude(depth)

def make(c):
    w=profile(c)
    t=c["wall"]; split=c["case_split"]; top=c["case_top"]
    face=c["glass_bridge"]; seat=top-face
    backinside=off(w,-t)
    posts=c.get("posts",[(-19.1,20.8),(19.1,20.8),(-19.9,-25.1),(19.9,-25.1)])
    # Front: bezel with a rear-inserted module and a serviceable rear cover.
    front=best_fillet(ext(w,split,top-split),">Z",4.45)
    front=front.cut(ext(backinside,split-.1,top-5.0-split+.1))
    cap=ext(off(w,-5.30),top-5.06,seat-(top-5.06))
    front=front.cut(cap)
    front=front.cut(cyl(c["glass_aperture"],seat-.1,face+.25))
    for x,y in posts:
        front=front.union(cyl(6.7,split,seat-split+.15,x,y).intersect(ext(w,split-.1,seat-split+.5)))
        front=front.cut(cyl(1.65,split-.1,8.0,x,y))
    # Glass guide ring does not cover active glass. Inner edge is 46.70 by default.
    g_od=c["glass_od"]+2*c["glass_clearance"]
    g_support=cyl(g_od+2.9,seat-2.6,2.7).cut(cyl(g_od,seat-2.7,3.0))
    # Ring joins bezel at upper end. The measured full rear PCB is unobstructed.
    front=front.union(g_support)
    # Back: lower cap, alignment lip; keep underside square around contact opening.
    floor=c["rear_floor"]
    back=best_fillet(ext(w,0,split),"<Z",1.6)
    back=back.cut(ext(off(w,-t),floor,split-floor+.2))
    lip=ext(off(w,-t-c["seam_clearance"]),split-.30,1.50).cut(ext(off(w,-t-1.6),split-.35,1.65))
    for x,y in posts:
        lip=lip.cut(cyl(7.05,split-.5,2.0,x,y))
    land=ext(off(w,-.75),split-.45,.45).cut(ext(off(w,-t-1.6),split-.52,.67))
    back=back.union(land).union(lip)
    for x,y in posts:
        back=back.union(cyl(6.5,floor-.2,split-floor+.2,x,y).intersect(ext(w,floor-.3,split-floor+.5)))
        back=back.cut(cyl(2.24,-.1,split+.3,x,y))
        back=back.cut(cyl(4.25,-.1,1.9,x,y))
    # Protected LiPo envelope + soft retention allowance; do not grip battery tightly.
    bw,bl,bz=c["battery_x"],c["battery_y"],c["battery_z"]
    cy=c["battery_cy"]
    for s in (-1,1):
        back=back.union(box(1.3,bl+1,floor-.15,1.9,s*(bw/2+1.25),cy))
    back=back.union(box(bw+2.1,1.2,floor-.15,1.9,0,cy+bl/2+1.2))
    battery=box(bw,bl,floor+.3,bz,0,cy)
    # Unprinted reference volumes only. Full board depth from manufacturer's dimension illustration.
    module=cyl(c["glass_od"],seat-c["module_depth"],c["module_depth"])
    # Centre hole pattern of keyed contact block, left-to-right power then data.
    pitch=c["pins_pitch"]
    xy=[((i-1.5)*pitch-.5,c["pins_y"]) for i in range(4)]
    aw,ah=c["pads_w"],c["pads_h"]
    ay=c["pins_y"]
    contact=roundbox(aw,ah,1.6,0,1.50).translate((-.5,ay,0))
    contact=contact.union(roundbox(aw-2.60,ah-2.0,1.3,1.38,1.12).translate((-.5,ay,0)))
    # An external stepped seat leaves solid shoulders in the back plate.
    seat_outer=roundbox(aw+.48,ah+.48,1.6,-.1,c.get("pad_seat_h",1.62)).translate((-.5,ay,0))
    seat_inner=roundbox(aw-2.10,ah-1.52,1.3,c.get("pad_inner_z0",1.48),floor+.45).translate((-.5,ay,0))
    back=back.cut(seat_outer).cut(seat_inner)
    for x,y in xy:
        contact=contact.cut(cyl(c["pads_dia"],-.1,2.8,x,y))
    # Key socket offset to left, rear-only / does not reach battery.
    key_x,key_y=c.get("key_x",-7.65),ay+c.get("key_dy",2.75)
    contact=contact.cut(cyl(2.2,-.1,1.22,key_x,key_y))
    # Dock placement uses exactly the shell outline and same pad coords. X axis lift tips away from user.
    def place(s):
        return s.rotate((0,0,0),(1,0,0),c["nest_tilt"]).translate((0,0,c["nest_z"]))
    h=c["tray_h"]; tw=c["tray_w"]; tl=c["tray_l"]
    tray0=roundbox(tw,tl,c["tray_r"],0,h)
    tray0=best_fillet(tray0,">Z",.9)
    nest_cut=place(ext(off(w,c["nest_clearance"]),-.08,36))
    tray=tray0.cut(nest_cut)
    # Rear-accessible underside bay for a small dock controller and protection board;
    # rear cable channel entered through enclosure back without a star-side hole.
    tray=tray.cut(roundbox(69,64,5,1.65,8.52).translate((0,6,0)))
    tray=tray.cut(roundbox(75,70,6,-.15,1.85).translate((0,6,0)))
    tray=tray.cut(box(12,25,1.7,7.3,0,48.0))
    tray=tray.cut(box(9,19,-.1,2.1,0,49.0))
    # Top-removable pin-block: replace the block for hardware changes without reprinting case.
    block=roundbox(aw,ah,1.6,-3.0,3.0).translate((-.5,ay,0))
    for x,y in xy:
        block=block.cut(cyl(c["pins_dia"],-3.1,3.3,x,y))
    block=block.union(cyl(1.80,-.13,1.00,key_x,key_y))
    cut=roundbox(aw+.48,ah+.48,1.6,-3.18,3.42).translate((-.5,ay,0))
    tray=tray.cut(place(cut))
    # Through path for wires behind insert.
    tray=tray.cut(box(aw-3,ah-2,-.15,13, -.5, ay))
    # Front thumb scoop and a single round nominal 3 mm LED, offset from the scoop.
    tray=tray.cut(cyl(20,16.7,13,0,-49.0))
    led_x, led_z=25,13
    led_bore=cq.Workplane("XZ",origin=(0,-47,0)).center(led_x,led_z).circle(3.30/2).extrude(9)
    tray=tray.cut(led_bore)
    tray=tray.cut(xz((25,11,7.3,6.4),-19,30.9))
    # Purchased LED reference, excluded from print exports. No electrical representation.
    led=cq.Workplane("XZ",origin=(0,-51.4,0)).center(led_x,led_z).circle(3.0/2).extrude(4.5)
    # Future low side clips can key into two recessed mounting holes; the
    # actual preload and hold-down are selected after measuring chosen pins.
    for hx in (-36,36):
        tray=tray.cut(cyl(1.7,h-4.9,5.1,hx,-27.5))
    # Bottom access plate with mounting holes. Case screws fit solid material beside bay.
    bottom=roundbox(74.45,69.4,5.7,.1,1.45).translate((0,6,0))
    for x,y in [(-34,-26),(34,-26),(-34,37),(34,37)]:
        tray=tray.cut(cyl(1.65,-.08,4.55,x,y))
        bottom=bottom.cut(cyl(2.22,0,1.66,x,y))
    # Primary manufacturing test coupons, fit-sensitive dimensions only.
    test_display=cyl(g_od+6,0,3.90)
    test_display=test_display.cut(cyl(g_od,-.05,2.35)).cut(cyl(c["glass_aperture"],2.20,1.90))
    a=box(aw+8,ah+6,0,3.2,-.5,ay).cut(seat_outer).cut(seat_inner)
    test_mate=box(aw+8,ah+6,-3.2,3.2,-.5,ay).cut(cut).cut(box(aw-2,ah-2,-3.25,3.5,-.5,ay))
    return dict(front=front, back=back, star_pads=contact, dock_tray=tray, dock_bottom=bottom,
                dock_pins=block,
                coupon_display=test_display, coupon_star_seat=a,coupon_dock_seat=test_mate), place, module,battery,led

def upright(s):
    z=s.val().BoundingBox().zmin
    return s.translate((0,0,-z))

def print_pose(n,s):
    if n in {"front","coupon_display"}:
        s=s.rotate((0,0,0),(1,0,0),180)
    return upright(s)

def solid_check(s):
    v=s.val()
    solids=v.Solids()
    if len(solids)!=1 or not v.isValid(): raise AssertionError(f"invalid or disconnected ({len(solids)} solids)")
    return v

def overlap(a,b):
    s=a.val().intersect(b.val())
    return float(s.Volume())

def run(c,out):
    out.mkdir(parents=True,exist_ok=True)
    (out/"STEP").mkdir(exist_ok=True)
    (out/"STL").mkdir(exist_ok=True)
    items, place, module,battery,led=make(c)
    print("Geometry created",flush=True)
    log={"parts":{},"overlap_mm3":{}}
    def limit(name,a,b,max_overlap=.025):
        print("Fit: "+name,flush=True)
        val=overlap(a,b); log["overlap_mm3"][name]=round(val,5)
        if val>max_overlap: raise AssertionError(f"{name} overlap {val:.3f} mm3")
    for n, s in items.items():
        print("Export: "+n,flush=True)
        try: v=solid_check(s)
        except Exception as e: raise RuntimeError(f"{n}: {e}") from e
        bb=v.BoundingBox()
        log["parts"][n]={"xyz_mm":[round(v,3) for v in (bb.xlen,bb.ylen,bb.zlen)],"volume_mm3":round(v.Volume(),3)}
        exporters.export(s,str(out/"STEP"/f"{n}.step"))
        exporters.export(print_pose(n,s),str(out/"STL"/f"{n}.stl"),tolerance=.055,angularTolerance=.15)
    f,b=items["front"],items["back"]
    for n,a,b1 in [("front_back",f,b),("glass_front",module,f),("module_back",module,b),("battery_front",battery,f),("battery_back",battery,b),("battery_module",battery,module),("pads_back",items["star_pads"],b),("docked_front_tray",place(f),items["dock_tray"]),("docked_back_tray",place(b),items["dock_tray"]),("dock_bottom_tray",items["dock_bottom"],items["dock_tray"]),("pad_coupon",items["star_pads"],items["coupon_star_seat"]),("pin_coupon",items["dock_pins"],items["coupon_dock_seat"]),("pins_tray",place(items["dock_pins"]),items["dock_tray"]),("pins_docked_back",place(items["dock_pins"]),place(b)),("pin_key_pad_seat",items["dock_pins"],items["star_pads"]),("led_tray",led,items["dock_tray"])]:
        limit(n,a,b1)
    palette={"front":(.76,.60,.90),"back":(.70,.54,.85),"star_pads":(.45,.32,.54),"dock_tray":(.80,.68,.92),"dock_bottom":(.66,.53,.80),"dock_pins":(.33,.16,.40)}
    stars={"front","back","star_pads"}
    docks={"dock_tray","dock_bottom","dock_pins"}
    for mode,name in (("star","Starheart-v0.5-Stern"),("dock","Starheart-v0.5-Ladeschale"),("set","Starheart-v0.5-Mechanik")):
        assm=cq.Assembly(name=name)
        for n,s in items.items():
            if n.startswith("coupon") or (mode=="star" and n not in stars) or (mode=="dock" and n not in docks):continue
            dock_position=(n=="dock_pins") or (mode=="set" and n in stars)
            assm.add(place(s) if dock_position else s,name=n,color=cq.Color(*palette[n]))
        if mode!="dock":
            assm.add(place(module) if mode=="set" else module,name="display_module_envelope",color=cq.Color(.06,.05,.08))
            assm.add(place(battery) if mode=="set" else battery,name="battery_placeholder",color=cq.Color(.73,.49,.19))
        if mode!="star":
            assm.add(led,name="round_3mm_led_reference",color=cq.Color(.98,.89,.73))
        path=out/(name+".step")
        assm.export(str(path))
        reread=cq.importers.importStep(str(path)).val().Solids()
        expected={"star":5,"dock":4,"set":9}[mode]
        assert len(reread)==expected and all(x.isValid() for x in reread), name
    # Re-open both formats: STEP exact solid, STL watertight triangulated print mesh.
    from verify_stl import verify_mesh
    for n in items:
        step=cq.importers.importStep(str(out/"STEP"/f"{n}.step"))
        sv=solid_check(step)
        info=verify_mesh(out/"STL"/f"{n}.stl")
        if abs(info["zmin"])>.015: raise AssertionError(f"{n}: orientation not on print bed")
        if abs(sv.Volume()-info["volume"])>max(1.0,sv.Volume()*.02): raise AssertionError(f"{n}: mesh/STEP volume mismatch")
        log["parts"][n].update({"stl_watertight":True,"step_reimport_valid":True,"triangles":info["triangles"]})
    (out/"verification.json").write_text(json.dumps(log,indent=2)+"\n")
    print(json.dumps(log,indent=2))
if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--out",type=Path,default=Path(__file__).parent/"exports")
    p.add_argument("--config",type=Path,help="JSON overrides in mm")
    args=p.parse_args()
    settings=CFG|json.loads(args.config.read_text()) if args.config else CFG
    run(settings,args.out)
