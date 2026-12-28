using System.Numerics; using System.Runtime.InteropServices;
using OpenSix.Core.Formats.Gta6; using OpenSix.Core.Formats.Gta6.Port; using OpenSix.Core.Formats.Gtav; using OpenSix.Core.Hashing; using OpenSix.Core.Imaging;
// Machine Pack a Punch : machine.mesh et ses images brutes (tools/punch3d/1_export.py) -> undead_punch.zdr.
// Une couleur gN et une surface gN_s par groupe, avec un relief plat commun. L'enseigne (groupe 5) prend la surface mate du
// groupe 3 et n'eclaire pas : dans le noir du mode, le jeu ouvre l'exposition et la moindre lueur propre eblouit.
static class Machine
{
    const int Sign = 5, Matte = 3;
    public static void Make(string dir, string outDir, Gta6ObjectDonors donors)
    {
        const byte Metal = 55; // matiere de collision
        const string name = "undead_punch";
        using var r = new BinaryReader(File.OpenRead(Path.Combine(dir, "machine.mesh")));
        var d = new Drawable { Name = name, LodDistances = [9998, 9998, 9998, 9998] };
        var tex = new Dictionary<string, Texture>();
        string Load(string file, string id, TextureFormat f) { tex.TryAdd(id, Boite.Image(Path.Combine(dir, file + ".bgra"), id, f)); return id; }
        int groups = r.ReadInt32();
        for (int g = 0; g < groups; g++)
        {
            int kind = r.ReadInt32(), nv = r.ReadInt32(), ni = r.ReadInt32();
            var v = r.ReadBytes(nv * 32);
            var idx = new ushort[ni]; for (int i = 0; i < ni; i++) idx[i] = checked((ushort)r.ReadUInt32());
            var s = new DrawableShader { NameHash = GtaHash.Joaat("normal_spec"), DrawBucket = 0 };
            s.Textures[DrawableShader.DiffuseSampler] = Load($"g{kind}", $"punch_{kind}", TextureFormat.DXT1);
            int surface = kind == Sign ? Matte : kind;
            s.Textures[GtaHash.Joaat("BumpSampler")] = Load("plat", "punch_plat", TextureFormat.A8R8G8B8);
            s.Textures[GtaHash.Joaat("SpecSampler")] = Load($"g{surface}_s", $"punch_{surface}_brut", TextureFormat.A8R8G8B8);
            d.Shaders.Add(s);
            d.Lods[0].Add(new DrawableGeometry { ShaderIndex = g, VertexCount = nv, Stride = 32, ComponentFlags = 1 | 1 << 3 | 1 << 6, ComponentTypes = 6UL | 6UL << 12 | 5UL << 24, Vertices = v, Indices = idx });
        }
        // le meuble, puis l'enseigne : on ne passe pas a travers, et on peut tirer par-dessus les cotes de l'enseigne
        var bound = CollisionBound.Block(new(-.84f, -.38f, 0), new(.84f, .38f, 1.12f), Metal);
        Boite.Write(name, outDir, Gta6ObjectModel.Build(name, d, bound, n => tex.GetValueOrDefault(n), donors, new List<string>()));
    }
}
