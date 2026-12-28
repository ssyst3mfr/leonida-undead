using OpenSix.Core.Formats.Gta6; using OpenSix.Core.Formats.Gta6.Port; using OpenSix.Core.Formats.Gtav; using OpenSix.Core.Hashing; using OpenSix.Core.Imaging;
using System.Globalization;
// Morceaux des cartes construites par le mod : un dossier par morceau (tools/carte3d/1_pieces.py) -> undead_map_<nom>.zdr.
static class Carte
{
    public static void Make(string root, string outDir, Gta6ObjectDonors donors)
    {
        const byte Concrete = 1; // matiere de collision
        foreach (var dir in Directory.GetDirectories(root))
        {
            string name = "undead_map_" + Path.GetFileName(dir);
            var blocks = File.ReadAllLines(Path.Combine(dir, "bloc.txt")).Where(l => l.Length > 0).Select(l =>
            {
                var b = l.Split(' ').Select(x => float.Parse(x, CultureInfo.InvariantCulture)).ToArray();
                return CollisionBound.Block(new(b[0], b[1], b[2]), new(b[3], b[4], b[5]), Concrete);
            }).ToArray();
            using var r = new BinaryReader(File.OpenRead(Path.Combine(dir, "piece.mesh")));
            int nv = r.ReadInt32(), ni = r.ReadInt32();
            var v = r.ReadBytes(nv * 32);
            var idx = new ushort[ni]; for (int i = 0; i < ni; i++) idx[i] = checked((ushort)r.ReadUInt32());
            Texture Load(string f, string id, TextureFormat t) => Boite.Image(Path.Combine(dir, f + ".bgra"), id, t);
            var tex = new Dictionary<string, Texture>
            {
                [name + "_c"] = Load("couleur", name + "_c", TextureFormat.DXT1),
                [name + "_n"] = Load("relief", name + "_n", TextureFormat.A8R8G8B8),
                [name + "_brut"] = Load("surface", name + "_brut", TextureFormat.A8R8G8B8),
            };
            var d = new Drawable { Name = name, LodDistances = [9998, 9998, 9998, 9998] };
            var s = new DrawableShader { NameHash = GtaHash.Joaat("normal_spec"), DrawBucket = 0 };
            s.Textures[DrawableShader.DiffuseSampler] = name + "_c";
            s.Textures[GtaHash.Joaat("BumpSampler")] = name + "_n";
            s.Textures[GtaHash.Joaat("SpecSampler")] = name + "_brut";
            d.Shaders.Add(s);
            d.Lods[0].Add(new DrawableGeometry { ShaderIndex = 0, VertexCount = nv, Stride = 32, ComponentFlags = 1 | 1 << 3 | 1 << 6, ComponentTypes = 6UL | 6UL << 12 | 5UL << 24, Vertices = v, Indices = idx });
            var bound = blocks.Length == 1 ? blocks[0] : CollisionBound.Group(blocks);
            Boite.Write(name, outDir, Gta6ObjectModel.Build(name, d, bound, n => tex.GetValueOrDefault(n), donors, new List<string>()));
        }
    }
}
