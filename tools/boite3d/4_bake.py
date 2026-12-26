# Boite mystere 3D, a lancer dans Blender. Voir README.md.
import os
ROOT=os.environ.get('UNDEAD_ROOT','C:/jeu/mods-src/zombie-mode-vh').rstrip('/')
import bpy, os
sc=bpy.data.scenes['BoiteMystere']; O=ROOT+'/assets/boite3d/'
nm,kind,size=os.environ.get('X','').split(',') if os.environ.get('X') else ('caisse','couleur','2048')
size=int(size); o=sc.objects[nm]
for q in sc.objects: q.select_set(q is o)
bpy.context.view_layer.objects.active=o
img=bpy.data.images.new(nm+'_'+kind,size,size,alpha=False,float_buffer=False); img.colorspace_settings.name='sRGB' if kind=='couleur' else 'Non-Color'
tmp=[]; undo=[]
for m in o.data.materials:
    t=m.node_tree; n=t.nodes.new('ShaderNodeTexImage'); n.image=img; t.nodes.active=n; tmp.append((t,n))
    p=next(q for q in t.nodes if q.type=='BSDF_PRINCIPLED'); out=next(q for q in t.nodes if q.type=='OUTPUT_MATERIAL')
    if kind in('couleur','metal','rugosite'):    # valeur brute en emission
        s=p.inputs[{'couleur':'Base Color','metal':'Metallic','rugosite':'Roughness'}[kind]]; e=t.nodes.new('ShaderNodeEmission')
        if s.is_linked: t.links.new(s.links[0].from_socket,e.inputs[0])
        else: v=s.default_value; e.inputs[0].default_value=tuple(v) if hasattr(v,'__len__') else (v,v,v,1)
        t.links.new(e.outputs[0],out.inputs[0]); undo.append((t,e,p,out))
hid=sc.objects['sol']; hid.hide_render=True; oth=[q for q in sc.objects if q.type=='MESH' and q is not o]
for q in oth: q.hide_render=True
sc.cycles.samples=24 if kind=='couleur' else 12; sc.render.bake.margin=6
try: bpy.ops.object.bake(type='AO' if kind=='ao' else 'NORMAL' if kind=='normale' else 'EMIT',use_clear=True)
finally:
    for t,e,p,out in undo: t.links.new(p.outputs[0],out.inputs[0]); t.nodes.remove(e)
    for t,n in tmp: t.nodes.remove(n)
    for q in oth: q.hide_render=False
img.filepath_raw=O+img.name+'.png'; img.file_format='PNG'; img.save(); print(img.name,'ok')
