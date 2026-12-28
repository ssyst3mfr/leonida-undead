using System.Numerics; using System.Text;
using OpenSix.Core.Archives.Rpf9; using OpenSix.Core.Formats.Gta6; using OpenSix.Core.Formats.Gta6.Port; using OpenSix.Core.Formats.Gtav;
// boite <dossier du jeu> <dossier source> <dossier de sortie> : fabrique undead_box.zdr et undead_lid.zdr
// machine <dossier du jeu> <dossier source> <dossier de sortie> : fabrique undead_punch.zdr
// atouts <dossier du jeu> <dossier source> <dossier de sortie> : fabrique undead_perk_<nom>.zdr
// carte <dossier du jeu> <dossier source> <dossier de sortie> : fabrique undead_map_<nom>.zdr
// hotes <dossier du jeu> <liste des archives> : objets du jeu assez grands pour servir d'hotes
if (args.Length < 3) { Console.Error.WriteLine("usage : boite <jeu> <source> <sortie> | hotes <jeu> <archives.txt>"); return 1; }
string game = args[1];
// cles lues dans le jeu installe, gardees en memoire seulement
var keys = Rpf9Keys.FindInExecutable(Path.Combine(game, "game_scarlett_master.exe")) ?? throw new Exception("cles introuvables");
if (args[0] == "hotes")
{
    using var levels = Rpf9Archive.Open(Path.Combine(game, "levels.rpf"), keys, new Rpf9Names());
    var byHash = levels.Entries.Where(e => e.IsArchive && e.NameHash != null).GroupBy(e => e.NameHash!.Value).ToDictionary(g => g.Key, g => g.First());
    int seen = 0;
    foreach (var path in File.ReadLines(args[2]))
    {
        if (!byHash.TryGetValue(Rpf9Names.Hash(path), out var a)) continue;
        try
        {
            using var props = levels.OpenNested(a);
            foreach (var e in props.Entries.Where(e => e.IsResource && e.Flags == Gta6DrawableFile.DrawableKind))
            {
                seen++;
                try
                {
                    var r = new Gta6Resource(props.Extract(e), e.ResourceFlags!.Value);
                    float F(long at) => BitConverter.UInt32BitsToSingle(r.U32(at));
                    Vector3 lo = new(F(0x30), F(0x34), F(0x38)), hi = new(F(0x40), F(0x44), F(0x48));
                    long n = r.PointerAt(0xA8); var sb = new StringBuilder(); for (int i = 0; n >= 0 && i < 90 && r.U8(n + i) != 0; i++) sb.Append((char)r.U8(n + i));
                    string name = sb.ToString().Split('.')[0]; bool named = Rpf9Names.Hash(name) == e.NameHash;
                    var s = hi - lo;
                    if (r.PointerAt(0xC8) >= 0 && lo.X < -.8f && hi.X > .8f && lo.Y < -.4f && hi.Y > .4f && hi.Z > .58f && lo.Z > -.3f && lo.Z < .1f && s.X < 4 && s.Y < 4 && s.Z < 3)
                        Console.WriteLine($"{path.Split('/')[^1]}\t{name}\t{named}\t{e.NameHash:X16}\t{lo.X:F2},{lo.Y:F2},{lo.Z:F2}\t{hi.X:F2},{hi.Y:F2},{hi.Z:F2}\t{e.StoredSize / 1024}Ko");
                }
                catch { }
            }
        }
        catch (Exception x) { Console.Error.WriteLine($"{path}: {x.Message}"); }
    }
    Console.Error.WriteLine($"{seen} objets lus");
}
if (args[0] == "boite")
{
    const byte Wood = 70; // matiere de collision : bois
    var donors = Gta6ObjectDonors.Load(game, keys);
    Boite.Make(args[2], args[3], "caisse", "undead_box", Vector3.Zero, CollisionBound.Block(new(-.88f, -.42f, 0), new(.88f, .42f, .62f), Wood), donors);
    // l'origine du couvercle passe de la charniere au centre du bas
    Boite.Make(args[2], args[3], "couvercle", "undead_lid", new(0, .418f, .07f), CollisionBound.Block(new(-.85f, -.42f, .05f), new(.85f, .42f, .25f), Wood), donors);
}
if (args[0] == "machine") Machine.Make(args[2], args[3], Gta6ObjectDonors.Load(game, keys));
if (args[0] == "atouts") Atouts.Make(args[2], args[3], Gta6ObjectDonors.Load(game, keys));
if (args[0] == "carte") Carte.Make(args[2], args[3], Gta6ObjectDonors.Load(game, keys));
return 0;
