// Carte construite par le mod, dans le ciel (plan et chemins : skyplan.h). Inclus dans zombie.cpp apres perks.h.
//   teleport()  a la place de teleportTo : pose le batiment la premiere fois, ne lache le joueur que sur un sol solide
//   spawn()     apparitions aux points 'Z' du plan, jamais ailleurs
//   drive()     a la place de l'IA de deplacement du jeu, qui ne connait pas ces murs
//   end()       a l'arret, une fois le joueur revenu a terre
#pragma once
#include "theatre.h"
namespace sky {

// (ped, bloc de 80 octets : position 16, allure, duree max ms, bool, glissade, cap, entite 16, point regarde 16) : marche droit
// devant, sans les chemins du jeu. Lu dans le jeu (44E7260) et dans ses scripts.
constexpr uint64_t kGoStraight = 0xB0E190742894A84Bull;

constexpr uint64_t kGettingUp = 0x0D0FF113D58B1E2Aull;  // IS_PED_GETTING_UP

constexpr const wchar_t* kFiles[KINDS] = {L"undead_map_dalle.zdr", L"undead_map_mur4.zdr", L"undead_map_mur12.zdr",
                                          L"undead_map_tuyaux.zdr", L"undead_map_cadre.zdr", L"undead_map_pilier.zdr",
                                          L"undead_map_caisses.zdr", L"undead_map_lampe.zdr", L"undead_map_banc.zdr"};
// Objets du jeu remplaces : tous plus grands que les morceaux. D'abord des etages de batiment, sinon grues et bateaux.
constexpr uint64_t kHosts[] = {0xFED7FCCFD00596B0ull /* mint_nm33_aph1b_floor_01a */, 0x4E38DD29BBA087C8ull /* _02a */,
                               0x8023D062B6778FDBull /* _05a */,                      0x50E8D6B3C5ACBC3Eull /* _06a */,
                               0x74323060037C42C2ull /* _03a */,                      0xDC3DD637926F7134ull /* _07a */,
                               0x33A42572C3068EA6ull /* prefab_am_cargo_ship_s_details_01 */,
                               0xAA8C5D36058BDA10ull /* prop_am_crane_port_02f */,     0x6F695F4FC7D180A4ull /* prop_am_crane_port_02d */,
                               // assez grands pour le decor seulement
                               0x1BF9C7950D5DD3CEull /* mint_nm33_aph1b_floor_04a */, 0x98AD2E14362E90F4ull /* prop_am_construction_lift_base_01a */,
                               0xA828CBF8B1290479ull /* prefab_am_canopy_01 */};
constexpr size_t kBigHosts = 9;  // les premiers portent aussi les murs et le sol
constexpr const wchar_t *kFlag = L"ZOMBIEMODE_CARTE", *kBackFlag = L"ZOMBIEMODE_CARTE_RETOUR";
constexpr uint64_t kIsClimbing = 0xB74019DCAC1734B0ull, kIsVaulting = 0x0A8CF4A1EE838F2Eull;  // IS_PED_CLIMBING, IS_PED_VAULTING
constexpr float kLight[] = {3.f, 6.f, 12.f, 25.f, 50.f};
constexpr int kLights = int(sizeof(kLight) / sizeof(*kLight));

box3d::load::Swap g_swap[KINDS];
std::vector<Object> g_objs;
bool g_want = false, g_ready = false, g_failed = false;
int g_light = 2, g_falls = 0, g_lifts = 0;
float g_lowest = 9.f;
uint64_t g_fellAt = 0;
Grid g_grid;
struct Exit { P2 at; uint64_t used = 0; };
std::vector<Exit> g_exits;

// ---- vent ----
// Dehors, a 1500 m, le vent du jeu secoue les cheveux. SET_WIND_SPEED ne peut que l'augmenter : le jeu garde le plus fort des
// deux (B0D592). Le vent vient de la meteo : chaque type a une vitesse mini (+8), maxi (+C) et une agitation (+14), melangees a
// chaque image (6E7820). A zero tant qu'on est dans la carte, pour les types en cours ; rendues ensuite.
namespace wind {
constexpr uint64_t kRead = 0x6E7820, kTable = 0xAB45EB8, kNow[] = {0xAB46190, 0xAB46194, 0xAB461B0};  // en cours, suivant, force
constexpr uint8_t kReadCode[] = {0x89, 0xC9, 0x48, 0x8B, 0x05, 0x8F, 0xE6, 0x45, 0x0A, 0x48, 0x6B, 0xC9, 0x38, 0x48, 0x8B, 0x44, 0x08, 0x28,
                                 0xC5, 0xFA, 0x10, 0x48, 0x08, 0xC5, 0xFA, 0x10, 0x40, 0x0C, 0xC5, 0xFA, 0x5C, 0xC1, 0xC4, 0xE2, 0x71, 0x99};
constexpr uint64_t GET_WIND_SPEED = 0xFBEEAF5B004818B1ull;
constexpr int kFields[] = {2, 3, 5};  // en floats
// Les cheveux et les tissus suivent un autre calcul : vent au sol, vent d'altitude (a fond a 1500 m) et tourbillons,
// le tout fois un multiplicateur. Le jeu a un interrupteur sans vent pour les deux premiers, le multiplicateur coupe le reste.
constexpr uint64_t kLoadScale = 0x546E2CC, kTestOff = 0x546E499, kScale = 0xAB49E84, kOff = 0x9FEFFB3, kLow = 0x9FEFFD4, kHigh = 0x9FEFFD8, kUsed = 0x9FEFFD0;
constexpr uint8_t kLoadScaleCode[] = {0xC5, 0xFA, 0x10, 0x05, 0xB0, 0xBB, 0x6D, 0x05}, kTestOffCode[] = {0x80, 0x3D, 0x13, 0x1B, 0xB8, 0x04, 0x00, 0x75, 0x4D};
struct Kept { uint64_t at; float was[3]; };
std::vector<Kept> g_kept;
int g_ok = -1, g_highOk = -1;  // -1 pas encore verifie
bool g_highCut = false;
float g_scaleWas = 1;
uint8_t g_offWas = 0;
uint64_t g_next = 0, g_checkAt = 0;

bool ready(uint64_t img) { return img && readable(img + kRead, sizeof kReadCode) && !memcmp(reinterpret_cast<void*>(img + kRead), kReadCode, sizeof kReadCode); }
void calm(uint64_t img) {
    const uint64_t table = rd64(img + kTable);
    for (const uint64_t n : kNow) {
        const uint32_t i = rd32(img + n);
        if (!table || i >= 256) continue;  // -1 : aucun
        const uint64_t at = rd64(table + i * 0x38ull + 0x28);
        if (!at || !readable(at, 0x18)) continue;
        float* f = reinterpret_cast<float*>(at);
        if (std::find_if(g_kept.begin(), g_kept.end(), [&](const Kept& k) { return k.at == at; }) == g_kept.end()) {
            bool sane = true;
            for (const int k : kFields) sane = sane && std::isfinite(f[k]) && std::fabs(f[k]) < 1000.f;
            if (!sane) continue;
            g_kept.push_back({at, {f[kFields[0]], f[kFields[1]], f[kFields[2]]}});
        }
        for (const int k : kFields) if (f[k] != 0.f) f[k] = 0.f;
    }
}
bool same(uint64_t at, const uint8_t* code, size_t n) { return readable(at, n) && !memcmp(reinterpret_cast<void*>(at), code, n); }
bool readyHigh(uint64_t img) {
    return img && same(img + kLoadScale, kLoadScaleCode, sizeof kLoadScaleCode) && same(img + kTestOff, kTestOffCode, sizeof kTestOffCode) &&
           readable(img + kScale, 4) && readable(img + kOff, 0x30);
}
void calmHigh(uint64_t img) {
    float& scale = *reinterpret_cast<float*>(img + kScale);
    uint8_t& off = *reinterpret_cast<uint8_t*>(img + kOff);
    if (!g_highCut) {
        if (!std::isfinite(scale) || std::fabs(scale) > 100.f || off > 1) return;
        g_scaleWas = scale, g_offWas = off, g_highCut = true;
    }
    if (scale != 0.f) scale = 0.f;
    if (off != 1) off = 1;
}
void restoreHigh(uint64_t img) {
    if (!g_highCut) return;
    *reinterpret_cast<float*>(img + kScale) = g_scaleWas;
    *reinterpret_cast<uint8_t*>(img + kOff) = g_offWas;
    g_highCut = false;
    logf("carte : vent d'altitude rendu (x%.2f)", g_scaleWas);
}
float rdf(uint64_t p) { return readable(p, 4) ? *reinterpret_cast<float*>(p) : -1.f; }
void logHigh(uint64_t img, const char* when) {
    logf("carte : vent des cheveux %s : sol %.2f, altitude %.2f, multiplicateur %.2f", when, rdf(img + kLow), rdf(img + kHigh), rdf(img + kUsed));
}
void restore() {
    restoreHigh(vspawn::g_imgLo);
    for (const Kept& k : g_kept)
        if (readable(k.at, 0x18)) for (int i = 0; i < 3; ++i) reinterpret_cast<float*>(k.at)[kFields[i]] = k.was[i];
    if (!g_kept.empty()) logf("carte : vent rendu (%zu types de meteo)", g_kept.size());
    g_kept.clear();
    g_next = g_checkAt = 0;
}
void hold(uint64_t t) {  // la meteo peut changer en route
    if (t < g_next) return;
    g_next = t + 100;
    if (g_ok < 0) {
        g_ok = getGameVersion() == vspawn::kBuild && vspawn::imageRange() && ready(vspawn::g_imgLo);
        if (!g_ok) logf("carte : vent introuvable dans ce jeu, laisse tel quel");
        g_highOk = g_ok && readyHigh(vspawn::g_imgLo);
        if (g_ok && !g_highOk) logf("carte : vent d'altitude introuvable dans ce jeu, laisse tel quel");
    }
    if (!g_ok) return;
    if (g_highOk) {
        if (!g_highCut) logHigh(vspawn::g_imgLo, "avant");
        calmHigh(vspawn::g_imgLo);
        if (!g_highCut) g_highOk = 0, logf("carte : valeurs du vent d'altitude inattendues, laisse tel quel");
    }
    if (g_kept.empty()) {
        const float was = vh::invoke<float>(GET_WIND_SPEED);
        calm(vspawn::g_imgLo);
        if (!g_kept.empty()) logf("carte : vent coupe (il soufflait a %.1f)", was), g_checkAt = t + 3000;
        return;
    }
    calm(vspawn::g_imgLo);
    if (g_checkAt && t > g_checkAt) logf("carte : vent relu apres 3 s : %.2f", vh::invoke<float>(GET_WIND_SPEED)), g_highOk ? logHigh(vspawn::g_imgLo, "apres 3 s") : void(), g_checkAt = 0;
}
}  // namespace wind

bool isRoom(const Zone& z) { return !z.map && z.name.compare(0, strlen(kName), kName) == 0 && std::fabs(z.pos.z - kFloor) < 5.f && inside({z.pos.x, z.pos.y}); }
bool is(const Zone& z) { return isRoom(z) || theatre::is(z); }
bool on() { return g_ready; }
bool level() { return g_ready && !theatre::g_big; }  // un seul sol, tout plat
bool holds(Vector3 v) { return g_want && theatre::g_big ? theatre::inside(v, 3.f) : g_want && inside({v.x, v.y}, 3.f) && std::fabs(v.z - kFloor) < 15.f; }
void addRoom() {
    for (const Zone& z : g_zones) if (isRoom(z)) return;
    Zone z;
    z.name = kZoneName;
    z.pos = {kX, kY, kFloor};
    z.radius = kRadius;
    g_zones.push_back(z);
}
void addZone() { addRoom(), theatre::scan(); }
bool ground(float x, float y, float fromZ, float* z) {  // les fonctions de sol du jeu ignorent peut-etre ces objets
    if (g_ready && theatre::g_big) return theatre::ground(x, y, fromZ, z);
    if (!g_ready || fromZ < kFloor - 1.f || fromZ > kFloor + 60.f || !inside({x, y})) return false;
    *z = kFloor;
    return true;
}
void reset(const Zone& z) {  // fibre principale, au lancement
    g_want = is(z);
    theatre::g_big = theatre::is(z);  // deja regle par theatre::prepare, qui a lu la carte
    if (theatre::g_big) theatre::reset();
    g_ready = g_failed = false;
    g_falls = 0, g_fellAt = 0;
    g_exits.clear();
    for (const P2& p : cells('Z')) g_exits.push_back({p});
}

void remember() {
    std::wstring v;
    for (const Object& o : g_objs) {
        wchar_t s[48];
        swprintf_s(s, L"%llx,%llx;", o.a, o.b), v += s;
    }
    SetEnvironmentVariableW(kFlag, v.empty() ? nullptr : v.c_str());
    wchar_t b[96];
    swprintf_s(b, L"%.2f,%.2f,%.2f,%.3f", g_returnPos.x, g_returnPos.y, g_returnPos.z, g_returnHeading);
    SetEnvironmentVariableW(kBackFlag, v.empty() || !g_haveReturn ? nullptr : b);
}
void settle(const Object& o, const Piece& p) {
    g_objs.push_back(o);
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, o, TRUE, TRUE);
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, o, TRUE);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, o, TRUE);
    vh::invoke<void>(id::SET_ENTITY_LOD_DIST, o, 300);
    box3d::Pose q{};
    q.pos = {p.x, p.y, p.z};
    q.rot = {0, 0, p.heading / 57.29578f};
    boxw::place(o, q);
}
bool put(uint64_t model, const Piece& p, std::string* why) {
    Object o;
    if (!vspawn::object(model, Vector3{p.x, p.y, p.z}, &o, why) || !exists(o)) return false;
    settle(o, p);
    return true;
}
// Un modele par sorte de morceau. Un objet du jeu qui ne se laisse pas remplacer ou creer : le suivant.
bool build(std::string* why) {
    if (theatre::g_big) {
        const bool ok = theatre::build(g_objs, why);
        remember();
        return ok;
    }
    using namespace box3d::load;
    const std::vector<Piece> all = pieces();
    uint64_t raw = 0;
    if (!verify(&raw, why)) return false;
    size_t host = 0;
    for (int k = 0; k < KINDS; ++k) {
        progress::set(progress::MAP, size_t(k), size_t(KINDS), T("Morceaux de la carte", "Map pieces"));
        uint32_t file = 0;
        if (!openFile(raw, g_dir + L"\\ZombieMode\\boite3d\\" + kFiles[k], &file, why)) {
            if (k <= WALL12) return false;
            logf("carte : %s", why->c_str());
            continue;
        }
        std::vector<Piece> mine;
        for (const Piece& p : all) if (p.kind == k) mine.push_back(p);
        bool done = mine.empty();
        const bool decor = k > WALL12;
        for (bool kept = stillOurs(g_swap[k]) && g_swap[k].raw == file; !done && (kept || host < (decor ? std::size(kHosts) : kBigHosts)); kept = false) {
            if (!kept) {
                g_swap[k] = Swap{};
                const uint64_t h = kHosts[host++];
                if (!swapIn(&h, 1, file, &g_swap[k], why)) { logf("carte : %s", why->c_str()); continue; }
            }
            const bool ok = loadModel(g_swap[k].model, 5000);
            if (!ok) *why = "modele pas charge";
            if (ok && put(g_swap[k].model, mine[0], why)) { done = true; break; }
            logf("carte : support %016llX refuse (%s)", (unsigned long long)g_swap[k].model, why->c_str());
            vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, g_swap[k].model);
            for (int i = 0; i < 10 && !swapOut(g_swap[k]); ++i) WAIT(100);
        }
        if (!done && !decor) return false;
        if (!done) logf("carte : decor %ls absent (%s)", kFiles[k], why->c_str());
        std::vector<Piece> again;
        for (size_t i = 1; done && i < mine.size(); i += 8) {
            const size_t n = std::min<size_t>(8, mine.size() - i);
            Vector3 at[8];
            Object made[8];
            for (size_t j = 0; j < n; ++j) at[j] = Vector3{mine[i + j].x, mine[i + j].y, mine[i + j].z};
            vspawn::objects(g_swap[k].model, at, n, made);
            for (size_t j = 0; j < n; ++j)
                if (made[j].valid() && exists(made[j])) settle(made[j], mine[i + j]);
                else again.push_back(mine[i + j]);
        }
        mine = again;
        for (size_t i = 0; done && i < mine.size(); ++i) {
            if (put(g_swap[k].model, mine[i], why) || put(g_swap[k].model, mine[i], why)) continue;
            if (!decor) return false;
            logf("carte : un decor %ls manque (%s)", kFiles[k], why->c_str());
        }
        remember();
    }
    logf("carte : %zu morceaux poses", g_objs.size());
    return true;
}

void hold(const Ped& p, Vector3 v, float heading) {
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, TRUE);
    vh::invoke<void>(id::SET_ENTITY_COORDS, p, v, FALSE, FALSE, FALSE, FALSE, -1.0f);
    vh::invoke<void>(id::SET_ENTITY_HEADING, p, heading);
    vh::invoke<void>(id::SET_ENTITY_VELOCITY, p, Vector3{});  // l'elan d'une chute le ferait retraverser le sol
}
void fail(const std::string& why) {  // le joueur reste fige : stopMode le ramene a terre
    g_failed = true;
    g_ready = false;
    logf("carte : %s ; retour a terre", why.c_str());
    notify(T("La carte n'a pas pu \xC3\xAAtre construite (voir ZombieMode.log).", "The map could not be built (see ZombieMode.log)."));
    stopMode("carte pas construite");
}
void teleport(Vector3 v, float heading) {  // worker
    const Ped p = me();
    if (!exists(p) || g_failed) return;
    g_loading = true;
    float foot = kFloor;
    if (theatre::g_big) {
        const int k = theatre::g_plan.find(theatre::in(v), true, 3.f, 2.f);  // en coop, chacun autour du depart
        if (k >= 0) v = theatre::out(theatre::g_plan.at(k));
        foot = v.z;
    }
    v.z = foot + 0.1f;
    hold(p, v, heading);
    std::string why;
    if (!g_ready) {
        const uint64_t at = now();
        if (!build(&why)) {
            fail(why.empty() ? "creation refusee" : why);
            g_loading = false;
            return;
        }
        g_ready = true;
        logf("carte : construite en %.1f s", double(now() - at) / 1000.0);
    }
    progress::set(progress::FLOOR, 0.f, T("Sol de la carte", "Map floor"));
    for (int tries = 1;; ++tries) {
    bool floor = false;  // les collisions arrivent un peu apres l'objet
    for (const uint64_t stop = now() + 4000; !floor && now() < stop; WAIT(50)) {
        Vector3 hit{};
        floor = perks::ray(Vector3{v.x, v.y, foot + (theatre::g_big ? 1.2f : 2.5f)}, Vector3{v.x, v.y, foot - 2.f}, &hit, nullptr) && std::fabs(hit.z - foot) < 0.4f;
    }
    hold(p, v, heading);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, FALSE);
    WAIT(700);
    const float z = coords(p).z;
    logf("carte : sol %s, joueur a %.2f m au-dessus", floor ? "trouve" : "pas trouve par le rayon", z - foot);
    if (z >= foot - 0.3f) break;
    hold(p, v, heading);
    if (tries >= 4) { fail("le sol ne porte pas le joueur"); break; }
    if (theatre::g_big && tries >= 2) v = theatre::out(theatre::g_plan.start), foot = v.z, v.z += 0.1f;  // cet endroit ne tient pas
    WAIT(500);
    }
    if (g_cover && !g_failed) hold(p, v, heading);  // l'ecran reste jusqu'a la fin du chargement
    g_loading = g_cover && !g_failed;
}

void end() {  // worker, le joueur est revenu a terre
    using namespace box3d::load;
    g_want = g_ready = g_failed = false;
    wind::restore();
    if (g_lifts) logf("carte : %d zombies remis sur le sol, le plus bas a %.2f m", g_lifts, g_lowest);
    g_lifts = 0, g_lowest = 9.f;
    if (g_objs.empty() && theatre::g_slots.empty() && std::none_of(std::begin(g_swap), std::end(g_swap), [](const Swap& s) { return s.model != 0; })) return;
    for (const Object& o : g_objs) if (exists(o)) deleteEntity(o);
    g_objs.clear();
    remember();
    theatre::release();
    for (Swap& s : g_swap) if (s.model) vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, s.model);
    int left = KINDS;
    for (const uint64_t stop = now() + kUnloadMs; left && now() < stop; WAIT(100)) {
        left = 0;
        for (Swap& s : g_swap) left += !swapOut(s);
    }
    logf("carte : retiree%s", left ? fmt(", %d modeles encore en memoire", left).c_str() : "");
}
void recover() {  // mod recharge en pleine partie : le joueur d'abord, le sol ensuite
    static wchar_t v[32767];
    const DWORD n = GetEnvironmentVariableW(kFlag, v, 32767);
    if (!n || n >= 32767) return;
    std::vector<Object> old;
    for (const wchar_t* p = v; *p && wcschr(p, L';'); p = wcschr(p, L';') + 1) {
        Object o;
        if (swscanf_s(p, L"%llx,%llx", &o.a, &o.b) != 2) break;
        old.push_back(o);
    }
    wchar_t b[96] = {};
    Vector3 at{};
    float h = 0;
    const bool back = GetEnvironmentVariableW(kBackFlag, b, 96) && swscanf_s(b, L"%f,%f,%f,%f", &at.x, &at.y, &at.z, &h) == 4;
    SetEnvironmentVariableW(kFlag, nullptr);
    SetEnvironmentVariableW(kBackFlag, nullptr);
    post([old, back, at, h] {
        const Ped p = me();
        if (exists(p) && coords(p).z > kFloor - 50.f) {
            if (!back) return;  // nulle part ou le ramener : le batiment reste
            teleportTo(at, h);
        }
        for (const Object& o : old) if (o.valid() && exists(o)) deleteEntity(o);
        logf("carte : retiree apres un rechargement");
    });
}

// ---- zombies ----
// Point d'apparition : pas visible du joueur, pas a cote de lui, pas utilise a l'instant. Faux : attendre un peu.
bool spawn(Vector3 player, Vector3* out, bool shown) {
    if (theatre::g_big) return theatre::spawn(player, out, shown);
    const uint64_t t = now();
    const P2 me2{player.x, player.y};
    std::vector<Exit*> ok;
    Exit* far_ = nullptr;
    for (Exit& e : g_exits) {
        if (t - e.used < 900) continue;
        const float d = g_grid.walk(e.at, me2);
        if (d >= Grid::kFar) continue;
        if (!far_ || d > g_grid.walk(far_->at, me2)) far_ = &e;
        if (d > 10.f && (shown || !(g_grid.sees(e.at, me2) && seen(Vector3{e.at.x, e.at.y, kFloor + 1.f})))) ok.push_back(&e);
    }
    Exit* e = ok.empty() ? far_ : ok[size_t(g_rng()) % ok.size()];
    if (!e || g_grid.walk(e->at, me2) < 5.f) return false;
    e->used = t;
    *out = {e->at.x + frand(-0.9f, 0.9f), e->at.y + frand(-0.9f, 0.9f), kFloor + 0.2f};
    return true;
}
void walkTo(const Ped& p, Vector3 from, Vector3 to, float pace) {
    struct Args {
        float x, y, z, w, pace;
        int ms;
        uint32_t flag;
        float slide, heading;
        uint32_t entity[4], pad[3];
        float look[4];
    } a{};
    static_assert(sizeof(Args) == 80 && offsetof(Args, heading) == 0x20 && offsetof(Args, look) == 0x40, "bloc lu dans le jeu");
    a.x = to.x, a.y = to.y, a.z = theatre::g_big ? to.z : kFloor, a.pace = pace, a.ms = -1, a.slide = 0.1f;
    a.heading = std::atan2(-(to.x - from.x), to.y - from.y);
    uint64_t cells10[10];
    memcpy(cells10, &a, 80);
    nativeInit(kGoStraight);
    nativePush64(p.a), nativePush64(p.b);
    for (uint64_t c : cells10) nativePush64(c);
    nativeCall();
}
float pace(const Zombie& z) { return z.species >= 0 ? 3.f : z.runner ? 2.f : 1.f; }

void relocate(Zombie& z, Vector3 player, uint64_t t) {
    Vector3 v;
    if (!spawn(player, &v)) return;
    static int logs = 0;
    if (++logs <= 40) { const Vector3 c = coords(z.ped); logf("carte : ennemi %u bloque en %.1f, %.1f, %.1f, remis a une apparition", unsigned(z.zid), c.x, c.y, c.z); }
    vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, z.ped, FALSE, FALSE);
    vh::invoke<void>(id::SET_ENTITY_COORDS, z.ped, v, FALSE, FALSE, FALSE, FALSE, -1.0f);
    z.stall = rules::Stall{};
    z.pushes = 0, z.cutSince = 0, z.nextTask = 0, z.engaged = false, z.pushAt = t;
}
// Un tour de decision pour un zombie vivant. En ligne droite et tout pres : il attaque ; sinon il suit le chemin.
void drive(Zombie& z, const Ped& prey, Vector3 at, Vector3 c, uint64_t t) {
    if (z.hitAt || z.rise) return;  // il attaque, ou il sort du sol (zanims.h)
    const P2 a{at.x, at.y}, b{c.x, c.y};
    const float d = gap(a, b);
    const bool fights = gameCombat(z.species), near_ = theatre::g_big ? theatre::sees(at, c) : g_grid.sees(a, b);
    if (z.engaged) {
        if (d < (z.species >= 0 ? 3.5f : 3.2f) && near_) {
            if (t >= z.nextTask) {
                if (!vh::invoke<bool>(id::IS_PED_IN_COMBAT, z.ped, prey)) vh::invoke<void>(id::TASK_COMBAT_PED, z.ped, prey, 0u, 0, 0, 0);
                z.nextTask = t + 2500;
            }
            return;
        }
        vh::invoke<void>(id::CLEAR_PED_TASKS, z.ped, FALSE, FALSE);  // Â« IMMEDIATELY Â» coupe l'animation net : le corps saute
        z.engaged = false, z.nextTask = 0;
    }
    if (fights && d < (z.species >= 0 ? 2.4f : 2.2f) && near_) {
        vh::invoke<void>(id::TASK_COMBAT_PED, z.ped, prey, 0u, 0, 0, 0);
        z.engaged = true, z.nextTask = t + 2500;
        z.stall.level = 0;
        return;
    }
    if (z.species < 0 && !fights && d < 1.2f && near_) return;  // contre sa proie : zanims.h le fait attaquer
    P2 to;
    if (theatre::g_big) {
        Vector3 v{};
        if (!theatre::next(at, c, &v)) {
            // Hors des cases connues, ou joueur perche hors d'atteinte : tout droit, puis remis a une apparition s'il y reste.
            v = {c.x, c.y, c.z - 0.95f};
            if (!z.cutSince) z.cutSince = t;
            if (t - z.cutSince > 6000 && theatre::g_plan.find(theatre::feet(at), true, 2.2f, 1.6f) < 0) return relocate(z, c, t);
        } else {
            z.cutSince = 0;
        }
        if (z.pushes >= 3 && z.stall.level == 2 && t - z.pushAt > 4000 && d > 6.f) return relocate(z, c, t);
        to = {v.x, v.y}, z.prey = v;
    } else {
        if (!g_grid.next(a, b, &to)) to = b;
        z.prey = {to.x, to.y, kFloor};  // pushToPrey pousse vers ce point
    }
    if (rules::stalled(z.stall, t, at.x, at.y, d, z.species >= 0 ? kBiteRange : 1.9f)) {
        static int logs = 0;
        if (++logs <= 60) logf("carte : ennemi %u immobile a %.1f m (hauteur %.2f), %s", unsigned(z.zid), d, at.z - (theatre::g_big ? z.prey.z : kFloor), z.stall.level == 2 ? "pousse par le mod" : "marche relancee");
        vh::invoke<void>(z.stall.level == 2 ? id::CLEAR_PED_TASKS_IMMEDIATELY : id::CLEAR_PED_TASKS, z.ped, FALSE, FALSE);
        z.nextTask = 0;
        if (z.stall.level == 2) z.pushAt = t, ++z.pushes;
    }
    if (z.stall.level == 2 && z.pushes < 3 && t - z.pushAt > 4000) z.stall.level = 0;  // il s'est degage
    if (t < z.nextTask && gap({z.way.x, z.way.y}, to) < 0.6f) return;
    walkTo(z.ped, at, z.prey, pace(z));
    z.way = z.prey;
    z.nextTask = t + 1500;
}

// ---- chaque image ----
// Un zombie debout a le milieu du corps vers 0,95 m. Plus bas, ses jambes sont dans le sol : releve aussitot, sans attendre que
// le jeu le fasse d'un coup. S'il retombe, il est tenu plus pres pendant 1,5 s pour ne pas osciller.
void lift(Zombie& z, uint64_t t) {
    if (z.dead || !exists(z.ped)) return;
    Vector3 c = coords(z.ped);
    const bool hound = z.species >= 0;
    float foot = kFloor;
    bool flat_ = true;
    if (theatre::g_big) {
        // Son sol est suivi d'une image a l'autre : meme enfonce de deux metres, on sait a quel etage il etait.
        theatre::V f = theatre::feet(c);
        if (hound) f.z += 0.95f - hounds::kStand * z.size;  // un chien est bien plus bas qu'un zombie
        int k = z.grounded && f.z < z.foot + 1.2f && f.z > z.foot - 12.f ? theatre::g_plan.find({f.x, f.y, z.foot}, false, 0.7f, 0.6f) : -1;
        if (k < 0) k = theatre::g_plan.find(f, false, 0.7f, 1.1f);
        if (k < 0) {  // hors des cases : il garde son dernier sol, sans quoi il tomberait
            if (!z.grounded || f.z > z.foot - 0.5f || f.z < z.foot - 12.f) return;
        } else {
            const theatre::Node& n = theatre::g_plan.nodes[size_t(k)];
            z.foot = n.z, z.grounded = true;
            for (int w = 0; w < 4; ++w) if (n.n[w] >= 0 && std::fabs(theatre::g_plan.nodes[size_t(n.n[w])].z - n.z) > 0.06f) flat_ = false;
        }
        foot = theatre::kZ + z.foot - (flat_ ? 0.f : 0.12f);  // sur une marche, la case donne le bord le plus haut
    }
    const float high = c.z - foot, normal = 0.92f;
    if (hound) {
        if ((theatre::g_big || (high > -4.f && inside({c.x, c.y}))) && !isDead(z.ped)) hounds::stand(z, flat_ ? foot : foot + 0.07f);
        return;
    }
    const float least = (theatre::g_big && flat_) || t - z.liftedAt < 1500 ? 0.84f : 0.72f;
    if (high >= least || (!theatre::g_big && (high < -4.f || !inside({c.x, c.y})))) return;
    if (isDead(z.ped)) return;
    // A terre : normal, sauf bien plus bas que le sol.
    if (high > -0.35f && (vh::invoke<bool>(id::IS_PED_RAGDOLL, z.ped) || vh::invoke<bool>(kGettingUp, z.ped))) return;
    static int logs = 0;
    if (t - z.liftedAt > 1500 && ++logs <= 40) logf("carte : ennemi %u enfonce (hauteur %.2f, %.1f s apres sa creation), remis sur le sol", unsigned(z.zid), high, double(t - z.born) / 1000.0);
    if (t - z.liftedAt > 1500) ++g_lifts;
    g_lowest = std::min(g_lowest, high);
    z.liftedAt = t;
    vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, z.ped, Vector3{c.x, c.y, foot + normal}, TRUE, TRUE, FALSE, -1.f);
    if (high < 0.6f) vh::invoke<void>(id::SET_ENTITY_VELOCITY, z.ped, Vector3{});  // il tombait
}
void frame(uint64_t t) {
    if (!g_ready) return;
    const Ped p = me();
    if (!exists(p)) return;
    const Vector3 c = coords(p);
    static const std::vector<P2> all = lamps();
    // Toutes, a chaque image : le jeu en accepte 384 et trie lui-meme celles qu'on voit. N'en garder que les plus proches
    // eteignait le fond des couloirs quand on s'eloignait.
    if (theatre::g_big) theatre::lights(kLight[g_light], t), theatre::doors(t);
    else for (const P2& l : all)
        vh::invoke<void>(box3d::kDrawLightWithRange, Vector3{l.x, l.y, kFloor + kHigh - 0.6f}, 255, 248, 235, 9.f, kLight[g_light]);
    if (running()) wind::hold(t);
    for (Zombie& z : g_z) lift(z, t);
    // Passe a travers le sol : remis au depart ; trois fois de suite (six au theatre), on arrete plutot que de le laisser tomber de si haut.
    // Escalader traverse les murs invisibles : coupe net, retour au dernier endroit ou il marchait.
    if (theatre::g_big && playing() && !g_loading && !isDead(p) && theatre::g_haveLast && (vh::invoke<bool>(kIsClimbing, p) || vh::invoke<bool>(kIsVaulting, p))) {
        static int logs = 0;
        if (++logs <= 20) logf("theatre : escalade coupee en %.1f %.1f %.1f", c.x, c.y, c.z);
        const Vector3 b = theatre::out(theatre::back());
        vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, p, FALSE, FALSE);
        vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, p, Vector3{b.x, b.y, b.z + 0.95f}, TRUE, TRUE, FALSE, -1.f);
        vh::invoke<void>(id::SET_ENTITY_VELOCITY, p, Vector3{});
        return;
    }
    if (theatre::g_big && playing() && !g_loading && !isDead(p)) theatre::watch(c);
    const float bottom = theatre::g_big ? theatre::kZ - 6.f : kFloor - 3.f;
    // Sous le sol sans rien dessous : inutile d'attendre qu'il soit tombe bien bas.
    float under = 0;
    const bool through = theatre::g_big && theatre::g_haveLast && c.z - 0.95f < theatre::kZ + theatre::g_last.z - 1.f && !theatre::ground(c.x, c.y, c.z, &under);
    const bool lost = through || theatre::g_big && !theatre::inside(c, 2.f) && c.z > theatre::kZ - 900.f && c.z < theatre::kZ + 300.f;  // passe par une fenetre
    if (!playing() || g_loading || isDead(p) || (!lost && c.z > bottom) || c.z < kFloor - 900.f) return;
    if (g_fellAt && t - g_fellAt < 1500) return;
    g_falls = g_fellAt && t - g_fellAt < 20000 ? g_falls + 1 : 1;
    g_fellAt = t;
    logf("carte : joueur passe sous le sol (%d), en %.1f %.1f %.1f", g_falls, c.x, c.y, c.z);
    const Vector3 home = theatre::g_big ? theatre::out(g_falls > 1 ? theatre::g_plan.start : theatre::back()) : Vector3{kX, kY, kFloor};
    hold(p, Vector3{home.x, home.y, home.z + 0.1f}, 0.f);
    if (g_falls >= (theatre::g_big ? 6 : 3)) fail("le joueur traverse le sol");
    else post([home] { if (g_ready) teleport(home, 0.f); });
}
std::vector<Vector3> views() { return theatre::g_big ? theatre::views() : std::vector<Vector3>{Vector3{kX, kY, kFloor + 1.7f}}; }
std::string lightValue() { return fmt("%d/%d", g_light + 1, kLights); }
void nextLight() { g_light = (g_light + 1) % kLights; }

}  // namespace sky
