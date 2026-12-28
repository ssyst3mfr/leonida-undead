using OpenSix.Core.Formats.Gta6; using OpenSix.Core.Formats.Gta6.Port; using OpenSix.Core.Formats.Gtav; using OpenSix.Core.Hashing; using OpenSix.Core.Imaging;
using System.Globalization;
// Machines a atouts : un dossier par machine (tools/perks3d/1_export.py) -> undead_perk_<nom>.zdr.
// Aucune matiere n'eclaire : dans le noir du mode, la moindre lueur propre eblouit (voir Machine.cs).
static class Atouts
{
    public static void Make(string root, string outDir, Gta6ObjectDonors donors)
    {
        foreach (var dir in Directory.GetDirectories(root)) One(dir, "undead_perk_" + Path.GetFileName(dir), outDir, donors);
    }
    static void One(string dir, string name, string outDir, Gta6ObjectDonors donors)
    {
        const byte Metal = 55; // matiere de collision
        var lines = File.ReadAllLines(Path.Combine(dir, "matieres.txt"));
        var size = lines[0].Split(' ').Select(x => float.Parse(x, CultureInfo.InvariantCulture)).ToArray();
        using var r = new BinaryReader(File.OpenRead(Path.Combine(dir, "machine.mesh")));
        var d = new Drawable { Name = name, LodDistances = [9998, 9998, 9998, 9998] };
        var tex = new Dictionary<string, Texture>();
        string Load(string file, string id, TextureFormat f) { tex.TryAdd(id, Boite.Image(Path.Combine(dir, file + ".bgra"), id, f)); return id; }
        int groups = r.ReadInt32();
        for (int g = 0; g < groups; g++)
        {
            string m = lines[1 + r.ReadInt32()]; int nv = r.ReadInt32(), ni = r.ReadInt32();
            var v = r.ReadBytes(nv * 32);
            var idx = new ushort[ni]; for (int i = 0; i < ni; i++) idx[i] = checked((ushort)r.ReadUInt32());
            var s = new DrawableShader { NameHash = GtaHash.Joaat("normal_spec"), DrawBucket = 0 };
            s.Textures[DrawableShader.DiffuseSampler] = Load(m, $"{name}_{m}", TextureFormat.DXT1);
            s.Textures[GtaHash.Joaat("BumpSampler")] = Load(m + "_n", $"{name}_{m}_n", TextureFormat.A8R8G8B8);
            s.Textures[GtaHash.Joaat("SpecSampler")] = Load(m + "_s", $"{name}_{m}_brut", TextureFormat.A8R8G8B8);
            d.Shaders.Add(s);
            d.Lods[0].Add(new DrawableGeometry { ShaderIndex = g, VertexCount = nv, Stride = 32, ComponentFlags = 1 | 1 << 3 | 1 << 6, ComponentTypes = 6UL | 6UL << 12 | 5UL << 24, Vertices = v, Indices = idx });
        }
        var bound = CollisionBound.Block(new(-size[0] + .02f, -size[1] + .03f, 0), new(size[0] - .02f, size[1] - .03f, size[2]), Metal);
        Boite.Write(name, outDir, Gta6ObjectModel.Build(name, d, bound, n => tex.GetValueOrDefault(n), donors, new List<string>()));
    }
}
