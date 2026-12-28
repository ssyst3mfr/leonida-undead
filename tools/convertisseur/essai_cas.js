// Cas rates ou tordus : le convertisseur doit repondre clairement, jamais planter. node essai_cas.js
const run = require('./essai.js'), EX = require('./exemple.js'), CARTE = require('./carte.js');
const open = g => { const v = new DataView(g.buffer), n = v.getUint32(12, true); return [JSON.parse(new TextDecoder().decode(g.subarray(20, 20 + n))), g.subarray(20 + n)]; };
const shut = (j, rest) => { let b = new TextEncoder().encode(JSON.stringify(j)); const p = new Uint8Array(Math.ceil(b.length / 4) * 4).fill(32); p.set(b); const o = Buffer.alloc(20 + p.length + rest.length); o.writeUInt32LE(0x46546C67, 0); o.writeUInt32LE(2, 4); o.writeUInt32LE(o.length, 8); o.writeUInt32LE(p.length, 12); o.writeUInt32LE(0x4E4F534A, 16); o.set(p, 20); o.set(rest, 20 + p.length); return o; };
(async () => {
  const base = await EX.make(); let bad = 0;
  const nd = (j, n) => j.nodes.find(x => x.name === n), drop = (j, re) => { j.nodes = j.nodes.map(n => re.test(n.name) ? { name: 'vide', translation: [0, -50, 0] } : n); };
  const all = (j, f) => { const kids = j.nodes.map((_, i) => i); j.nodes.push({ name: 'Groupe', children: kids, ...f }); j.scenes[0].nodes = [j.nodes.length - 1]; };
  const T = [
    ['tel quel', j => {}, null], ['sans depart', j => drop(j, /^START/), 'noStart'], ['sans boite', j => drop(j, /^BOX/), 'noMachine'], ['machine dans le vide', j => { nd(j, 'PERK_1').translation = [200, 0, 0]; }, 'blocked'], ['depart dans le vide', j => { nd(j, 'START').translation = [3, 20, -3]; }, 'startFloor'],
    ['machine a l envers', j => { delete nd(j, 'UPGRADE').rotation; }, null, 'turned'], ['sans spawn', j => drop(j, /^SPAWN/), null, 'spawnAuto'], ['sans lampe ni arme ni porte', j => { drop(j, /^(Light|GUN|DOOR)/); }, null, 'lampAuto'],
    ['map loin du centre', j => all(j, { translation: [300, 80, -200] }), null, 'moved'], ['en miroir', j => all(j, { scale: [-1, 1, 1] }), null], ['trop petite', j => all(j, { scale: [.01, .01, .01] }), 'tiny'], ['tournee de 90', j => all(j, { rotation: [0, .7071068, 0, .7071068] }), null], ['charniere au milieu', j => { const d = nd(j, 'DOOR_01_750'), a = j.accessors[j.meshes[d.mesh].primitives[0].attributes.POSITION]; d.translation[0] += .8; const v = j.bufferViews[a.bufferView]; j._shift = [v.byteOffset, a.count, -.8]; a.min[0] -= .8; a.max[0] -= .8; }, null, 'hinge'],
    ['17 portes', j => { for (let i = 4; i < 19; i++) j.scenes[0].nodes.push(j.nodes.push({ ...nd(j, 'DOOR_01_750'), name: 'DOOR_' + i }) - 1); }, 'gates'], ['draco', j => { j.extensionsRequired = ['KHR_draco_mesh_compression']; }, 'draco'], ['boite en cube', j => { nd(j, 'BOX').mesh = 0; }, 'markMesh'], ['noms Blender .001', j => { nd(j, 'START').name = 'START.001'; nd(j, 'DOOR_02_1000').name = 'DOOR_02_1000.003'; }, null], ['minuscules', j => { for (const n of j.nodes) n.name = n.name.toLowerCase(); }, null],
    ['matiere verre, decoupe, repetee', j => { j.materials[2].alphaMode = 'BLEND'; j.materials[3].alphaMode = 'MASK'; j.materials[0].pbrMetallicRoughness.baseColorTexture.extensions = { KHR_texture_transform: { scale: [3, 3], offset: [.2, .1], rotation: .5 } }; j.materials[1].normalTexture = { index: 1 }; j.materials[1].pbrMetallicRoughness.metallicRoughnessTexture = { index: 3 }; }, null]
  ];
  await Promise.all(T.map(async ([name, f, want, log]) => {
    const [j, rest] = open(base), r2 = new Uint8Array(rest); f(j); if (j._shift) { const [o, n, d] = j._shift, v = new DataView(r2.buffer, r2.byteOffset); for (let i = 0; i < n; i++) v.setFloat32(8 + o + i * 12, v.getFloat32(8 + o + i * 12, true) + d, true); delete j._shift; } let got = null, x = null; try { x = await run(shut(j, r2), null); } catch (e) { got = e instanceof CARTE.Fault ? e.code : e.stack; }
    const ok = got === want && (!log || x.logs.some(l => l[0] === log)); bad += !ok; console.log(ok ? 'ok   ' : 'ECHEC', name, got || `${x.r.rooms} salles, ${x.r.gates} portes, ${x.r.exits} apparitions`, x ? x.logs.map(l => l[0]).join(' ') : '');
    if (x && /miroir|tourn|loin|charniere|verre/.test(name)) { const d = process.env.SORTIE; if (d) require('fs').writeFileSync(`${d}/cas_${name.split(' ').pop()}.dat`, x.files['essai.dat']); }
  }));
  for (const cut of [0, 10, 5000, base.length - 9]) try { await run(Buffer.from(base.subarray(0, cut)), null); console.log('ECHEC coupe', cut); bad++; } catch (e) { const ok = e instanceof CARTE.Fault; bad += !ok; console.log(ok ? 'ok   ' : 'ECHEC', 'coupe', cut, e.code || e.message); }
  console.log(bad ? bad + ' echecs' : 'OK'); process.exit(bad ? 1 : 0);
})();
