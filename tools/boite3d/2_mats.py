# Boite mystere 3D, a lancer dans Blender. Voir README.md.
import os
ROOT=os.environ.get('UNDEAD_ROOT','C:/jeu/mods-src/zombie-mode-vh').rstrip('/')
import bpy, math
from mathutils import Vector
sc=bpy.data.scenes['BoiteMystere']; bpy.context.window.scene=sc
stencil=bpy.data.images.get('marque.png') or bpy.data.images.load(ROOT+'/assets/boite3d/marque.png'); stencil.colorspace_settings.name='Non-Color'
class G:
    def __init__(s,m):
        m.use_nodes=True; s.t=m.node_tree; s.t.nodes.clear()
    def n(s,ty,**k):
        x=s.t.nodes.new(ty)
        for a,b in k.items(): setattr(x,a,b)
        return x
    def l(s,a,b): s.t.links.new(a,b)
    def math(s,op,a,b=None,c=None):
        x=s.n('ShaderNodeMath',operation=op,use_clamp=op in('MULTIPLY_ADD',))
        for i,v in enumerate((a,b,c)):
            if v is None: continue
            if hasattr(v,'links') or hasattr(v,'is_linked'): s.l(v,x.inputs[i])
            else: x.inputs[i].default_value=v
        return x.outputs[0]
    def ramp(s,f,stops):
        x=s.n('ShaderNodeValToRGB'); e=x.color_ramp.elements
        while len(e)<len(stops): e.new(.5)
        for q,(p,c) in zip(e,stops): q.position=p; q.color=(*c,1) if len(c)==3 else c
        s.l(f,x.inputs[0]); return x.outputs[0]
    def mix(s,f,a,b,bt='MIX'):
        x=s.n('ShaderNodeMix',data_type='RGBA',blend_type=bt)
        for i,v in((0,f),(6,a),(7,b)):
            if hasattr(v,'is_linked'): s.l(v,x.inputs[i])
            else: x.inputs[i].default_value=v if i==0 else (*v,1)
        return x.outputs[2]
    def noise(s,vec,sc_,d=6,r=.6,dist=0):
        x=s.n('ShaderNodeTexNoise'); x.inputs['Scale'].default_value=sc_; x.inputs['Detail'].default_value=d; x.inputs['Roughness'].default_value=r; x.inputs['Distortion'].default_value=dist
        if vec: s.l(vec,x.inputs['Vector'])
        return x.outputs[0]
def finish(g,col,rough,metal,h,emi=None,dist=.004):
    p=g.n('ShaderNodeBsdfPrincipled'); g.l(col,p.inputs['Base Color'])
    if hasattr(rough,'is_linked'): g.l(rough,p.inputs['Roughness'])
    else: p.inputs['Roughness'].default_value=rough
    if hasattr(metal,'is_linked'): g.l(metal,p.inputs['Metallic'])
    else: p.inputs['Metallic'].default_value=metal
    if h is not None:
        b=g.n('ShaderNodeBump'); b.inputs['Strength'].default_value=.75; b.inputs['Distance'].default_value=dist; g.l(h,b.inputs['Height']); g.l(b.outputs[0],p.inputs['Normal'])
    if emi: g.l(emi,p.inputs['Emission Color']); p.inputs['Emission Strength'].default_value=4
    o=g.n('ShaderNodeOutputMaterial'); g.l(p.outputs[0],o.inputs[0])
def edge(g):   # aretes usees et creux sales
    ge=g.n('ShaderNodeNewGeometry'); bv=g.n('ShaderNodeBevel',samples=8); bv.inputs[0].default_value=.012
    d=g.n('ShaderNodeVectorMath',operation='DOT_PRODUCT'); g.l(bv.outputs[0],d.inputs[0]); g.l(ge.outputs['Normal'],d.inputs[1])
    ao=g.n('ShaderNodeAmbientOcclusion',samples=16); ao.inputs['Distance'].default_value=.10
    return g.ramp(g.math('SUBTRACT',1,d.outputs['Value']),[(0,(0,0,0)),(.12,(1,1,1))]),ao.outputs['AO']
def wood(name,dark,stencils):
    g=G(bpy.data.materials[name]); tc=g.n('ShaderNodeTexCoord').outputs['Object']; at=g.n('ShaderNodeAttribute',attribute_name='Teinte'); sp=g.n('ShaderNodeSeparateColor'); g.l(at.outputs[0],sp.inputs[0])
    k,q=sp.outputs[0],sp.outputs[1]
    ge=g.n('ShaderNodeNewGeometry'); sn=g.n('ShaderNodeSeparateXYZ'); g.l(ge.outputs['Normal'],sn.inputs[0])
    off=g.n('ShaderNodeCombineXYZ'); g.l(g.math('MULTIPLY',k,37),off.inputs[0]); g.l(g.math('MULTIPLY',q,53),off.inputs[1]); g.l(g.math('MULTIPLY',k,71),off.inputs[2])
    add=g.n('ShaderNodeVectorMath',operation='ADD'); g.l(tc,add.inputs[0]); g.l(off.outputs[0],add.inputs[1])
    def grain(sx,sy,sz):
        m=g.n('ShaderNodeVectorMath',operation='MULTIPLY'); g.l(add.outputs[0],m.inputs[0]); m.inputs[1].default_value=(sx,sy,sz); return m.outputs[0]
    side=g.math('GREATER_THAN',g.math('ABSOLUTE',sn.outputs[0]),.7)
    def dirn(a,b):  # fil du bois en X, ou en Y sur les cotes
        x=g.n('ShaderNodeMix',data_type='VECTOR'); g.l(side,x.inputs[0]); g.l(a,x.inputs[4]); g.l(b,x.inputs[5]); return x.outputs[1]
    big=g.noise(dirn(grain(1.6,22,22),grain(22,1.6,22)),1,5,.6,1.2); fine=g.noise(dirn(grain(5,150,150),grain(150,5,150)),1,4,.7)
    crack=g.ramp(g.noise(dirn(grain(1.1,34,34),grain(34,1.1,34)),1,2,.5,.6),[(.30,(1,1,1)),(.345,(0,0,0))]); grime=g.noise(tc,3.2,6,.65)
    c=g.ramp(big,[(.28,(.030,.017,.010)),(.50,(.088,.050,.027)),(.72,(.165,.104,.060))]); c=g.mix(.45,c,g.ramp(fine,[(.3,(.25,.25,.25)),(.7,(1,1,1))]),'MULTIPLY')
    c=g.mix(g.math('MULTIPLY',k,.55),c,(.075,.066,.058)); wear,ao=edge(g)
    c=g.mix(g.math('MULTIPLY',wear,.55),c,(.27,.19,.12)); c=g.mix(crack,c,(.006,.004,.003))
    mask=None
    if stencils:
        so=g.n('ShaderNodeSeparateXYZ'); g.l(tc,so.inputs[0])
        for (ax,cx,cz,s_,sgn) in stencils:
            cb=g.n('ShaderNodeCombineXYZ'); u=so.outputs[0 if ax=='y' else 1]
            g.l(g.math('ADD',g.math('MULTIPLY',g.math('SUBTRACT',u,cx),1/s_*(1 if ax=='y' else sgn)),.5),cb.inputs[0]); g.l(g.math('ADD',g.math('MULTIPLY',g.math('SUBTRACT',so.outputs[2],cz),1/s_),.5),cb.inputs[1])
            im=g.n('ShaderNodeTexImage',image=stencil,extension='CLIP'); g.l(cb.outputs[0],im.inputs[0])
            nn=sn.outputs[1] if ax=='y' else sn.outputs[0]
            f=g.math('MULTIPLY',im.outputs[0],g.math('GREATER_THAN',g.math('MULTIPLY',nn,-1 if ax=='y' else sgn),.6)); mask=f if mask is None else g.math('MAXIMUM',mask,f)
        mask=g.math('MULTIPLY',mask,g.math('SUBTRACT',1,g.math('MULTIPLY',wear,.7)))
        c=g.mix(g.math('MULTIPLY',mask,.86),c,(.50,.46,.38))
    c=g.mix(g.ramp(ao,[(.25,(.85,.85,.85)),(.9,(0,0,0))]),c,(.010,.008,.006)); c=g.mix(g.math('MULTIPLY',g.ramp(grime,[(.45,(0,0,0)),(.7,(1,1,1))]),.45),c,(.020,.015,.011))
    if dark: c=g.mix(.45,c,(.008,.005,.004))
    h=g.math('SUBTRACT',g.math('ADD',g.math('MULTIPLY',big,.7),g.math('MULTIPLY',fine,.45)),g.math('MULTIPLY',crack,1.0))
    finish(g,c,g.math('ADD',.66,g.math('MULTIPLY',fine,.25)),0.0,h)
wood('boite_bois',False,[('y',-.245,.30,.40,1),('y',.245,.30,.40,1)]); wood('boite_interieur',True,None)
g=G(bpy.data.materials['boite_metal']); tc=g.n('ShaderNodeTexCoord').outputs['Object']; a=g.noise(tc,7,8,.7,.4); b=g.noise(tc,60,5,.7); w,ao=edge(g)
r=g.ramp(g.math('ADD',g.math('MULTIPLY',a,.8),g.math('MULTIPLY',b,.2)),[(.44,(0,0,0)),(.58,(1,1,1))]); steel=g.mix(b,(.045,.047,.052),(.105,.105,.11)); rust=g.ramp(b,[(.3,(.070,.022,.009)),(.55,(.19,.062,.020)),(.75,(.30,.125,.045))])
c=g.mix(r,steel,rust); c=g.mix(g.math('MULTIPLY',w,.6),c,(.36,.34,.32)); c=g.mix(g.ramp(ao,[(.3,(.8,.8,.8)),(.9,(0,0,0))]),c,(.012,.008,.006))
finish(g,c,g.math('ADD',.40,g.math('MULTIPLY',r,.42)),g.math('SUBTRACT',.9,g.math('MULTIPLY',r,.8)),g.math('ADD',g.math('MULTIPLY',b,.5),g.math('MULTIPLY',r,.5)),dist=.0025)
g=G(bpy.data.materials['boite_lueur']); tc=g.n('ShaderNodeTexCoord').outputs['Object']; n=g.noise(tc,3.5,6,.6,1.5); c=g.ramp(n,[(.30,(.02,.10,.30)),(.50,(.06,.42,.85)),(.68,(.65,.93,1))]); finish(g,c,.5,0.0,None,c)
# apercu : camera, lune, sol
cam=sc.objects.get('cam') or bpy.data.objects.new('cam',bpy.data.cameras.new('cam')); 
if cam.name not in sc.objects: sc.collection.objects.link(cam)
cam.location=(-1.75,-2.65,1.55); cam.rotation_euler=(Vector((0,.05,.42))-cam.location).to_track_quat('-Z','Y').to_euler(); cam.data.lens=42; sc.camera=cam
for n_,ty,loc,en,co,sz in(('cle','AREA',(-2.2,-2.6,3),170,(1,.93,.82),1.5),('contre','AREA',(2.6,2.2,2.2),130,(.55,.7,1),1.5)):
    o=sc.objects.get(n_) or bpy.data.objects.new(n_,bpy.data.lights.new(n_,ty))
    if o.name not in sc.objects: sc.collection.objects.link(o)
    o.location=loc; o.data.energy=en; o.data.color=co; o.data.size=sz; o.rotation_euler=(Vector((0,0,.4))-Vector(loc)).to_track_quat('-Z','Y').to_euler()
if sc.objects.get('sol'): bpy.data.objects.remove(sc.objects['sol'],do_unlink=True)
if True:
    me=bpy.data.meshes.new('sol'); me.from_pydata([(-6,-6,0),(6,-6,0),(6,6,0),(-6,6,0)],[],[(0,1,2,3)]); s=bpy.data.objects.new('sol',me); sc.collection.objects.link(s); m=bpy.data.materials.new('sol'); m.use_nodes=True; next(q for q in m.node_tree.nodes if q.type=='BSDF_PRINCIPLED').inputs[0].default_value=(.06,.06,.065,1); me.materials.append(m)
sc.world=sc.world or bpy.data.worlds.new('nuit'); sc.world.use_nodes=True; next(q for q in sc.world.node_tree.nodes if q.type=='BACKGROUND').inputs[0].default_value=(.02,.025,.04,1)
sc.render.engine='CYCLES'; sc.cycles.samples=40; sc.cycles.use_denoising=True
pr=bpy.context.preferences.addons['cycles'].preferences
for t in('OPTIX','CUDA','HIP','NONE'):
    try: pr.compute_device_type=t; break
    except: pass
pr.get_devices(); 
for d in pr.devices: d.use=True
sc.cycles.device='GPU' if pr.compute_device_type!='NONE' else 'CPU'
sc.render.resolution_x,sc.render.resolution_y=1000,720; sc.view_settings.view_transform='AgX'
D=ROOT+'/build/'
c=sc.objects['couvercle']
for nm,a in(('ferme',0),('ouvert',-100)):
    c.rotation_euler=(math.radians(a),0,0); sc.render.filepath=D+nm+'.png'; bpy.ops.render.render(write_still=True,scene=sc.name)
print('ok',pr.compute_device_type)
