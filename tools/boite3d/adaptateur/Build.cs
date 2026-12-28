using System.Numerics; using System.Runtime.InteropServices;
using OpenSix.Core.Archives.Rpf9; using OpenSix.Core.Formats.Gta6; using OpenSix.Core.Formats.Gta6.Port; using OpenSix.Core.Formats.Gtav; using OpenSix.Core.Hashing; using OpenSix.Core.Imaging;
static class Boite
{
    // image brute BGRA : largeur, hauteur (u32) puis pixels
    public static Texture Image(string path, string name, TextureFormat f)
    {
        var b = File.ReadAllBytes(path); int w = BitConverter.ToInt32(b, 0), h = BitConverter.ToInt32(b, 4);
        return TextureEncoder.Encode(name, w, h, b.AsSpan(8), f, BitOperations.Log2((uint)Math.Max(w, h)) + 1);
    }
    public static void Make(string dir, string outDir, string nm, string zdrName, Vector3 shift, CollisionBound bound, Gta6ObjectDonors donors)
    {
        using var r = new BinaryReader(File.OpenRead(Path.Combine(dir, nm + ".mesh")));
        var d = new Drawable { Name = zdrName, LodDistances = [9998, 9998, 9998, 9998] };
        int groups = r.ReadInt32();
        for (int g = 0; g < groups; g++)
        {
            bool glow = r.ReadInt32() == 1; int nv = r.ReadInt32(), ni = r.ReadInt32();
            var v = r.ReadBytes(nv * 32); var f = MemoryMarshal.Cast<byte, float>(v.AsSpan());
            for (int i = 0; i < nv; i++) { f[i * 8] += shift.X; f[i * 8 + 1] += shift.Y; f[i * 8 + 2] += shift.Z; }
            var idx = new ushort[ni]; for (int i = 0; i < ni; i++) idx[i] = checked((ushort)r.ReadUInt32());
            var s = new DrawableShader { NameHash = GtaHash.Joaat(glow ? "emissive" : "normal_spec"), DrawBucket = 0 };
            s.Textures[DrawableShader.DiffuseSampler] = "couleur"; 
            if (!glow) { s.Textures[GtaHash.Joaat("BumpSampler")] = "normale"; s.Textures[GtaHash.Joaat("SpecSampler")] = "surface_brut"; }
            d.Shaders.Add(s);
            d.Lods[0].Add(new DrawableGeometry { ShaderIndex = g, VertexCount = nv, Stride = 32, ComponentFlags = 1 | 1 << 3 | 1 << 6, ComponentTypes = 6UL | 6UL << 12 | 5UL << 24, Vertices = v, Indices = idx });
        }
        var tex = new Dictionary<string, Texture>
        {
            ["couleur"] = Image(Path.Combine(dir, "brut", nm + "_couleur.bgra"), "couleur", TextureFormat.DXT1),
            ["normale"] = Image(Path.Combine(dir, "brut", nm + "_normale.bgra"), "normale", TextureFormat.A8R8G8B8),
            ["surface_brut"] = Image(Path.Combine(dir, "brut", nm + "_surface.bgra"), "surface_brut", TextureFormat.A8R8G8B8),
        };
        var log = new List<string>();
        var built = Gta6ObjectModel.Build(zdrName, d, bound, n => tex.GetValueOrDefault(n), donors, log);
        log.ForEach(Console.WriteLine);
        Write(zdrName, outDir, built);
    }
    public static void Write(string zdrName, string outDir, Gta6ObjectModel.Built built)
    {
        // enveloppe RSC8 d'un fichier isole, comme le lit RawStreamer : mot 1 = 0x1F00 | version, puis les deux jeux de drapeaux
        uint v32 = (uint)built.Flags, p32 = (uint)(built.Flags >> 32);
        Console.WriteLine($"{zdrName}: {built.Data.Length} octets, drapeaux {built.Flags:X16} ({v32:X8} {p32:X8}), {built.Triangles} triangles, {built.Minimum} .. {built.Maximum}");
        if ((v32 & 0xF) != 0xB || (p32 & 0xF) != 1 || (v32 & ~0xFu) + (ulong)(p32 & ~0xFu) != (ulong)built.Data.Length) throw new Exception("drapeaux inattendus");
        using (var f = new BinaryWriter(File.Create(Path.Combine(outDir, zdrName + ".zdr")))) { f.Write("RSC8"u8); f.Write(0x1FB1u); f.Write(v32); f.Write(p32); f.Write(built.Data); }
        // relecture par le lecteur d'OpenSix
        var back = Gta6DrawableFile.Load(built.Data, built.Flags, Gta6DrawableFile.DrawableKind);
        foreach (var x in back.Drawables) Console.WriteLine($"  relu : {x.Name}, {x.Model.Lods[0].Count} pieces, {x.Model.Lods[0].Sum(g => g.Indices.Length / 3)} triangles, textures {string.Join(", ", x.Model.EmbeddedTextures?.Textures.Select(t => t.ToString()) ?? [])}, manquantes {string.Join(" ", x.DatabaseTextures.Select(t => $"{t.Key}={t.Value:X16}"))}\n    " + string.Join("\n    ", x.Shaders.Select(q => $"{q.NameHash:X8}: " + string.Join(" ", q.TextureHashes.Select(t => $"{t.Key:X8}={t.Value:X16}")))));
    }
}
