# Boite mystere 3D, a lancer dans Blender. Voir README.md.
import bpy, math
sc=bpy.data.scenes['BoiteMystere']; bpy.context.window.scene=sc
bois=bpy.data.materials['boite_bois']; t=bois.node_tree
# peinture : seulement la face avant (y < -0.385) de la caisse ; le couvercle a sa matiere sans marque
lid=bpy.data.materials.get('boite_couvercle')
if lid: bpy.data.materials.remove(lid)
lid=bois.copy(); lid.name='boite_couvercle'
for n in lid.node_tree.nodes:
    if n.type=='TEX_IMAGE':
        for l in list(n.outputs[0].links): s=l.to_socket; lid.node_tree.links.remove(l); s.default_value=0
sc.objects['couvercle'].data.materials[0]=lid
so=next(n for n in t.nodes if n.type=='SEPXYZ' and any(l.to_node.type=='MATH' and l.to_node.operation=='SUBTRACT' for l in n.outputs[2].links))
for n in [n for n in t.nodes if n.type=='TEX_IMAGE']:
    l=n.outputs[0].links[0]; dst=l.to_socket; m=t.nodes.new('ShaderNodeMath'); m.operation='MULTIPLY'; c=t.nodes.new('ShaderNodeMath'); c.operation='LESS_THAN'; c.inputs[1].default_value=-.385
    t.links.new(so.outputs[1],c.inputs[0]); t.links.new(n.outputs[0],m.inputs[0]); t.links.new(c.outputs[0],m.inputs[1]); t.links.new(m.outputs[0],dst)
for nm in('caisse','couvercle'):
    o=sc.objects[nm]; o.rotation_euler=(0,0,0)
    for q in sc.objects: q.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o
    for u in list(o.data.uv_layers): o.data.uv_layers.remove(u)
    o.data.uv_layers.new(name='UV'); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(60),island_margin=.0015,area_weight=.2,correct_aspect=True); bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(margin=.0015,rotate=True); bpy.ops.object.mode_set(mode='OBJECT')
    uv=o.data.uv_layers['UV'].data; sx=[c for d in uv for c in d.uv]
    a=sum(abs(sum(uv[p.loop_indices[i]].uv.cross(uv[p.loop_indices[(i+1)%len(p.loop_indices)]].uv) for i in range(len(p.loop_indices))))/2 for p in o.data.polygons)
    print(nm,'uv',round(min(sx),3),round(max(sx),3),'remplissage',round(a,2))
