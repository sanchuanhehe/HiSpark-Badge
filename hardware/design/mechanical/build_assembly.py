"""Build the CORE prototype from the exported PCB datum and component keep-in envelopes.

Run with FreeCAD's Python console via exec(open("build_assembly.py").read()) or
use the bundled Python interpreter with FreeCAD's lib directory on sys.path.
Set BADGE_MECH_DIR to this directory when running in the console.
KiCad coordinates are in mm. The PCB front surface is Z=0.
"""
from pathlib import Path
import json, math, os
import FreeCAD as App
import Part, MeshPart, Mesh
from collections import Counter
V=App.Vector
target=Path(os.environ['BADGE_MECH_DIR']) if 'BADGE_MECH_DIR' in os.environ else Path(__file__).resolve().parent
# The standalone interpreter can attach an offscreen view to save material colours with the native assembly.
if not App.GuiUp and os.environ.get('BADGE_COLOR_EXPORT')=='1':
 import FreeCADGui as Gui
 Gui.showMainWindow()
 Gui.getMainWindow().hide()
spec=json.loads((target/'assembly-data.json').read_text())
doc=App.newDocument('HiSpark_CORE')
bodies={}
def v(x,y,z):return V(x-100,146-y,z)
def box(x,y,z,dx,dy,dz):return Part.makeBox(dx,dy,dz,v(x,y+dy,z))
def cyl(x,y,z,r,h):return Part.makeCylinder(r,h,v(x,y,z))
def poly(points,z,h):
 loop=[v(x,y,z) for x,y in points]
 return Part.Face(Part.makePolygon(loop+[loop[0]])).extrude(V(0,0,h))
def cut(s,tools):
 for t in tools:s=s.cut(t)
 return s.removeSplitter()
def capsule(x1,x2,y,z,r,h):
 return box(x1,y-r,z,x2-x1,2*r,h).fuse(cyl(x1,y,z,r,h)).fuse(cyl(x2,y,z,r,h)).removeSplitter()
def group(name):
 return doc.addObject('App::DocumentObjectGroup',name)
shell_group=group('Printed_parts');board_group=group('Board_and_components');display_group=group('Display_and_flex');pack_group=group('Battery_and_hardware')
def body(name,shape,g,color):
 assert shape.isValid() and len(shape.Solids)>=1 and shape.Volume>0,name
 o=doc.addObject('Part::Feature',name);o.Shape=shape;o.Label=name;g.addObject(o);bodies[name]=o
 if o.ViewObject:
  o.ViewObject.ShapeColor=color
  if name=='Rear_cover':o.ViewObject.Transparency=28
 return o
ivory=(0.957,0.941,0.898);smoke=(0.23,0.28,0.29);black=(0.12,0.14,0.15);red=(0.73,0.12,0.10);silver=(0.66,0.69,0.67)
lanyards=spec['lanyards'];screws=spec['screws'];outline=spec['outline']
profile=json.loads((target/spec['profile_file']).read_text())
def master_wire(z):
 curves=[]
 for e in profile['edges']:
  start=v(*e['start'],z);end=v(*e['end'],z)
  curves.append(Part.Arc(start,v(*e['mid'],z),end).toShape() if e['type']=='arc' else Part.makeLine(start,end))
 return Part.Wire(curves)
def profile_solid(z,h,inset=0):
 wire=master_wire(z)
 if inset:
  choices=[wire.makeOffset2D(d) for d in (inset,-inset)]
  wire=min(choices,key=lambda q:abs(Part.Face(q).Area))
 solid=Part.Face(wire).extrude(V(0,0,h))
 if solid.Volume<0:solid.reverse()
 return solid
def face_ring(shape, z):
 return [edge for edge in shape.Edges if abs(edge.BoundBox.ZMin-z)<1e-6 and abs(edge.BoundBox.ZMax-z)<1e-6]

def shell_blank(floor_z,height,inset,corner,roll):
 # Cutaway head exposes the antenna. The three lower faces track the board's bevels.
 vertices=[(96.85,80.80),(178.90,80.80),(178.90,127.70),(162.0,144.60),(113.3,144.60),(96.85,128.15)]
 points=[v(x,y,floor_z) for x,y in vertices]
 wire=Part.makePolygon(points+[points[0]])
 if inset:
  wire=min((wire.makeOffset2D(s) for s in (inset,-inset)),key=lambda shape:Part.Face(shape).Area)
 solid=Part.Face(wire).extrude(V(0,0,height))
 if solid.Volume<0:solid.reverse()
 uprights=[edge for edge in solid.Edges if edge.BoundBox.ZLength>height-.01]
 assert len(uprights)==6
 solid=solid.makeFillet(corner,uprights)
 blank=solid.makeFillet(roll,face_ring(solid,floor_z))
 assert blank.isValid() and len(blank.Solids)==1
 return blank

pcb=cut(profile_solid(-1.6,1.6),[cyl(x,y,-2,spec['lanyard_diameter_mm']/2,3) for x,y in lanyards]+[cyl(x,y,-2,1.15,3) for x,y in screws]+[capsule(132.2,143.8,126.3,-2,2.4,3)])
body('PCB_FR4',pcb,board_group,ivory)
# Thin presentation solids carry the plotted ink and exposed edge copper into the coloured STEP.
# Their display thickness is separate from the functional fit envelopes.
artwork=json.loads((target/'board-art.json').read_text())
for name,loops,colour in [('Front_legend',artwork['front_legend'],black),('Gold_accents',artwork['gold_accents'],(.77,.61,.30))]:
 marks=[]
 for region in loops:
  wires=[]
  for ring in region:
   points=[v(x,y,0) for x,y in ring]
   wires.append(Part.makePolygon(points+[points[0]]))
  face=Part.makeFace(wires,'Part::FaceMakerBullseye')
  marks.append(face.extrude(V(0,0,.012)))
 body(name,Part.makeCompound(marks),board_group,colour)
# Polarized film, glass edge and active area have different perimeters.
body('EPD_glass',box(122.1,85.9,.6,31.8,37.32,1.05),display_group,(.73,.74,.70))
body('EPD_active_27',box(124.5,88.3,1.65,27,27,.008),display_group,(.85,.85,.81))
# A folded but untwisted flex uses two tangent quarter-circles and a 0.31 mm straight.
# y increases towards USB, z decreases through the slot. The 6 mm stiffener stays straight.
z0=.59;ystart=123.22;radius=1.35;lead=1.28;fall=3.01
centres=[(ystart,z0),(ystart+lead,z0)]
for i in range(1,31):
 a=math.pi*i/60
 centres.append((ystart+lead+radius*math.sin(a),z0-radius*(1-math.cos(a))))
y0,zmid=centres[-1];low=zmid-(fall-2*radius);centres.append((y0,low))
for i in range(1,31):
 a=math.pi*i/60
 centres.append((y0+radius*(1-math.cos(a)),low-radius*math.sin(a)))
used=lead+math.pi*radius+fall-2*radius;end=centres[-1][0]+14.3-used;centres.append((end,z0-fall))
def ribbon(points,t,x,width):
 top=[];bot=[]
 for i,(y,z) in enumerate(points):
  a,b=points[max(i-1,0)],points[min(i+1,len(points)-1)];dy,dz=b[0]-a[0],b[1]-a[1];norm=math.hypot(dy,dz)
  top.append(v(x,y-dz/norm*t/2,z+dy/norm*t/2));bot.append(v(x,y+dz/norm*t/2,z-dy/norm*t/2))
 loop=top+bot[::-1];return Part.Face(Part.makePolygon(loop+[loop[0]])).extrude(V(width,0,0))
flex=ribbon(centres,.10,131.75,12.50);body('FPC_24',flex,display_group,(.71,.44,.15))
body('FPC_stiffener',box(131.75,end-6,z0-fall-.25,12.5,6,.20),display_group,(.21,.39,.57))
# Raised border and side support lands. Open the lower rail at the bonded flex.
base=box(120.5,84.3,.12,35,40.6,1.83)
pocket=box(121.8,85.6,.48,32.4,37.92,2)
light=box(123.8,87.6,-.2,28.4,34,3)
throat=box(130.3,122.05,-.1,15.4,4.5,3)
seat=cut(base,[pocket,light,throat])
body('Display_seat',seat,shell_group,black)
bezel=box(120.5,84.3,1.95,35,40.6,.8)
bezel=bezel.makeFillet(1.20,[e for e in bezel.Edges if e.BoundBox.ZLength>.79])
bezel=bezel.makeFillet(.30,face_ring(bezel,2.75))
lid=cut(bezel,[box(124.1,87.9,1.8,27.8,27.8,1.2)])
body('Display_bezel',lid,shell_group,black)
# Rear shell and blind bosses. Screws enter from the front with 4.4 mm of thread engagement.
# The rounded housing has its own inset outline below the exposed radio head.
outer=shell_blank(-10,8.4,0,4.0,2.40)
inner=shell_blank(-8.5,7.15,1.4,2.60,1.0)
cover=outer.cut(inner,1e-5)
assert cover.isValid() and len(cover.Solids)==1
assert not cover.isInside(v(135,101,-5),1e-6,True)
# Reset probe and cable overmold setbacks.
cover=cover.cut(box(131.2,142.2,-4,13.6,4,3))
for x,y in screws:cover=cover.fuse(cyl(x,y,-8.51,2.48,6.91))
for x,y in screws:cover=cover.cut(cyl(x,y,-7.25,.83,6.0))
# Shallow recessed grip bands sit outside the battery pocket and away from the centre contact patch.
for x in (110.4,159.2):
 for y in (106.4,109.0):
  cover=cover.cut(capsule(x,x+7.2,y,-10.15,.60,.45))
# Battery locators stand 2.0 above the inner floor. The lower-right gap is the lead exit.
for x,y,dx,dy in [(113.3,84.3,44.4,1),(113.3,85.3,1,32.9),(156.7,85.3,1,22),(113.3,117.2,33,1)]:
 cover=cover.fuse(box(x,y,-8.52,dx,dy,2.02))
# Relieve the open lip locally over parts that straddle the rear perimeter.
for ref,rec in spec['components'].items():
 if rec['back'] and ref not in ('AE301','C310','C311'):
  x0,y0,x1,y1=rec['bbox'];h=rec['height']
  cover=cover.cut(box(x0-.35,y0-.35,-1.6-h-.35,x1-x0+.7,y1-y0+.7,h+.55))
# Drill after fusing the locators so the probe passage is clear down to the switch.
cover=cover.cut(cyl(157.5,83.5,-10.5,1.45,10))
cover=cover.cut(Part.makeCone(1.90,1.45,.45,v(157.5,83.5,-10)))
cover=cover.removeSplitter();assert len(cover.Solids)==1 and cover.Volume>5000;body('Rear_cover',cover,shell_group,smoke)
battery=box(115,86,-8.25,41,30.5,5.3)
body('Battery_max_envelope',battery,pack_group,(.62,.64,.65))
# Rear-only pin heads/through-leads are included in fit checks for the SAO.
for i,(x,y) in enumerate(screws):
 screw=cyl(x,y,-6,1,6).fuse(cyl(x,y,0,1.9,1.55));body('M2x6_'+str(i+1),screw,pack_group,silver)
guide_shapes=[];buttons=[]
for text,x,y,hue in [('A',163,122,red),('B',158,135,black)]:
 guide=cyl(x,y,.12,5.05,4.03).cut(cyl(x,y,-.1,4.14,3.55)).cut(cyl(x,y,3.44,2.78,1))
 guide_shapes.append(guide);body('Guide_'+text,guide,shell_group,smoke)
 cap=cyl(x,y,2.58,1.50,.9).fuse(cyl(x,y,3.33,2.55,1.18)).fuse(cyl(x,y,4.50,4.0,1.05)).removeSplitter()
 cap=cap.makeFillet(.34,face_ring(cap,5.55))
 if text=='A':
  # A low rounded rib remains recognisable to a fingertip when colour is unavailable.
  origin=v(x-1.35,y,5.34)
  marker=Part.makeCylinder(.55,2.70,origin,V(1,0,0)).fuse(Part.makeSphere(.55,origin)).fuse(Part.makeSphere(.55,v(x+1.35,y,5.34)))
  cap=cap.fuse(marker).removeSplitter()
 else:
  cap=cap.cut(Part.makeSphere(2.50,v(x,y,7.59))).removeSplitter()
 body('Cap_'+text,cap,shell_group,hue);buttons.append(cap)
 ret=cyl(x,y,2.75,3.96,.53).cut(cyl(x,y,2.7,1.53,.7))
 body('Keeper_'+text,ret,shell_group,smoke)
# Alps stem is 3 mm square, total height 5 mm. TPU cap uses a coupon-adjustable socket.
x,y=114.5,135
joy=cyl(x,y,3.25,3.0,1.78).fuse(cyl(x,y,4.9,4.3,1.3))
sock=box(x-1.54,y-1.54,3.13,3.08,3.08,1.91);sock.rotate(v(x,y,0),V(0,0,1),-45)
joy=joy.cut(sock).removeSplitter();body('Joystick_cap',joy,shell_group,black)
# Rectangular package envelopes intentionally include orientation and placement tolerances.
# FP courtyard is conservative for the mounted XY outline. Height assumptions are in the drawing.
envelopes=[];components=spec['components']
for r,rec in components.items():
 if r.startswith('TP') or r in ('AE301','C310','C311'):continue
 x,y=rec['xy'];a=rec['bbox'];z=-1.6-rec['height'] if rec['back'] else 0
 if r=='J401':
  # Keep the rectangular slot free for the stiffener. Housing/outside terminals are checked separately.
  sh=box(a[0],a[1],z,a[2]-a[0],a[3]-a[1],2)
  sh=sh.cut(box(131.49,128.2,-2.80,13.02,7.75,.57))
 elif r=='J501':
  # HRO datum is the locating-peg row. Model the mouth and board contact plane.
  sh=box(x-4.47,y-1.07,0,8.94,7.35,3.26)
  sh=sh.cut(box(x-4.17,y+2.4,.35,8.34,4.1,2.56))
 elif r in ('SW602','SW603'):
  sh=box(x-2.1,y-1.6,0,4.2,3.2,1.4).fuse(cyl(x,y,1.4,.85,1.10))
 elif r=='SW601':
  sh=box(x-3.675,y-3.75,0,7.35,7.5,1.8);sh.rotate(v(x,y,0),V(0,0,1),-45)
  stem=box(x-1.5,y-1.5,1.8,3,3,3.2);stem.rotate(v(x,y,0),V(0,0,1),-45);sh=sh.fuse(stem)
 elif r=='SW301':sh=box(x-2.1,y-1.6,z,4.2,3.2,2.5)
 elif r=='U301':sh=box(x-6,y-6,0,12,12,1.8)
 else:sh=box(a[0],a[1],z,a[2]-a[0],a[3]-a[1],rec['height'])
 envelopes.append((r,sh));body(r,sh,board_group,black if r[0] in 'URQD' else silver)
 if r=='J701':
  pins=Part.makeCompound([box(px-.33,py-.33,-1.85-1.6,.66,.66,1.85) for px in [105.66,108.2] for py in [98,100.54,103.08]])
  body('SAO_tail_allowance',pins,board_group,silver)
# Static CAD interference checks use maximum cell envelope and conservative courtyard extrusions.
tests=[('flex_vs_pcb',flex,pcb),('cell_vs_cover',battery,cover),('flex_vs_cover',flex,cover),('glass_vs_seat',bodies['EPD_glass'].Shape,seat),('glass_vs_bezel',bodies['EPD_glass'].Shape,lid)]
for r,sh in envelopes:
 tests.extend([(r+'_vs_cover',sh,cover),(r+'_vs_cell',sh,battery),(r+'_vs_screen_seat',sh,seat)])
for i,gd in enumerate(guide_shapes):
 tests.append(('guide_vs_cap_'+str(i),gd,buttons[i]))
for name in ['SAO_tail_allowance','FPC_stiffener']:tests.append((name+'_vs_cell',bodies[name].Shape,battery))
tests.extend([('flex_vs_seat',flex,seat),('flex_vs_socket',flex,bodies['J401'].Shape),('stiffener_vs_socket',bodies['FPC_stiffener'].Shape,bodies['J401'].Shape)])
clashes={}
for name,a,b in tests:
 if a.BoundBox.intersect(b.BoundBox):
  volume=a.common(b).Volume
  if volume>1e-4:clashes[name]=round(volume,5)
# Check the working stroke against the guides and the rear reset-tool passage to the plunger.
for index,key in enumerate(('A','B')):
 pressed=buttons[index].copy()
 pressed.translate(V(0,0,-.28))
 vol=pressed.common(guide_shapes[index]).Volume
 if vol>1e-4:clashes['pressed_'+key+'_vs_guide']=round(vol,5)
probe=cyl(157.5,83.5,-10.2,1.0,6.1)
if probe.common(cover).Volume>1e-4:clashes['reset_probe_vs_cover']=round(probe.common(cover).Volume,5)
# The cable boot starts 0.50 mm beyond the connector mouth at full insertion.
# Sweep the conservative vertical centre bounds allowed by the HRO front view.
port_x,peg_y=components['J501']['xy']
mouth=peg_y+6.28
usb_checks={}
for axis in (1.28,1.98):
 boot=box(port_x-6,mouth+.5,axis-3.25,12,8,6.5)
 nose=box(port_x-4.05,mouth,axis-1.2,8.1,.51,2.4)
 for key,fixed in [('pcb',pcb),('rear_cover',cover)]:
  for name,gauge in [('boot',boot),('nose',nose)]:
   label=f'usb_{name}_{key}_{axis}'
   volume=gauge.common(fixed).Volume
   if volume>1e-4:clashes[label]=round(volume,5)
   usb_checks[label]=round(gauge.distToShape(fixed)[0],3)
doc.recompute()
reports={'usb_gauge_min_clearance_mm':usb_checks,'rear_outer_roll_mm':2.40,'rear_shoulder_radius_mm':4.00,'rear_grip_depth_mm':.30,'rear_floor_under_grips_mm':1.20,'button_stroke_checked_mm':.28,'reset_probe_radius_mm':1.00,'checks':len(tests)+len(usb_checks)+3,'clashes_mm3':clashes,'objects':len(bodies),'tail_tip_y':round(end,3),'arc_radius_mm':radius,'rear_inner_height_mm':6.9,'max_cell_thickness_mm':5.3}
(target/'fit-report.json').write_text(json.dumps(reports,indent=2)+'\n')
assert not clashes,clashes
doc.saveAs(str(target/'CORE-assembly.FCStd'))
if bodies["Rear_cover"].ViewObject is not None:
 import ImportGui
 ImportGui.export(list(bodies.values()),str(target/'CORE-assembly.step'))
else:
 Part.export(list(bodies.values()),str(target/'CORE-assembly.step'))
for key,file in [('Rear_cover','rear-cover'),('Display_seat','display-seat'),('Display_bezel','display-bezel'),('Cap_A','action-cap'),('Cap_B','action-cap-b'),('Guide_A','action-guide'),('Keeper_A','action-keeper'),('Joystick_cap','joystick-cap')]:
 t=bodies[key].Shape.copy();bb=t.BoundBox;t.translate(V(-bb.XMin,-bb.YMin,-bb.ZMin))
 mesh=MeshPart.meshFromShape(Shape=t,LinearDeflection=.035,AngularDeflection=.16,Relative=False)
 if not mesh.isSolid():
  verts,faces=mesh.Topology
  for tol in (.0001,.001,.005,.01):
   keys=[tuple(round(v/tol) for v in (pt.x,pt.y,pt.z)) for pt in verts]
   faces2={tuple(sorted((keys[a],keys[b],keys[c]))):(keys[a],keys[b],keys[c]) for a,b,c in faces if len({keys[a],keys[b],keys[c]})==3}
   counts=Counter(tuple(sorted((a,b))) for face in faces2.values() for a,b in zip(face,face[1:]+face[:1]))
   boundary=[(a,b) for (a,b),n in counts.items() if n!=2]
   print('mesh edges',key,tol,len(boundary),[([round(i*tol,3) for i in a],[round(i*tol,3) for i in b]) for a,b in boundary[:3]],flush=True)
   if not boundary:
    mesh=Mesh.Mesh([[V(*[t*tol for t in p]) for p in tri] for tri in faces2.values()]);mesh.harmonizeNormals()
    if mesh.isSolid():break
 assert mesh.isSolid() and len(t.Solids)==1,key
 mesh.write(str(target/(file+'.stl')))
mesh_scene={}
for key,obj in bodies.items():
 vertices,faces=obj.Shape.tessellate(.075)
 mesh_scene[key]=[[[round(p.x,3),round(p.y,3),round(p.z,3)] for p in vertices],list(faces)]
(target/'scene.json').write_text(json.dumps(mesh_scene,separators=(',',':')))
print(reports)
