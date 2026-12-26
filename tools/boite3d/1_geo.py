# Boite mystere 3D, a lancer dans Blender. Voir README.md.
import bpy, bmesh, math, random
from mathutils import Matrix, Vector, Euler
random.seed(11)
sc = bpy.data.scenes.get('BoiteMystere')
if sc: 
    for o in list(sc.objects): bpy.data.objects.remove(o, do_unlink=True)
else: sc = bpy.data.scenes.new('BoiteMystere')
bpy.context.window.scene = sc
sc.unit_settings.system='METRIC'
W,D,H,T = 1.70,0.80,0.60,0.045     # largeur (X), profondeur (Y), hauteur caisse, epaisseur ; devant = -Y
def mat(n):
    m=bpy.data.materials.get(n) or bpy.data.materials.new(n); return m
WOOD,DARK,METAL,GLOW=[mat('boite_'+n) for n in('bois','interieur','metal','lueur')]
class Part:
    def __init__(s): s.bm=bmesh.new(); s.id=s.bm.faces.layers.float.new('planche') if False else None; s.n=0
    def box(s,c,size,mi,bev=.006,rot=(0,0,0),jit=0,seg=2):
        b=bmesh.new(); bmesh.ops.create_cube(b,size=1)
        for v in b.verts:
            v.co=Vector((v.co.x*size[0],v.co.y*size[1],v.co.z*size[2]))
            if jit: v.co+=Vector([random.uniform(-jit,jit) for _ in range(3)])
        if bev: bmesh.ops.bevel(b,geom=list(b.edges),offset=bev,segments=seg,affect='EDGES',profile=.6)
        s.add(b,c,rot,mi)
    def cyl(s,c,r1,r2,h,mi,rot=(0,0,0),seg=10):
        b=bmesh.new(); bmesh.ops.create_cone(b,cap_ends=True,segments=seg,radius1=r1,radius2=r2,depth=h); s.add(b,c,rot,mi)
    def rivet(s,c,axis,r=.013):
        b=bmesh.new(); bmesh.ops.create_uvsphere(b,u_segments=8,v_segments=6,radius=r)
        bmesh.ops.delete(b,geom=[v for v in b.verts if v.co.z<-r*.35],context='VERTS')
        for v in b.verts: v.co.z*=.65
        s.add(b,c,Vector((0,0,1)).rotation_difference(Vector(axis)).to_euler(),2)
    def ring(s,c,R,r,mi,rot,a0=0,a1=math.tau,n=14,m=7):
        b=bmesh.new(); rows=[]
        for i in range(n+1):
            a=a0+(a1-a0)*i/n; rows.append([b.verts.new(((R+r*math.cos(t))*math.cos(a),(R+r*math.cos(t))*math.sin(a),r*math.sin(t))) for t in[math.tau*j/m for j in range(m)]])
        for i in range(n):
            for j in range(m): b.faces.new((rows[i][j],rows[i+1][j],rows[i+1][(j+1)%m],rows[i][(j+1)%m]))
        s.add(b,c,rot,mi)
    def add(s,b,c,rot,mi):
        M=Matrix.Translation(c)@Euler(rot).to_matrix().to_4x4(); b.transform(M)
        bmesh.ops.recalc_face_normals(b,faces=b.faces)
        col=b.verts.layers.float_color.new('Teinte'); k=random.random(); q=random.random()
        for v in b.verts: v[col]=(k,q,0,1)
        for f in b.faces: f.material_index=mi; f.smooth=True
        me=bpy.data.meshes.new('t'); b.to_mesh(me); b.free(); s.bm.from_mesh(me); bpy.data.meshes.remove(me)
    def done(s,name):
        me=bpy.data.meshes.new(name); s.bm.to_mesh(me); s.bm.free()
        for m in(WOOD,DARK,METAL,GLOW): me.materials.append(m)
        o=bpy.data.objects.new(name,me); sc.collection.objects.link(o); return o
# ------------------------------------------------------------- caisse
C=Part(); N=4; ph=(H-.03)/N
for i in range(N):
    z=.03+ph*(i+.5); g=.007
    for y in(-1,1): C.box((random.uniform(-.004,.004),y*(D/2-T/2),z),(W-.01,T,ph-g),0,.007,(0,random.uniform(-.004,.004),0),.0025)
    for x in(-1,1): C.box((x*(W/2-T/2),0,z),(T,D-2*T-.004,ph-g),0,.007,(random.uniform(-.004,.004),0,0),.0025)
C.box((0,0,.045),(W-.06,D-.06,.03),1,.003)
for i in(-1,0,1): C.box((i*(W/2-.18),0,.018),(.12,D-.04,.036),0,.006)         # patins
C.box((0,0,.30),(W-2*T-.004,D-2*T-.004,.012),3,0)                                # fond lumineux
for x in(-1,1):                                                                  # cerclages
    X=x*.50
    for y in(-1,1):
        C.box((X,y*(D/2+.004),H/2+.012),(.066,.010,H-.012),2,.0025)
        for z in(.09,.22,.36,.50): C.rivet((X+.018*(1 if z in(.09,.36) else -1),y*(D/2+.009),z),(0,y,0))
    C.box((X,-(D/2-T/2)+.001,H+.001),(.066,T+.018,.008),2,.002); C.box((X,(D/2-T/2)-.001,H+.001),(.066,T+.018,.008),2,.002)
for x in(-1,1):                                                                  # cornieres et coins
    for y in(-1,1):
        C.box((x*(W/2-.034),y*(D/2+.004),H/2+.008),(.080,.010,H-.004),2,.0025)
        C.box((x*(W/2+.004),y*(D/2-.034),H/2+.008),(.010,.080,H-.004),2,.0025)
        for z in(.07,.21,.35,.49,.575):
            C.rivet((x*(W/2-.038),y*(D/2+.009),z),(0,y,0)); C.rivet((x*(W/2+.009),y*(D/2-.038),z),(x,0,0))
        C.box((x*(W/2-.05),y*(D/2-.05),.006),(.115,.115,.014),2,.003)
for x in(-1,1):                                                                  # poignees
    C.box((x*(W/2+.006),0,.40),(.012,.24,.10),2,.003)
    for y in(-.085,.085): C.box((x*(W/2+.026),y,.405),(.036,.028,.036),2,.005); C.rivet((x*(W/2+.012),y*1.22,.44),(x,0,0),.010); C.rivet((x*(W/2+.012),y*1.22,.365),(x,0,0),.010)
    C.ring((x*(W/2+.034),0,.40),.082,.011,2,(math.pi/2,0,math.pi/2),math.pi,math.tau,12,8)
C.box((0,-(D/2+.006),.50),(.17,.014,.15),2,.004)                                 # plaque de serrure
C.box((0,-(D/2+.024),.525),(.055,.030,.030),2,.005); C.cyl((0,-(D/2+.014),.468),.013,.013,.008,1,(math.pi/2,0,0),12); C.box((0,-(D/2+.014),.450),(.010,.008,.034),1,.001)
for x in(-.066,.066):
    for z in(.444,.556): C.rivet((x,-(D/2+.012),z),(0,-1,0),.010)
for x in(-.50,.50): C.cyl((x,D/2+.018,H+.012),.016,.016,.15,2,(0,math.pi/2,0),12); C.box((x,D/2+.012,H-.07),(.10,.012,.13),2,.003)
caisse=C.done('caisse')
# ------------------------------------------------------------- couvercle : origine sur la charniere (0, D/2+.018, H+.012)
L=Part(); A=5; hy=D/2+.018; hz=H+.012; R=.0
def arc(i,n,extra=0):   # couvercle bombe : profil en arc
    t=(i+.5)/n; a=math.radians(38)*(2*t-1); r=(D/2+.012)/math.sin(math.radians(38)); return (-(r+extra)*math.sin(a), (r+extra)*math.cos(a)-r*math.cos(math.radians(38)), a)
n=6; r=(D/2+.012)/math.sin(math.radians(38)); pw=2*r*math.sin(math.radians(38)/n)
base=.055
for i in range(n):
    y,z,a=arc(i,n); L.box((random.uniform(-.004,.004),y-hy,z+base-.016),(W+.012,pw-.006,.034),0,.006,(a,0,0),.002)
for y in(-1,1): L.box((0,y*(D/2-.012)-hy,base/2-.004),(W+.010,.034,base+.012),0,.006,jit=.0015)
for x in(-1,1):                                                                  # joues en arc
    b=bmesh.new(); prof=[(-(D/2-.012),-.006),(D/2-.012,-.006)]+[(-(r-.030)*math.sin(math.radians(38)*(2*k/12-1))*1.0,(r-.030)*math.cos(math.radians(38)*(2*k/12-1))-r*math.cos(math.radians(38))+base) for k in range(13)]
    prof=[prof[0],prof[1]]+sorted(prof[2:],key=lambda p:-p[0])
    f=[[b.verts.new((s*.018,p[0],p[1])) for p in prof] for s in(-1,1)]
    b.faces.new(f[0]); b.faces.new(f[1][::-1])
    for k in range(len(prof)): q=(k+1)%len(prof); b.faces.new((f[0][k],f[1][k],f[1][q],f[0][q]))
    L.add(b,(x*(W/2-.018),-hy,0),(0,0,0),0)
for x in(-.50,.50,-(W/2-.03),W/2-.03):                                           # cerclages bombes
    for i in range(12):
        y,z,a=arc(i,12,.008); L.box((x,y-hy,z+base+.001),(.066,2*(r+.008)*math.sin(math.radians(38)/12)+.003,.009),2,.0015,(a,0,0),seg=1)
        if i%3==1:
            y,z,a=arc(i,12,.013); L.rivet((x+(.016 if i%2 else -.016),y-hy,z+base+.001),(0,-math.sin(a),math.cos(a)))
    for y in(-1,1): L.box((x,y*(D/2+.010)-hy,base/2+.002),(.066,.010,base+.018),2,.002)
L.box((0,-(D/2+.012)-hy,.012),(.075,.012,.105),2,.003); L.box((0,-(D/2+.020)-hy,-.045),(.050,.014,.05),2,.004); L.rivet((0,-(D/2+.018)-hy,.036),(0,-1,0),.011)
for x in(-.50,.50): L.cyl((x+.0,0,0),.0165,.0165,.05,2,(0,math.pi/2,0),12)
couv=L.done('couvercle'); couv.location=(0,hy,hz)
for o in(caisse,couv):
    bpy.context.view_layer.objects.active=o; m=o.modifiers.new('n','WEIGHTED_NORMAL'); m.keep_sharp=True
    o.data.set_sharp_from_angle(angle=math.radians(40))
print({o.name:(len(o.data.polygons),sum(len(p.vertices)-2 for p in o.data.polygons),tuple(round(v,3) for v in o.dimensions)) for o in(caisse,couv)},'charniere',hy,hz)
