# Boite mystere 3D, a lancer dans Blender. Voir README.md.
import os
ROOT=os.environ.get('UNDEAD_ROOT','C:/jeu/mods-src/zombie-mode-vh').rstrip('/')
import bpy, struct, os
sc=bpy.data.scenes['BoiteMystere']; O=ROOT+'/assets/boite3d/'
for nm in('caisse','couvercle'):
    o=sc.objects[nm]; o.rotation_euler=(0,0,0); me=o.data; me.calc_loop_triangles(); uv=me.uv_layers['UV'].data; cn=me.corner_normals
    groups={}
    for t in me.loop_triangles:
        glow=me.materials[t.material_index].name=='boite_lueur'; g=groups.setdefault(int(glow),({},[],[]))
        for li in t.loops:
            v=me.vertices[me.loops[li].vertex_index].co; n=cn[li].vector; u=uv[li].uv
            k=(*[round(x,5) for x in v],*[round(x,3) for x in n],round(u[0],5),round(1-u[1],5))
            if k not in g[0]: g[0][k]=len(g[1]); g[1].append(k)
            g[2].append(g[0][k])
    with open(O+nm+'.mesh','wb') as f:
        f.write(struct.pack('<I',len(groups)))
        for gl,(_,vs,ix) in sorted(groups.items()):
            f.write(struct.pack('<III',gl,len(vs),len(ix)))
            for v in vs: f.write(struct.pack('<8f',*v))
            f.write(struct.pack('<%dI'%len(ix),*ix))
            print(nm,'lueur' if gl else 'mat',len(vs),'sommets',len(ix)//3,'triangles')
bpy.data.libraries.write(O+'boite_mystere.blend',{sc},fake_user=True,compress=True)
