// Cartes perso en jeu : liste du dossier « custom map », pose des morceaux, portes, lampes, apparitions (plan et chemins : theatreplan.h). Inclus par skymap.h, qui
// garde ce qui est commun aux deux cartes du ciel : teleportation, conduite des zombies, vent, chute, fin de partie.
#pragma once
namespace theatre {

// Un objet du jeu remplace par morceau, les plus grands d'abord ; ensuite les battants des portes.
// Pas les grues prop_am_crane_port_02b : le jeu leur attache un emetteur sonore, entendu dans la salle (audio.rpf@98000).
constexpr uint64_t kHosts[] = {
    0xFFAA5134B9781574ull,  // prefab_am_pylon_01a
    0xF519A77F48FA0C79ull,  // prefab_am_cargo_ship_s_bow_01
    0x6F695F4FC7D180A4ull,  // prop_am_crane_port_02d
    0xAA8C5D36058BDA10ull,  // prop_am_crane_port_02f
    0xC46FCD7DE0763AF4ull,  // prefab_am_subs_frame_02c
    0x2BB73142437DF732ull,  // prefab_am_pylon_03a
    0x33A42572C3068EA6ull,  // prefab_am_cargo_ship_s_details_01
    0x96C1AA84D034ADD4ull,  // prefab_am_bridge_18_hd
    0x0ABB5B602B434B7Eull,  // prefab_am_bridge_18_rail_hd
    0x8F556C6FC9FDD33Aull,  // prefab_am_bridge_16_dtl
    0x2DE0E5C6DEB8EE76ull,  // prefab_am_bridge_16_hd
    0x9266558F1CB128B1ull,  // prefab_am_bridge_20b_hd
    0x4E38DD29BBA087C8ull,  // mint_nm33_aph1b_floor_02a
    0x0996ED171C7D2C13ull,  // prefab_am_cargo_ship_s_details_02
    0x03EB7F12DDB62CE3ull,  // prop_am_crane_port_02h
    0x3E520098B9DAC554ull,  // prefab_am_const_crane_excav_01a
    0xA95670E0E18596F7ull,  // prop_am_boat_hoist_02b
    0x74323060037C42C2ull,  // mint_nm33_aph1b_floor_03a
    0xFED7FCCFD00596B0ull,  // mint_nm33_aph1b_floor_01a
    0x1BF9C7950D5DD3CEull,  // mint_nm33_aph1b_floor_04a
    0x8023D062B6778FDBull,  // mint_nm33_aph1b_floor_05a
    0x50E8D6B3C5ACBC3Eull,  // mint_nm33_aph1b_floor_06a
    0xDC3DD637926F7134ull,  // mint_nm33_aph1b_floor_07a
    0x56AFAA19910B434Full,  // prefab_am_bridge_20_hd
    0x7047E8D575FECDE6ull,  // prefab_am_billboard_l_07a
    0x3C03483F7019C7F8ull,  // prefab_am_cargo_ship_drain_pipes_01
    0xC6B27DE03960FCEDull,  // prefab_am_billboard_l_05a
    0xB14CF1D24F809DAEull,  // prop_am_crane_rtg_01a
    0xDD0D8AD3DB31ADC4ull,  // prefab_am_billboard_l_01a
    0x6486AFB0813CA1BFull,  // prefab_am_billboard_l_03a
    0x8C4B4FE953B279B9ull,  // prefab_am_billboard_l_02a
    0xA24B280863A5D99Eull,  // prefab_am_billboard_l_08a
    0x694878B22C9A5C59ull,  // prop_am_crane_port_02g
    0xF5CED3E9D8B7470Aull,  // prefab_am_kenton_drug_plane_b_13
    0x7C31F81D32DB5E2Aull,  // prefab_am_hydroponic_chandelier_main
    0x3006C57E14C94075ull,  // prefab_am_billboard_l_09a
    0xDF8CCA00BE5BD741ull,  // prop_am_barge_01a
    0x739F71FD8169DC53ull,  // prefab_am_cargo_ship_railings_03
    0xF2FCD6EB6662FF9Eull,  // prefab_am_pylon_02a
    0xA52DB47BDD81C841ull,  // prefab_am_cargo_ship_stairs_01
    0xCD54DF1EF0DFFB21ull,  // prefab_am_cargo_ship_railings_01
    0x7019357270C5FC17ull,  // prefab_am_hydroponic_chandelier_hoses
};
constexpr uint64_t kLeafHosts[] = {
    0xB56A62DDB814C782ull,  // prop_am_barge_02a
    0x792CF4DF65A8471Dull,  // prefab_am_lifeboatcranes_03b
    0x0063B3E653AD4EE5ull,  // prefab_am_lifeboatcranes_03
    0x92AD17E6F3E31E57ull,  // prefab_am_lifeboatcranes_02
    0xF13105C275417F2Full,  // prefab_am_billboard_l_10a
    0xB93601A25F0038C7ull,  // prop_am_billboard_pontoon_adverts_01a
    0x3F53BBBD8380B38Aull,  // prop_am_crane_dock_04a
    0xCACE22FE7173E43Dull,  // prefab_am_subs_frame_02a
    0xDA4EE9559669F7BCull,  // prop_am_crane_dock_02a
    0x555F996D7CCA8D8Bull,  // prefab_am_cargo_ship_s_stairs_01
    0x3E35163F123FD87Full,  // prop_am_log_pile_nb_nrb_01_01a
    0xFEF11C42255E27CFull,  // prefab_am_cargo_ship_s_railings_03
    0x30F963D36C2E6A3Cull,  // prop_am_crane_rtg_01b
    0xD2C19533CDBD2CCDull,  // prefab_am_subs_frame_02b
    0x53A915CE288B014Aull,  // mint_machinery_paper_03a
    0x6E29A52A8B45D2DEull,  // prefab_am_subs_frame_01a
    0x0D4473AB51CD65FBull,  // prefab_am_subs_frame_01b
    0x20CB9E464FE97D70ull,  // prefab_am_subs_frame_04a
    0xB5B5A7501FB4BD00ull,  // prop_am_boat_hoist_03a
    0x13C88454200494D7ull,  // prefab_am_billboard_roof_l_01a
    0x8FC3DE2CE76DD382ull,  // prop_am_log_pile_07a
    0xE9A0B3166225ACA4ull,  // prefab_am_cargo_ship_cabling_01
    0xEBEA6E38BE9B153Dull,  // prefab_am_subs_stepdown_02a
    0x19A291294851E57Bull,  // prefab_am_cargo_ship_m_hatch_single_02
    0x7E37D129FF334CB5ull,  // prefab_am_billboard_l_12a
    0x179725E44147E55Cull,  // prefab_am_cargo_ship_m_hatch_single_01
    0xE260DC97D63C20CBull,  // prop_am_log_pile_06a
    0x3853B1658C64DB17ull,  // prefab_am_subs_stepdown_04a
    0xE9FDE73F989A358Full,  // prop_am_const_excav_04a
    0xFDE050D4DD28DE00ull,  // prefab_am_subs_stepdown_01a
    0xA7954B15EDF09994ull,  // prefab_am_tank_fuel_01a
    0x9C88FC18CECA1977ull,  // prefab_am_subs_voltbreaker_03a
    0xCC80FB3E2E7A24D4ull,  // prefab_am_subs_voltbreaker_03c
    0xD60414A19D4F8450ull,  // prop_am_vehdis_acid_boat_01a
    0xC894A1707609C580ull,  // prefab_am_subs_voltbreaker_02a
    0xCF77962FE6E5D221ull,  // prefab_am_subs_voltbreaker_02b
    0x3D8DB31786984745ull,  // prefab_am_billboard_l_13a
    0xB5BC47E550B52941ull,  // prefab_am_cargo_ship_mb_hatch_01
    0x809FDA0491E896BFull,  // prefab_am_subs_voltbreaker_01a
    0xE69BAEFD4BD9470Dull,  // prefab_am_caro_ship_s_hatch_1a
    0x9E22322675535532ull,  // prefab_am_pontoon_01
    0x45B3811FE6CE55BAull,  // prefab_am_subs_voltbreaker_01b
    0x604ABB2EEFF0AD75ull,  // prefab_am_cargo_ship_s_railings_02
    0xB8B714CC13702202ull,  // prefab_am_subs_stepdown_03a
};
// Le jeu cache un objet d'apres la taille declaree de son modele, plus petite que nos morceaux : agrandie le temps de la partie.
// Lu dans GET_MODEL_DIMENSIONS (20A1740) : fiche du modele, sphere en +20 (centre, rayon), boite en +30 et +40.
constexpr uint64_t kFindCard = 0xBF810;
constexpr uint8_t kFindCardCode[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x85, 0xC9, 0x74, 0x4B, 0x44, 0x8B, 0x15,
                                     0xB4, 0x64, 0x61, 0x07, 0x4D, 0x85, 0xD2, 0x74, 0x3F, 0x49, 0x89, 0xD1};
struct Card { uint64_t at = 0; bool ball = false; float was[12] = {}; };

struct Slot { box3d::load::Swap swap; Card card; };
std::vector<Slot> g_slots;
std::vector<Slot> g_left;      // d'une autre carte, encore en memoire : rendus des que possible
uint32_t g_slotsOf = 0;        // carte a qui sont g_slots
std::vector<Object> g_leaves;  // meme ordre que g_plan.leaves ; peut etre invalide
std::vector<Door> g_doors;
std::vector<uint64_t> g_used;
V g_last;                     // dernier endroit ou le joueur se tenait
bool g_haveLast = false;
uint64_t g_doorsAt = 0;
uint32_t g_sides = 0;         // de quel cote chaque porte a ete ouverte
std::vector<uint8_t> g_solid; // battant : arrete les corps et les balles

V in(Vector3 v) { return {v.x - kX, v.y - kY, v.z - kZ}; }
Vector3 out(V v) { return Vector3{v.x + kX, v.y + kY, v.z + kZ}; }
V feet(Vector3 ped) { V v = in(ped); v.z -= 0.95f; return v; }
bool inside(Vector3 w, float more = 0.f) {
    const V v = in(w);
    return v.x > -56.f - more && v.x < 60.f + more && v.y > -60.f - more && v.y < 60.f + more && v.z > -9.f - more && v.z < 40.f + more;
}
bool is(const Zone& z) { return z.map != 0; }

// ---- le dossier « custom map » ----
// Une carte = un .dat et, a cote, ses morceaux : <nom>_00.zdr, <nom>_01.zdr... et ses battants <nom>_porteNN.zdr. Le nom affiche
// est celui du dossier. Le .dat identifie la carte : en coop, le meme pour tous, quel que soit le nom du dossier.
struct Found {
    std::wstring stem;            // chemin complet, sans l'extension
    uint64_t size = 0, time = 0;  // du .dat : inchange, il n'est pas relu
    uint32_t hash = 0;
    std::string name;
    V start;
    std::vector<std::wstring> files;
    bool good = false;            // .dat lisible
    size_t missing = 0;
    bool ours = false;            // livree avec le mod : dossier « maps »
};
std::vector<Found> g_found;
uint32_t g_loaded = 0;            // carte lue dans g_plan
std::wstring g_stem;

std::wstring customDir() { return g_dir + L"\\ZombieMode\\custom map"; }
std::wstring ownDir() { return g_dir + L"\\ZombieMode\\maps"; }  // cartes du mod, remplacees a chaque mise a jour
std::string utf8(const std::wstring& w) {
    std::string s(size_t(std::max(0, WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr))), 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
    return s;
}
bool isFile(const std::wstring& p) { const DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
std::wstring partFile(int k) { wchar_t b[24]; swprintf_s(b, L"_%02d.zdr", k); return b; }
std::wstring leafFile(int id_) { wchar_t b[24]; swprintf_s(b, L"_porte%02d.zdr", id_); return b; }
uint32_t fileHash(const std::wstring& path) {
    FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO);
    if (!f) return 0;
    std::vector<uint8_t> b(1 << 16);
    uint32_t h = 2166136261u;
    for (size_t n; (n = fread(b.data(), 1, b.size(), f)) > 0;) for (size_t k = 0; k < n; ++k) h = (h ^ b[k]) * 16777619u;
    fclose(f);
    return h ? h : 1;
}
// Deux niveaux : une archive extraite met souvent un dossier dans un dossier. Un .dat pose directement a la racine marche aussi.
void look(const std::wstring& dir, const std::wstring& name, int depth, std::vector<Found>& out_) {
    WIN32_FIND_DATAW d;
    const HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return;
    std::vector<std::wstring> dirs;
    std::vector<Found> here_;
    do {
        const std::wstring n = d.cFileName;
        if (n == L"." || n == L"..") continue;
        if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { dirs.push_back(n); continue; }
        if (n.size() < 5 || _wcsicmp(n.c_str() + n.size() - 4, L".dat") != 0) continue;
        Found f;
        f.stem = dir + L"\\" + n.substr(0, n.size() - 4);
        f.size = uint64_t(d.nFileSizeHigh) << 32 | d.nFileSizeLow;
        f.time = uint64_t(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime;
        f.name = utf8(n.substr(0, n.size() - 4));
        here_.push_back(f);
    } while (FindNextFileW(h, &d) && here_.size() < 64 && dirs.size() < 256);
    FindClose(h);
    if (here_.size() == 1 && !name.empty()) here_[0].name = utf8(name);
    for (Found& f : here_) if (out_.size() < 64) out_.push_back(std::move(f));
    if (depth > 0) for (const std::wstring& n : dirs) look(dir + L"\\" + n, n, depth - 1, out_);
}
int find(uint32_t map);
void readMap(Found& f) {
    Plan p;
    f.good = f.size < 200u << 20 && p.load((f.stem + L".dat").c_str()) && p.parts.size() <= std::size(kHosts) && p.leaves.size() <= std::size(kLeafHosts);
    if (!f.good) { logf("cartes : %s, .dat illisible", f.name.c_str()); return; }
    f.hash = fileHash(f.stem + L".dat");
    f.start = p.start;
    for (size_t k = 0; k < p.parts.size(); ++k) f.files.push_back(partFile(int(k)));
    for (const Leaf& l : p.leaves) f.files.push_back(leafFile(l.id));
}
// Relit le dossier et met la liste des cartes a jour. Hors partie seulement : les numeros des zones changent.
void scan() {
    if (running()) return;
    const std::wstring dir = customDir();
    CreateDirectoryW((g_dir + L"\\ZombieMode").c_str(), nullptr);
    if (CreateDirectoryW(dir.c_str(), nullptr)) {
        FILE* f = nullptr;
        if (_wfopen_s(&f, (dir + L"\\README.txt").c_str(), L"wb") == 0 && f) {
            fputs("Custom maps for Leonida Undead\r\n\r\nPut each map in its own folder here, with all its files (.dat and .zdr), names unchanged:\r\n"
                  "    custom map\\My Map\\...\r\nThen open the menu (F4): CUSTOM MAP. In co-op every player needs the same map.\r\n\r\n"
                  "Mets chaque carte dans son dossier ici, avec tous ses fichiers (.dat et .zdr), sans les renommer.\r\n"
                  "Ensuite ouvre le menu (F4) : CARTE PERSO. A plusieurs, chaque joueur doit avoir la meme carte.\r\n", f);
            fclose(f);
        }
    }
    std::vector<Found> all;
    look(ownDir(), L"", 1, all);  // d'abord celles du mod : la meme, aussi dans « custom map », n'est montree qu'une fois
    for (Found& f : all) f.ours = true;
    look(dir, L"", 2, all);
    std::vector<Zone> zones;
    for (const Zone& z : g_zones) if (!z.map) zones.push_back(z);
    const uint32_t chosen = coop::g_map >= 0 && coop::g_map < int(g_zones.size()) ? g_zones[size_t(coop::g_map)].map : 0;
    const size_t before = g_found.size();
    for (Found& f : all) {
        const auto old = std::find_if(g_found.begin(), g_found.end(), [&](const Found& o) { return o.stem == f.stem && o.size == f.size && o.time == f.time; });
        const bool known = old != g_found.end();
        if (known) f = *old;
        else readMap(f);
        const size_t was = known ? f.missing : 0;
        f.missing = 0;
        for (const std::wstring& n : f.files) f.missing += !isFile(f.stem + n);
        if (f.missing && f.missing != was) logf("cartes : %s, %zu fichiers manquants sur %zu", f.name.c_str(), f.missing, f.files.size());
        if (!f.good || f.missing || std::any_of(zones.begin(), zones.end(), [&](const Zone& z) { return z.map == f.hash; })) continue;
        Zone z;
        z.name = f.name;
        z.pos = out(f.start);
        z.radius = kRadius;
        z.map = f.hash;
        z.ours = f.ours;
        if (f.ours) z.diff = 2;
        zones.push_back(z);
        if (!known) logf("cartes : %s (%08X), %zu fichiers", f.name.c_str(), f.hash, f.files.size());
    }
    if (all.empty() && before) logf("cartes : plus aucune carte perso");
    g_found = std::move(all);
    g_zones = std::move(zones);
    if (chosen) {  // la carte choisie a pu changer de place, ou disparaitre
        coop::g_map = std::max(0, find(chosen));
        coop::sendLobby();
    }
}
int find(uint32_t map) {
    for (size_t k = 0; map && k < g_zones.size(); ++k) if (g_zones[k].map == map) return int(k);
    return -1;
}
// map.ini, facultatif, dans le dossier de la carte : [map] hour=13 (heure imposee sur cette carte, -1 = celle du mod), weather=sunny.
Ambience ambience(uint32_t map) {
    Ambience a;
    for (const Found& f : g_found) {
        if (!map || f.hash != map) continue;
        const std::wstring ini = f.stem.substr(0, f.stem.find_last_of(L'\\')) + L"\\map.ini";
        wchar_t w[32] = {};
        a.hour = std::clamp(int(GetPrivateProfileIntW(L"map", L"hour", -1, ini.c_str())), -1, 23);
        GetPrivateProfileStringW(L"map", L"weather", L"", w, 32, ini.c_str());
        a.weather = utf8(w);
        break;
    }
    return a;
}
std::vector<std::string> broken() {  // dans le dossier mais pas jouables
    std::vector<std::string> r;
    for (const Found& f : g_found) if (!f.good || f.missing) r.push_back(f.name);
    return r;
}
// Avant le lancement : lit la carte. Les machines y sont placees, donc avant leurs reset().
bool prepare(const Zone& z) {
    g_big = false;
    if (!z.map) return true;
    for (const Found& f : g_found) {
        if (f.hash != z.map || !f.good || f.missing) continue;
        if (g_loaded != z.map || !g_plan.ready()) {
            g_loaded = 0;
            if (!g_plan.load((f.stem + L".dat").c_str())) break;
            g_loaded = z.map;
        }
        g_stem = f.stem;
        return g_big = true;
    }
    logf("cartes : %s introuvable ou illisible", z.name.c_str());
    return false;
}
bool ground(float x, float y, float fromZ, float* z) {
    float h = 0;
    if (!g_plan.ground(x - kX, y - kY, fromZ - kZ, &h)) return false;
    *z = h + kZ;
    return true;
}
bool sees(Vector3 a, Vector3 b) { return g_plan.sees(feet(a), feet(b)); }
bool next(Vector3 a, Vector3 b, Vector3* to) {
    V v;
    if (!g_plan.next(feet(a), feet(b), &v)) return false;
    *to = out(v);
    return true;
}
void reset() {
    g_doors.assign(g_plan.leaves.size(), Door{});
    g_used.assign(g_plan.exits.size(), 0);
    g_solid.assign(g_plan.leaves.size(), 1);
    g_haveLast = false, g_doorsAt = 0, g_sides = 0;
    g_plan.lockAll();
}

// ---- taille declaree ----
uint64_t callFindCard(uint64_t img, uint64_t model) {
    __try {
        return reinterpret_cast<uint64_t (*)(uint64_t, uint32_t, uint32_t)>(img + kFindCard)(model, 0, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
bool grow(float* f, V lo, V hi, Card* c) {  // f : fiche + 20. Rien n'est ecrit si elle ne ressemble pas a ce qu'on attend.
    for (int k = 0; k < 12; ++k) if (k % 4 != 3 && (!std::isfinite(f[k]) || std::fabs(f[k]) > 500.f)) return false;
    float half = 0, most = 0, off = 0;
    for (int k = 0; k < 3; ++k) {
        const float a = f[4 + k], b = f[8 + k];
        if (!(b > a)) return false;
        half += (b - a) * (b - a) / 4, most = std::max(most, (b - a) / 2), off += (f[k] - (a + b) / 2) * (f[k] - (a + b) / 2);
    }
    half = std::sqrt(half);
    memcpy(c->was, f, sizeof c->was);
    c->ball = std::isfinite(f[3]) && f[3] > most * 0.9f && f[3] < half * 1.5f + 0.1f && std::sqrt(off) < half;
    const float l[3] = {lo.x, lo.y, lo.z}, h[3] = {hi.x, hi.y, hi.z};
    float r = 0;
    for (int k = 0; k < 3; ++k) {
        f[4 + k] = l[k], f[8 + k] = h[k];
        if (c->ball) f[k] = (l[k] + h[k]) / 2;
        r += (h[k] - l[k]) * (h[k] - l[k]) / 4;
    }
    if (c->ball) f[3] = std::sqrt(r);
    return true;
}
bool resize(Slot& s, V lo, V hi) {  // faux : ce modele garderait sa petite taille
    const uint64_t img = vspawn::g_imgLo;
    static int ok = -1;
    if (ok < 0) {
        ok = readable(img + kFindCard, sizeof kFindCardCode) && !memcmp(reinterpret_cast<void*>(img + kFindCard), kFindCardCode, sizeof kFindCardCode);
        if (!ok) logf("theatre : fiche des modeles introuvable, tailles laissees telles quelles");
    }
    if (!ok || s.card.at) return true;
    const uint64_t at = callFindCard(img, s.swap.model);
    if (!at || !readable(at + 0x20, 48) || !grow(reinterpret_cast<float*>(at + 0x20), lo, hi, &s.card)) {
        const float* f = at && readable(at + 0x20, 48) ? reinterpret_cast<const float*>(at + 0x20) : nullptr;
        logf("theatre : fiche de %016llX inattendue (%.1f %.1f %.1f r %.1f, %.1f %.1f %.1f a %.1f %.1f %.1f)", (unsigned long long)s.swap.model,
             f ? f[0] : 0.f, f ? f[1] : 0.f, f ? f[2] : 0.f, f ? f[3] : 0.f, f ? f[4] : 0.f, f ? f[5] : 0.f, f ? f[6] : 0.f, f ? f[8] : 0.f, f ? f[9] : 0.f, f ? f[10] : 0.f);
        return false;
    }
    s.card.at = at;
    return true;
}
void shrink(Slot& s) {
    if (s.card.at && readable(s.card.at + 0x20, 48)) memcpy(reinterpret_cast<void*>(s.card.at + 0x20), s.card.was, sizeof s.card.was);
    s.card = Card{};
}

// ---- pose ----
float g_turn(float rad) { return std::remainder(rad, 6.2831853f); }
void place(const Object& o, V at, float rad) {
    const Vector3 w = out(at);
    box3d::Pose q{};
    q.pos = {w.x, w.y, w.z};
    q.rot = {0, 0, g_turn(rad)};
    boxw::place(o, q);
}
// Un fichier -> un objet pose. `host` avance dans la liste a chaque refus.
bool one(uint64_t raw, const std::wstring& path, const uint64_t* hosts, size_t count, size_t& host, size_t need, Slot& s, V at, V lo, V hi, Object* o, std::string* why) {
    using namespace box3d::load;
    uint32_t handle = 0;
    if (!openFile(raw, path, &handle, why)) return false;
    for (bool kept = stillOurs(s.swap) && s.swap.raw == handle; kept || host < count; kept = false) {
        if (!kept) {
            s.swap = Swap{};
            const uint64_t h = hosts[host++];
            if (!swapIn(&h, 1, handle, &s.swap, why)) continue;
        }
        // Sa taille ne peut pas etre agrandie : il disparaitrait de l'ecran par moments. Un autre, tant qu'il en reste assez.
        if (!resize(s, lo, hi) && host + need < count) {
            for (int i = 0; i < 10 && !swapOut(s.swap); ++i) WAIT(50);
            continue;
        }
        const bool ok = loadModel(s.swap.model, 12000);
        if (!ok) *why = "modele pas charge";
        const Vector3 w = out(at);
        for (int go = 0; ok && go < 2; ++go)
            if (vspawn::object(s.swap.model, w, o, why) && exists(*o)) return true;
        logf("theatre : support %016llX refuse (%s)", (unsigned long long)s.swap.model, why->c_str());
        vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, s.swap.model);
        for (int i = 0; i < 10 && !swapOut(s.swap); ++i) WAIT(100);
        shrink(s);
    }
    return false;
}
bool swapBack(Slot& s) {  // rend le modele du jeu et sa taille ; faux tant qu'il est encore charge
    if (!box3d::load::swapOut(s.swap)) return false;
    shrink(s);
    return true;
}
bool build(std::vector<Object>& all, std::string* why) {
    uint64_t raw = 0;
    if (!g_plan.ready()) { *why = "carte illisible"; return false; }
    if (!box3d::load::verify(&raw, why)) return false;
    const size_t np = g_plan.parts.size(), nl = g_plan.leaves.size();
    if (g_slotsOf != g_loaded) {  // restes d'une autre carte
        for (Slot& s : g_slots) if (s.swap.model && !swapBack(s)) g_left.push_back(s);
        g_slots.clear(), g_slotsOf = g_loaded;
    }
    g_slots.resize(np + nl);
    g_leaves.assign(nl, Object{});
    size_t host = 0, leafHost = 0, doors = 0;
    const auto settle = [&](const Object& o, V at) {
        all.push_back(o);
        vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, o, TRUE, TRUE);
        vh::invoke<void>(id::SET_ENTITY_VISIBLE, o, TRUE);
        vh::invoke<void>(id::FREEZE_ENTITY_POSITION, o, TRUE);
        vh::invoke<void>(id::SET_ENTITY_LOD_DIST, o, 400);
        place(o, at, 0.f);
    };
    // Le morceau du depart d'abord : c'est lui qui porte le joueur.
    std::vector<size_t> order(np);
    for (size_t k = 0; k < np; ++k) order[k] = k;
    std::sort(order.begin(), order.end(), [](size_t a, size_t b) { return flat(g_plan.parts[a].at, g_plan.start) < flat(g_plan.parts[b].at, g_plan.start); });
    for (const size_t k : order) {
        const Part& p = g_plan.parts[k];
        progress::set(progress::MAP, float(all.size()) / float(np) * 0.9f, fmt(T("Morceaux de la carte %d/%d", "Map pieces %d/%d"), int(all.size()) + 1, int(np)));
        Object o;
        if (!one(raw, g_stem + partFile(int(k)), kHosts, std::size(kHosts), host, np - all.size() + 2, g_slots[k], p.at, p.lo, p.hi, &o, why)) { *why = fmt("morceau %d : ", int(k)) + *why; return false; }
        settle(o, p.at);
    }
    for (size_t k = 0; k < nl; ++k) {  // sans une porte, on joue quand meme
        const Leaf& l = g_plan.leaves[k];
        progress::set(progress::MAP, 0.9f + 0.1f * float(k) / float(nl), fmt(T("Portes %d/%d", "Doors %d/%d"), int(k) + 1, int(nl)));
        Object o;
        if (!one(raw, g_stem + leafFile(l.id), kLeafHosts, std::size(kLeafHosts), leafHost, nl - k + 2, g_slots[np + k], l.hinge, l.lo, l.hi, &o, why)) { logf("theatre : porte %d absente (%s)", l.id, why->c_str()); continue; }
        settle(o, l.hinge);
        g_leaves[k] = o, ++doors;
    }
    int balls = 0, cards = 0;
    for (const Slot& s : g_slots) cards += s.card.at != 0, balls += s.card.ball;
    logf("theatre : %zu morceaux et %zu portes sur %zu poses, %d tailles agrandies (%d avec la sphere)", np, doors, nl, cards, balls);
    return true;
}
void release() {  // apres la suppression des objets ; attend le dechargement
    using namespace box3d::load;
    g_left.erase(std::remove_if(g_left.begin(), g_left.end(), swapBack), g_left.end());
    if (g_slots.empty()) return;
    g_leaves.clear();
    for (Slot& s : g_slots) if (s.swap.model) vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, s.swap.model);
    size_t left = 1;
    for (const uint64_t stop = now() + kUnloadMs; left && now() < stop; WAIT(100)) {
        left = 0;
        for (Slot& s : g_slots) {
            left += !swapBack(s);
        }
    }
    logf("theatre : retire, %zu modeles encore en memoire", left);
    if (!left) g_slots.clear();
}

// ---- en jeu ----
// Une porte verrouillee coupe les chemins : une salle fermee n'a donc jamais de zombies. Parmi les salles ouvertes, celle du joueur
// et ses voisines d'abord ; hors de l'ecran si possible, sinon derriere un mur.
bool spawn(Vector3 player, Vector3* to, bool shown) {  // shown : il sort du sol, il peut donc apparaitre a l'ecran
    const uint64_t t = now();
    const V me2 = feet(player);
    const Vector3 eye{player.x, player.y, player.z + 0.7f};
    std::vector<size_t> ok[2];
    size_t spare = SIZE_MAX;
    float spareD = 0;
    for (size_t k = 0; k < g_plan.exits.size(); ++k) {
        if (t - g_used[k] < 4000) continue;
        const V e = g_plan.at(g_plan.exits[k]);
        const float d = g_plan.walk(e, me2);
        if (d >= kFar || d < 7.f) continue;
        if (spare == SIZE_MAX || std::fabs(d - 25.f) < std::fabs(spareD - 25.f)) spare = k, spareD = d;
        if (d < 11.f || d > 50.f) continue;
        const Vector3 w = out({e.x, e.y, e.z + 1.2f});
        if (shown || !seen(w)) ok[0].push_back(k);
        else if (perks::blocked(eye, w) && !g_plan.sees(e, me2)) ok[1].push_back(k);
    }
    const std::vector<size_t>& list = ok[0].empty() ? ok[1] : ok[0];
    const size_t k = list.empty() ? spare : list[size_t(g_rng()) % list.size()];
    if (k == SIZE_MAX) return false;
    g_used[k] = t;
    V e = g_plan.at(g_plan.exits[k]);
    e.z += 0.15f;
    *to = out(e);
    return true;
}
void openGate(int gate, int side) {
    if (gate < 0 || gate >= int(g_plan.prices.size()) || g_plan.isOpen(gate)) return;
    g_plan.unlock(gate, side);
    if (side > 0) g_sides |= 1u << gate;
    for (size_t k = 0; k < g_doors.size(); ++k)
        if (g_plan.leaves[k].gate == gate) g_doors[k].goal = Door::turn(g_plan.leaves[k], side);
}
void doors(uint64_t t) {
    if (g_leaves.empty() || g_doorsAt == t) return;
    const float dt = g_doorsAt ? float(t - g_doorsAt) / 1000.f : 0.f;
    g_doorsAt = t;
    static std::vector<V> who;
    who.clear();
    for (size_t k = 0; k < g_leaves.size() && k < g_doors.size(); ++k) {
        if (!g_leaves[k].valid()) continue;
        Door& d = g_doors[k];
        const Leaf& l = g_plan.leaves[k];
        const bool moved = d.step(dt);
        if (moved) place(g_leaves[k], l.hinge, d.angle);
        // En mouvement, elle ne pousse personne. Arrivee, elle redevient dure des que plus personne n'est dedans.
        bool solid = !moved;
        if (solid && !g_solid[k]) {
            if (who.empty()) {
                const Ped p = me();
                if (exists(p)) who.push_back(feet(coords(p)));
                for (const Zombie& z : g_z) if (!z.dead && exists(z.ped)) who.push_back(feet(coords(z.ped)));
            }
            for (const V& p : who) solid = solid && (std::fabs(p.z - l.hinge.z - l.lo.z) > 2.f || Door::away(l, d.angle, p) > 0.55f);
        }
        if (solid == (g_solid[k] != 0)) continue;
        g_solid[k] = solid;
        vh::invoke<void>(id::SET_ENTITY_COLLISION, g_leaves[k], solid ? TRUE : FALSE, TRUE, FALSE);
    }
}
void lights(float power, uint64_t t) {
    for (size_t k = 0; k < g_plan.lamps.size(); ++k) {
        const Lamp& l = g_plan.lamps[k];
        float force = power * l.range / 9.f;
        if (k < g_plan.glows.size()) force *= flicker::level(g_plan.glows[k].mode, uint32_t(k), t) * float(g_plan.glows[k].level) / 100.f;
        if (force < 0.01f) continue;
        vh::invoke<void>(box3d::kDrawLightWithRange, Vector3{l.x + kX, l.y + kY, l.z + kZ}, int(l.r), int(l.g), int(l.b), l.range, force);
    }
}
void watch(Vector3 c) {  // retient ou le joueur tient debout, pour l'y remettre s'il tombe
    const V f = feet(c);
    const int k = g_plan.find(f, true, 0.5f, 0.5f);
    if (k >= 0) g_last = g_plan.at(k), g_haveLast = true;
}
std::vector<Vector3> views() {  // une ou deux places par salle, a hauteur d'yeux
    std::vector<Vector3> r;
    std::vector<int> n(32, 0);
    for (const int32_t e : g_plan.exits) {
        const Node& a = g_plan.nodes[size_t(e)];
        if (a.room < 0 || a.room >= 32 || ++n[size_t(a.room)] > 3 || n[size_t(a.room)] == 2) continue;  // la 1re et la 3e : loin l'une de l'autre
        const V v = g_plan.at(e);
        r.push_back(out({v.x, v.y, v.z + 1.65f}));
    }
    return r;
}
V back() { return g_haveLast ? g_last : g_plan.start; }

}  // namespace theatre
