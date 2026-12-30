// Boite mystere 3D : le vrai code du mod (zombie.cpp), avec un faux jeu et une position inventee.
// Solo, puis coop avec un vrai invite en reseau local.
#define BOX3D_GAMETEST
#define wmain menutest_main
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include "menutest.cpp"
#undef wmain

namespace {
uint64_t g_id;
std::vector<uint64_t> g_args;
std::unordered_map<uint64_t, int> g_calls;
Vector3 g_mePos{0, 0, 0}, g_lidAt, g_lidRot;
bool g_exists = true, g_climbs = false;
std::unordered_map<uint64_t, bool> g_visible;  // objet -> affiche
std::unordered_map<uint64_t, Vector3> g_at;
uint32_t g_held = 0;                            // machine Pack a Punch : arme en main, armes portees
std::set<uint32_t> g_carry;
bool g_canRemove = true, g_attachOk = true;
Entity g_attachedTo;
int g_clip = 30;
bool g_shooting = false;
std::unordered_map<uint64_t, bool> g_frozen;
int g_hp = 200, g_maxHp = 200, g_ammo = 90;     // atouts : vie, munitions
bool g_dead = false, g_reloading = false, g_clipOk = true;
std::vector<uint64_t> g_go;                     // carte du ciel : dernier ordre de marche
int g_wall = 0;                                 // 1 : quatre murs a 12 m autour de l'origine
Vector3 g_from, g_to;
uint64_t g_gone = 0;                            // objet efface par le jeu
int g_fail = 0, g_count = 0;
struct Played { uint64_t who; uint32_t dict, clip, mask; float phase, rate; int ms; uint64_t flags, task; };
std::vector<Played> g_played;                   // animations lancees
std::vector<uint64_t> g_order;                  // natives appelees, dans l'ordre
std::unordered_map<uint64_t, Vector3> g_zpos;   // zombies : position, vitesse, cap
std::unordered_map<uint64_t, float> g_zspeed, g_zhead;
int g_blows = 0, g_blowHp = 0;                  // coups recus par le joueur
bool g_plays = true, g_fights = false;
bool g_deletes = false, g_burns = false;       // chiens : le jeu efface vraiment, le chien est en feu
Vector3 g_pushed;                               // derniere vitesse donnee
std::vector<uint64_t> g_blast;                  // derniere explosion
void check(bool ok, const char* what) {
    ++g_count;
    if (!ok) ++g_fail, printf("RATE : %s\n", what);
}
}  // namespace
VH_API void nativeInit(uint64_t id) { g_id = id, g_args.clear(); }
VH_API void nativePush64(uint64_t v) { g_args.push_back(v); }
VH_API uint64_t* nativeCall() {
    static uint64_t r[16];
    memset(r, 0, sizeof r);
    ++g_calls[g_id];
    g_order.push_back(g_id);
    if (g_id == id::PLAYER_PED_ID) r[0] = r[1] = 1;
    else if (g_id == id::DOES_ENTITY_EXIST) r[0] = g_exists && !(g_gone && !g_args.empty() && g_args[0] == g_gone);
    else if (g_id == id::SET_ENTITY_VISIBLE && g_args.size() > 2) g_visible[g_args[0]] = (g_args[2] & 0xFF) != 0;
    else if (g_id == id::GET_ENTITY_COORDS) { const auto it = g_zpos.find(g_args[0]); memcpy(r, it == g_zpos.end() ? &g_mePos : &it->second, sizeof g_mePos); }
    else if (g_id == zanim::kPlay) {
        const auto* b = reinterpret_cast<const uint8_t*>(g_args[2]);
        Played a{g_args[0]};
        memcpy(&a.dict, b + 0x08, 4), memcpy(&a.clip, b + 0x0C, 4), memcpy(&a.phase, b + 0x10, 4), memcpy(&a.rate, b + 0x14, 4);
        memcpy(&a.mask, b + 0x1C, 4), memcpy(&a.ms, b + 0x28, 4), memcpy(&a.flags, b + 0x38, 8), memcpy(&a.task, b + 0x40, 8);
        g_played.push_back(a);
    }
    else if (g_id == zanim::kPlaying) r[0] = g_plays;
    else if (g_id == zanim::kFxLoopAt) r[0] = 77;
    else if (g_id == hounds::kFxLoopBone) r[0] = 78;
    else if (g_id == hounds::kFxLoaded) r[0] = 1;
    else if (g_id == hounds::kVelocity) { const Vector3 v{9.f, 12.f, 1.f}; memcpy(r, &v, sizeof v); }
    else if (g_id == id::SET_ENTITY_VELOCITY) memcpy(&g_pushed, &g_args[2], sizeof g_pushed);
    else if (g_id == zanim::kFxExists) r[0] = 1;
    else if (g_id == zanim::kSpeed) memcpy(r, &g_zspeed[g_args[0]], 4);
    else if (g_id == id::GET_ENTITY_HEADING && g_zhead.count(g_args[0])) memcpy(r, &g_zhead[g_args[0]], 4);
    else if (g_id == id::SET_ENTITY_HEADING && g_zhead.count(g_args[0])) memcpy(&g_zhead[g_args[0]], &g_args[2], 4);
    else if (g_id == id::IS_PED_IN_COMBAT) r[0] = g_fights;
    else if (g_id == id::APPLY_DAMAGE_TO_PED && g_args[0] == 1) ++g_blows, g_blowHp += int(g_args[2]);
    else if (g_id == id::SET_ENTITY_COORDS_NO_OFFSET && g_args.size() > 4) {
        memcpy(&g_at[g_args[0]], &g_args[2], sizeof(Vector3));
        if (g_args[0] == 3) memcpy(&g_lidAt, &g_args[2], sizeof g_lidAt);
    }
    else if (g_id == id::SET_ENTITY_ROTATION && g_args.size() > 4 && g_args[0] == 3) memcpy(&g_lidRot, &g_args[2], sizeof g_lidRot);
    else if (g_id == id::DELETE_PED && g_deletes) g_gone = *reinterpret_cast<uint64_t*>(g_args[0]);
    else if (g_id == id::IS_ENTITY_A_PED) r[0] = g_deletes;
    else if (g_id == id::IS_ENTITY_ON_FIRE) r[0] = g_burns;
    else if (g_id == id::START_ENTITY_FIRE) g_burns = true;
    else if (g_id == id::STOP_ENTITY_FIRE && g_args[0] != 1) g_burns = false;
    else if (g_id == id::ADD_EXPLOSION) g_blast = g_args;
    else if (g_id == id::GET_CURRENT_PED_WEAPON) *reinterpret_cast<uint32_t*>(g_args[2]) = g_held, r[0] = g_held != 0;
    else if (g_id == id::IS_PED_CARRYING_WEAPON) r[0] = g_carry.count(uint32_t(g_args[2]));
    else if (g_id == id::SET_CURRENT_PED_WEAPON) g_held = uint32_t(g_args[2]);
    else if (g_id == punch::kGetWeaponGuid) *reinterpret_cast<uint64_t*>(g_args[2]) = 77, r[0] = 1;
    else if (g_id == punch::kRemoveByGuid && g_canRemove) g_carry.erase(g_held), g_held = 0;
    else if (g_id == punch::kGetWeaponEntity) r[0] = r[1] = g_held ? 5000 + (g_held & 0xFF) : 0;
    else if (g_id == id::FREEZE_ENTITY_POSITION) g_frozen[g_args[0]] = (g_args[2] & 0xFF) != 0;
    else if (g_id == punch::kGetClip) *reinterpret_cast<int*>(g_args[2]) = g_clip, r[0] = 1;
    else if (g_id == id::GET_ENTITY_HEALTH) r[0] = uint64_t(g_hp);
    else if (g_id == id::GET_ENTITY_MAX_HEALTH) r[0] = uint64_t(g_maxHp);
    else if (g_id == id::SET_ENTITY_HEALTH) g_hp = int(g_args[2]);
    else if (g_id == id::SET_ENTITY_MAX_HEALTH) g_maxHp = int(g_args[2]);
    else if (g_id == id::IS_ENTITY_DEAD) r[0] = g_dead;
    else if (g_id == id::IS_WEAPON_VALID) r[0] = 1;
    else if (g_id == sky::kIsClimbing) r[0] = g_climbs;
    else if (g_id == perks::kIsReloading) r[0] = g_reloading;
    else if (g_id == perks::kMaxClip) r[0] = 30;
    else if (g_id == id::GET_PED_AMMO_TYPE_FROM_WEAPON) r[0] = 5;
    else if (g_id == id::GET_PED_AMMO_BY_TYPE) r[0] = uint64_t(g_ammo);
    else if (g_id == perks::kSetClip) { if (g_clipOk) g_clip = int(g_args[3]); r[0] = g_clipOk; }
    else if (g_id == id::GET_GROUND_Z_AND_NORMAL && g_wall) *reinterpret_cast<float*>(g_args[2]) = 0.f, r[0] = 1;
    else if (g_id == perks::kProbe && g_wall) memcpy(&g_from, &g_args[0], sizeof g_from), memcpy(&g_to, &g_args[2], sizeof g_to), r[0] = 1;
    else if (g_id == perks::kProbeResult && g_wall) {
        r[0] = 2;
        float best = 2.f;
        const Vector3 d{g_to.x - g_from.x, g_to.y - g_from.y, g_to.z - g_from.z};
        for (int k = 0; k < 4; ++k) {
            const float nx = k == 0 ? -1.f : k == 1 ? 1.f : 0.f, ny = k == 2 ? -1.f : k == 3 ? 1.f : 0.f;
            const float v = -(d.x * nx + d.y * ny), s = (12.f + g_from.x * nx + g_from.y * ny) / (v == 0.f ? 1e-9f : v);
            if (v <= 0.f || s < 0.f || s > 1.f || s >= best) continue;
            best = s;
            *reinterpret_cast<int*>(g_args[1]) = 1;
            *reinterpret_cast<Vector3*>(g_args[2]) = {g_from.x + d.x * s, g_from.y + d.y * s, g_from.z + d.z * s};
            *reinterpret_cast<Vector3*>(g_args[3]) = {nx, ny, 0};
        }
    }
    else if (g_id == sky::kGoStraight) g_go = g_args;
    else if (g_id == punch::kIsShooting) r[0] = g_shooting;
    else if (g_id == punch::kAttach) g_attachedTo = {g_args[2], g_args[3]};
    else if (g_id == punch::kIsAttachedTo) r[0] = g_attachOk && g_attachedTo.a == g_args[2];
    return r;
}

namespace {
using BP = box3d::Phase;
void wait(uint32_t ms) { boxw::st.phaseAt -= ms; }  // le temps passe d'un coup
size_t gifts() { const size_t n = g_jobs.size(); g_jobs.clear(); return n; }

void setBox(const box3d::Spot* s) {
    boxw::reset();
    boxw::spot = s;
    boxw::ready = true;
    boxw::base.a = boxw::base.b = 2, boxw::lid.a = boxw::lid.b = 3;
    g_jobs.clear();
}

void solo(const box3d::Spot& s) {
    setBox(&s);
    g_phase = ::Phase::Wave, g_round = 3, g_money = 1000;
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 1000, "pas assez d'argent : rien");
    g_money = 4000;
    g_mePos = {50, 0, 0};
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 4000, "trop loin : rien");
    g_mePos = {0, -1.4f, 0};
    boxw::frame(now());
    check(std::fabs(g_lidRot.x) < 0.012f, "couvercle ferme au repos");
    boxw::use();
    check(boxw::st.phase == BP::Rolling && g_money == 2500, "achat : 1500 retires une fois");
    boxw::use();
    check(g_money == 2500, "touche repetee : pas de second paiement");
    wait(5000);
    boxw::frame(now());
    check(g_lidRot.x < -1.2f, "couvercle ouvert pendant le tirage");
    check(gifts() == 0, "pas d'arme avant la touche");
    wait(1300);
    boxw::frame(now());
    check(boxw::st.phase == BP::Offer, "arme offerte");
    boxw::use();
    boxw::use();
    check(gifts() == 1 && boxw::st.taken, "arme donnee une seule fois");
    wait(1000);
    boxw::frame(now());
    check(boxw::st.phase == BP::Closed, "boite refermee");
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 2500, "pas avant 5 manches");
    g_round = 8;
    boxw::use();
    check(boxw::st.phase == BP::Rolling && g_money == 1000, "de nouveau a la manche 8");
    wait(6300), boxw::frame(now());
    wait(12100), boxw::frame(now());
    check(boxw::st.phase == BP::Closing && !boxw::st.taken && gifts() == 0, "pas prise a temps : perdue");
    wait(1000), boxw::frame(now());
    g_exists = false;
    boxw::frame(now());
    g_exists = true;
    check(!boxw::inWorld() && g_jobs.size() == 1 && boxw::st.nextRound == 13, "boite effacee par le jeu : reposee, meme delai");
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 1000, "boite absente : pas d'achat");
    boxw::end();
    check(!boxw::base.valid() && !boxw::lid.valid(), "arret : plus aucun objet");
    g_jobs.clear();
}

// Son du paiement : boite_musique.wav si le joueur l'a, sinon le notre.
void musicTest() {
    namespace fs = std::filesystem;
    const auto over = fs::copy_options::overwrite_existing;
    const std::wstring keep = g_dir;
    const fs::path root = fs::current_path(), src = root / "assets" / "sons";
    const auto load = [&](const char* name, bool music) {
        const fs::path dir = root / "build" / name, sons = dir / "ZombieMode" / "sons";
        fs::create_directories(sons);
        fs::copy_file(src / "boite_ouverture.wav", sons / "boite_ouverture.wav", over);
        if (music) fs::copy_file(src / "boite_arme.wav", sons / "boite_musique.wav", over);
        g_dir = dir.wstring();
        loadSounds();
        return g_sfx[S_BOX_OPEN].ms;
    };
    const uint64_t ours = load("sons_sans", false);
    check(ours > 5000 && !g_boxMusic, "sans musique : notre son d'ouverture");
    const uint64_t music = load("sons_avec", true);
    check(g_boxMusic && music > 0 && music != ours, "musique presente : elle remplace l'ouverture");
    g_dir = keep, g_boxMusic = false;
}

// Son place dans l'espace : clair devant soi, etouffe mais audible derriere.
void spatialTest() {
    if (!audioReady()) { printf("pas de sortie audio : sons 3D non verifies\n"); return; }
    Clip c;
    check(loadWav(std::filesystem::path(L"assets/sons/boite_ouverture.wav").wstring(), c), "son 3D lu");
    g_master->SetVolume(0.f);
    const auto clear = [&](Vector3 at) {
        startVoice(c, 1.f, true, Entity{}, at);
        Sleep(100);  // le moteur audio applique le filtre a son prochain passage
        XAUDIO2_FILTER_PARAMETERS f{};
        g_voices.back().v->GetFilterParameters(&f);
        g_voices.back().v->DestroyVoice();
        g_voices.pop_back();
        return f.Frequency;
    };
    const float front = clear({0, 4, 0}), back = clear({0, -4, 0});  // oreilles a l'origine, tournees vers +Y
    check(front > 0.8f, "son 3D : clair devant");
    check(back > 0.2f && back < front, "son 3D : etouffe derriere");
    g_master->SetVolume(float(C.volume) / 100.f);
}

// Armes en 3D : une seule affichee, la bonne, a la bonne place ; cachees le reste du temps ; image si l'objet manque.
void armsTest(const box3d::Spot& s) {
    setBox(&s);
    g_phase = ::Phase::Wave, g_round = 3, g_money = 4000, g_mePos = {0, -1.4f, 0};
    for (int i = 0; i < kBoxModels; ++i) {
        box3d::Arm& a = box3d::g_arms[i];
        a.obj.a = a.obj.b = uint64_t(100 + i), a.ready = true, a.shown = false;
        g_visible[a.obj.a] = false;
    }
    const auto seen = [] {
        std::vector<int> v;
        for (int i = 0; i < kBoxModels; ++i) if (g_visible[uint64_t(100 + i)]) v.push_back(i);
        return v;
    };
    boxw::frame(now());
    check(seen().empty(), "boite fermee : aucune arme");
    boxw::use();
    boxw::frame(now());
    check(seen().empty(), "couvercle ferme : aucune arme");
    std::set<int> all;
    bool one = true, right = true;
    for (int i = 0; i < 60; ++i) {
        wait(i ? 80 : 1750);
        boxw::frame(now());
        const auto v = seen();
        one = one && v.size() == 1;
        if (v.empty()) continue;
        all.insert(v[0]);
        const Vector3 p = g_at[uint64_t(100 + v[0])];
        right = right && std::hypot(p.x - s.pos.x, p.y - s.pos.y) < 0.01f && p.z > s.pos.z + 0.25f && p.z < s.pos.z + 1.3f;
    }
    check(one, "defilement : toujours une seule arme");
    check(right, "arme au-dessus de la caisse");
    check(all.size() >= 5, "les armes defilent");
    boxw::frame(now());
    check(boxw::st.phase == BP::Offer && seen() == std::vector<int>{kBox[boxw::st.pick].model}, "arme offerte : celle du tirage");
    g_gone = uint64_t(100 + kBox[boxw::st.pick].model);
    boxw::frame(now());
    check(!box3d::g_arms[kBox[boxw::st.pick].model].ready && boxw::ready, "arme effacee par le jeu : image, la boite reste");
    g_gone = 0, box3d::g_arms[kBox[boxw::st.pick].model].ready = true;
    boxw::frame(now());
    check(seen().size() == 1, "arme revenue");
    boxw::use();
    boxw::frame(now());
    check(seen().empty() && gifts() == 1, "arme prise : plus rien en l'air");
    boxw::remember();
    boxw::end();
    bool gone = true;
    for (const box3d::Arm& a : box3d::g_arms) gone = gone && !a.ready && !a.obj.valid();
    check(gone && !GetEnvironmentVariableW(boxw::kFlag, nullptr, 0), "arret : plus aucune arme");
    // rechargement en pleine partie : tous les objets notes sont relus
    setBox(&s);
    for (int i = 0; i < kBoxModels; ++i) box3d::g_arms[i].obj.a = box3d::g_arms[i].obj.b = 0xFFFFFFFFFFFFull - i;
    boxw::remember();
    g_calls.clear();
    boxw::recover();
    check(g_calls[id::DOES_ENTITY_EXIST] >= kBoxModels + 2, "rechargement : les 14 objets relus");
    for (box3d::Arm& a : box3d::g_arms) a = {};
    // pose arretee si la partie finit entre deux armes
    setBox(&s);
    const unsigned run = boxw::g_run;
    ++boxw::g_run;
    boxw::nextArm(0, run, 0);
    check(g_jobs.empty(), "partie finie : la pose des armes s'arrete");
    boxw::end();
}

void runJobs() {
    while (!g_jobs.empty()) {
        auto j = std::move(g_jobs.front());
        g_jobs.pop_front();
        j();
    }
}

// Machine Pack a Punch : paiement, retrait, attente, retour, degats doubles, une seule fois par arme.
void punchTest(const box3d::Spot& s) {
    using punch::Step;
    const uint32_t gun = kBox[6].hash, other = kBox[0].hash, bat = 0x29E48687u;
    const int model = kBox[6].model;
    const auto start = [&] {
        boxw::reset(), punch::reset();
        punch::spot = &s, punch::ready = true, punch::base.a = punch::base.b = 9;
        g_phase = ::Phase::Wave, g_round = 3, g_mePos = {0, -1.4f, 0}, g_money = 12000;
        g_carry = {gun, other, bat}, g_held = gun, g_owned = {bat, other, gun};
        g_canRemove = g_attachOk = true, g_attachedTo = {};
        g_jobs.clear();
        punch::Skin& k = punch::g_skins[model];
        k = {}, k.asked = k.ready = true, k.obj.a = k.obj.b = 300;
        g_visible[300] = false;
    };
    start();
    g_held = bat;
    check(punch::use() && g_money == 12000 && punch::g_job.step == Step::Idle, "punch : pas d'arme a feu, rien");
    g_held = gun, g_money = 4999;
    check(punch::use() && g_money == 4999, "punch : pas assez d'argent, rien");
    g_money = 12000, g_mePos = {0, -9.f, 0};
    check(!punch::use() && g_money == 12000, "punch : trop loin, la touche reste a la boite");
    g_mePos = {0, -1.4f, 0};
    check(punch::damage() == 1.f, "punch : degats normaux avant");
    check(punch::use() && g_money == 7000, "punch : paye");
    check(punch::use() && g_money == 7000, "punch : deuxieme appui sans effet");
    runJobs();
    check(punch::g_job.step == Step::Working && !g_carry.count(gun) && g_held != gun && g_carry.count(other), "punch : arme retiree, les autres restent");
    check(punch::damage() == 1.f, "punch : l'autre arme garde ses degats");
    check(loadWav(std::filesystem::path(L"assets/sons/boite_arme.wav").wstring(), punch::g_music), "punch : son de la machine lu");
    const size_t before = g_voices.size();
    punch::frame(now());
    punch::frame(now());
    check(!audioReady() || (g_voices.size() == before + 1 && !g_voices.back().spatial), "punch : son de la machine lance une fois, sans distance");
    check(g_jobs.empty() && !g_visible[300], "punch : attente");
    punch::g_job.at -= punch::kInMs + punch::kWorkMs + 600;
    punch::frame(now());
    check(g_visible[300] && g_jobs.empty(), "punch : l'arme en couleurs sort de la machine");
    punch::g_job.at -= punch::kOutMs;
    punch::frame(now());
    punch::frame(now());
    check(g_jobs.size() == 1, "punch : rendue une seule fois");
    g_carry.insert(gun);  // le don d'arme passe par le vrai jeu
    runJobs();
    check(punch::g_job.step == Step::Idle && g_held == gun && punch::isUp(gun) && !punch::isUp(other), "punch : arme rendue en main, amelioree");
    check(punch::damage() == 2.f, "punch : degats doubles");
    punch::frame(now());
    check(g_attachedTo.a == 5000 + (gun & 0xFF) && g_visible[300], "punch : couleurs accrochees a l'arme");
    check(punch::use() && g_money == 7000, "punch : une seule fois par arme");
    g_held = other;
    punch::frame(now());
    check(!g_visible[300] && punch::damage() == 1.f, "punch : autre arme en main, ni couleurs ni degats");
    check(g_frozen[300], "punch : objet decroche, fige pour ne pas tomber");
    // tir : le son du jeu ne se tait qu'avec l'arme amelioree en main
    check(loadWav(std::filesystem::path(L"assets/sons/tue.wav").wstring(), punch::g_shot), "punch : son de tir lu");
    auto& on = g_calls[punch::kStartScene];
    auto& off = g_calls[punch::kStopScene];
    on = off = 0;
    punch::frame(now());
    check(!on && !punch::g_muted, "punch : arme normale, tir du jeu garde");
    g_held = gun;
    punch::frame(now());
    punch::frame(now());
    check(g_calls[punch::kStartScene] == 1 && punch::g_muted, "punch : arme amelioree, tir du jeu coupe une fois");
    const size_t voices = g_voices.size();
    g_clip = 29, g_shooting = true;
    punch::frame(now());
    check(!audioReady() || g_voices.size() == voices + 1, "punch : une balle, un son");
    punch::frame(now());
    check(!audioReady() || g_voices.size() == voices + 1, "punch : pas de balle, pas de son");
    g_shooting = false, g_held = other;
    punch::frame(now());
    check(g_calls[punch::kStopScene] == 1 && !punch::g_muted, "punch : autre arme, tir du jeu rendu");
    {
        punch::Trigger k;
        const uint64_t a[2] = {1, 2}, b[2] = {3, 4};
        check(!punch::fired(k, a, 30, false, 1000), "tir : arme sortie");
        check(punch::fired(k, a, 29, true, 1016) && punch::fired(k, a, 28, true, 1100), "tir : rafale");
        check(!punch::fired(k, a, 28, true, 1116), "tir : entre deux balles");
        check(punch::fired(k, a, 26, true, 1200), "tir : deux balles dans la meme image");
        check(!punch::fired(k, a, 0, false, 3000), "tir : chargeur retire");
        check(!punch::fired(k, a, 30, false, 3500), "tir : chargeur remis");
        check(!punch::fired(k, b, 5, false, 3600), "tir : changement d'arme");
        check(!punch::fired(k, b, -1, false, 3700) && punch::fired(k, b, -1, true, 3716) && !punch::fired(k, b, -1, true, 3732), "tir : chargeur illisible, debut du tir");
    }
    g_held = gun, g_attachOk = false;
    for (int i = 0; i < 30; ++i) punch::frame(now());
    check(punch::g_skins[model].manual && g_visible[300], "punch : accroche perdue, objet replace a la main");
    g_carry.erase(gun), g_held = other;
    for (int i = 0; i < 6; ++i) punch::g_nextCheck = 0, punch::frame(now());
    check(!punch::isUp(gun), "punch : arme perdue, amelioration perdue");
    // Toutes les armes a feu du mode passent dans la machine : boite, boutique, murs des grandes cartes (et leurs remplacantes)
    std::vector<uint32_t> guns;
    for (const BoxWeapon& w : kBox) guns.push_back(w.hash);
    for (int k = 0; k < 9; ++k) for (uint32_t h : theatre::kWall[k].hash) if (h) guns.push_back(h);
    for (const ShopItem& it : g_shop) if (it.kind == Kind::Weapon && it.price >= 600) guns.push_back(it.cands[0]);
    int refused = 0, lost = 0;
    for (uint32_t h : guns) {
        start();
        g_carry = {h, bat}, g_held = h, g_owned = {bat, h};
        punch::use();
        refused += g_money != 7000;
        runJobs();
        punch::g_job.at -= punch::kTotalMs + 50;
        punch::frame(now()), punch::frame(now());
        g_carry.insert(h);
        runJobs();
        punch::frame(now());
        lost += !punch::isUp(h) || g_held != h || punch::damage() != 2.f;
    }
    check(guns.size() > 30 && !refused, "punch : aucune arme a feu du mode refusee");
    check(!lost, "punch : toutes rendues en main, ameliorees");
    for (uint32_t h : {theatre::kWall[9].hash[0], theatre::kWall[10].hash[0], 0xED6E6008u}) {
        start();
        g_held = h, g_carry.insert(h);
        check(punch::use() && g_money == 12000, "punch : couteau, grenade, machette : refuses");
    }
    // retrait impossible : remboursee
    start();
    g_canRemove = false;
    punch::use();
    runJobs();
    check(g_money == 12000 && punch::g_job.step == Step::Idle && g_carry.count(gun) && !punch::isUp(gun), "punch : retrait rate, remboursee");
    // partie finie pendant l'attente
    start();
    punch::use();
    runJobs();
    punch::g_muted = true;
    punch::end();
    check(!punch::g_muted, "punch : fin de partie, tir du jeu rendu");
    check(punch::g_job.step == Step::Idle && !punch::base.valid() && punch::g_up.empty(), "punch : fin de partie, tout est retire");
    // a terre : elle attend le retour du joueur
    start();
    punch::use();
    runJobs();
    punch::g_job.at -= punch::kTotalMs + 50;
    coop::g_down = true;
    punch::frame(now());
    check(g_jobs.empty(), "punch : a terre, l'arme attend");
    coop::g_down = false;
    punch::frame(now());
    check(g_jobs.size() == 1, "punch : releve, l'arme revient");
    g_jobs.clear();
    punch::end();
    punch::spot = nullptr;
    g_held = 0, g_carry.clear(), g_owned.clear();
}

// Machines a atouts : places, achat, effets, deuxieme vie, equipier releve.
void perksTest() {
    using namespace perks;
    const box3d::Spot *b0 = boxw::spot, *p0 = punch::spot;
    boxw::spot = punch::spot = nullptr;
    const uint32_t gun = kBox[6].hash;
    const auto start = [&] {
        perks::reset();
        coop::g_game = false, coop::g_down = false;
        g_phase = ::Phase::Wave, g_round = 3, g_money = 20000, g_hp = g_maxHp = g_origMaxHp = 200, g_hpUpgrades = 0;
        g_dead = g_reloading = false, g_clipOk = true, g_held = gun, g_carry = {gun}, g_owned = {gun}, g_jobs.clear(), g_reloadMs.clear();
        for (int i = 0; i < COUNT; ++i) {
            g_m[i].spot.pos = {float(i) * 10.f, 0, 0}, g_m[i].spot.set = true;
            g_m[i].obj.a = g_m[i].obj.b = uint64_t(700 + i), g_m[i].ready = true;
        }
    };
    const auto go = [&](int i) { g_mePos = {float(i) * 10.f, -1.2f, 0}; };
    // places
    g_wall = 1;
    std::vector<box3d::Spot> taken;
    bool ok = true;
    for (int i = 0; i < COUNT; ++i) {
        box3d::Spot s;
        const bool f = findSpot(kDef[i], taken, {0, 0, 0}, &s);
        const float edge = std::max(std::fabs(s.pos.x), std::fabs(s.pos.y));
        const box3d::V3 v = box3d::toWorld(s, {0, -1, 0});
        ok = ok && f && std::fabs(edge + kDef[i].hy + 0.1f - 12.f) < 0.02f && std::hypot(v.x, v.y) < std::hypot(s.pos.x, s.pos.y);
        for (const auto& o : taken) ok = ok && std::hypot(s.pos.x - o.pos.x, s.pos.y - o.pos.y) >= 4.2f;
        taken.push_back(s);
        printf("%s : %.1f, %.1f, cap %.0f\n", kDef[i].name, s.pos.x, s.pos.y, s.heading);
    }
    check(ok, "atouts : quatre places contre les murs, de face, espacees");
    g_wall = 0;
    // achat
    start(), go(TAP);
    g_money = kDef[TAP].price - 1;
    check(perks::use() && !has(TAP) && g_money == kDef[TAP].price - 1, "atouts : pas assez d'argent, rien");
    g_money = 20000, g_mePos = {5, -1.2f, 0};
    check(!perks::use() && g_money == 20000, "atouts : trop loin, la touche reste aux autres");
    go(TAP);
    check(perks::damage() == 1.f && perks::use() && has(TAP) && g_money == 20000 - kDef[TAP].price, "atouts : Double Tap paye");
    check(perks::damage() == 1.5f, "atouts : degats x1,5");
    check(perks::use() && g_money == 20000 - kDef[TAP].price, "atouts : une seule fois");
    // vie
    go(JUGG), g_hp = 90;
    perks::use();
    check(g_maxHp == 300 && g_hp == 300, "atouts : Juggernog, vie x1,5 et pleine");
    g_hpUpgrades = 1, perks::holdHealth(me(), true);
    check(g_maxHp == 375, "atouts : Juggernog et sante max +50");
    g_maxHp = 200, g_nextHealth = 0, perks::frame(now());
    check(g_maxHp == 375, "atouts : vie max remise apres une reapparition");
    perks::end();
    check(g_maxHp == 200 && g_hp == 200 && !perks::owned() && !perks::inWorld() && !GetEnvironmentVariableW(kFlag, nullptr, 0), "atouts : fin de partie, tout est rendu");
    // rechargement : normal, puis deux fois plus court
    start();
    uint64_t t = now();
    const auto reloadFor = [&](uint64_t most) {
        g_reloading = true, g_clip = 3;
        const uint64_t from = t;
        while (t - from < most && g_clip == 3) t += 16, perks::reload(me(), t);
        return t - from;
    };
    check(reloadFor(2000) >= 2000, "atouts : sans Speedcola, le mod ne touche a rien");
    g_clip = 30, g_reloading = false, perks::reload(me(), t += 16);
    check(g_reloadMs[gun] > 1950 && g_reloadMs[gun] < 2060, "atouts : duree normale mesuree");
    go(SPEED), perks::use();
    const uint64_t fast = reloadFor(3000);
    check(has(SPEED) && fast > 950 && fast < 1080 && g_clip == 30, "atouts : Speedcola, deux fois plus vite");
    for (int i = 0; i < 40; ++i) perks::reload(me(), t += 16);
    check(g_calls[id::CLEAR_PED_SECONDARY_TASK] > 0 && g_reload.step == 3, "atouts : fin du geste coupee");
    g_reloading = false, perks::reload(me(), t += 16);
    check(g_reloadMs[gun] > 1950, "atouts : la duree coupee n'est pas apprise");
    g_ammo = 12;
    reloadFor(3000);
    check(g_clip == 12, "atouts : jamais plus de balles que le joueur n'en a");
    g_ammo = 90, g_reloading = false, perks::reload(me(), t += 16), g_clipOk = false;
    check(reloadFor(3000) >= 3000 && !g_reload.cutAt, "atouts : chargeur refuse, le jeu finit seul");
    g_clipOk = true, g_reloading = false;
    // deuxieme vie, seul
    start(), go(REVIVE);
    perks::use();
    g_hp = 60, perks::frame(now());
    check(has(REVIVE) && g_hp == 60, "atouts : blesse, pas encore");
    g_hp = 12, perks::frame(now());
    check(!has(REVIVE) && g_hp == 200, "atouts : deuxieme chance, vie pleine");
    g_hp = 20, perks::frame(now());
    check(g_hp == 200, "atouts : protege juste apres");
    const int cash = g_money;
    check(perks::use() && g_money == cash && !has(REVIVE), "atouts : pas de deuxieme achat");
    check(!perks::secondLife(now()), "atouts : ensuite, la mort est la mort");
    start(), go(REVIVE);
    perks::use();
    g_dead = true;
    check(perks::secondLife(now()) && coop::g_down && perks::waiting(), "atouts : tue d'un coup, la partie continue");
    perks::frame(now());
    check(g_jobs.empty(), "atouts : attend la reapparition");
    g_dead = false, perks::frame(now()), perks::frame(now());
    check(g_jobs.size() == 1, "atouts : ramene une seule fois");
    // a plusieurs
    std::string err;
    uint16_t port = 0;
    for (uint16_t q = 47841; q < 47861 && !port; ++q) if (coop::S.host(q, "Hote", 0, &err)) port = q;
    net::Session g;
    check(port && g.join({0x7F000001u, port, coop::S.token()}, "Invite", 0, &err), "atouts : invite lance");
    int got = 0;
    const auto pump = [&](int ms) {
        for (const uint64_t end = now() + ms; now() < end; Sleep(2)) {
            coop::S.poll(now()), g.poll(now());
            for (const net::Event& e : coop::S.take()) if (e.kind == net::Event::Data) perks::onData(e.from, e.data);
            for (const net::Event& e : g.take()) got += e.kind == net::Event::Data && e.data.size() == 3 && e.data[0] == kMsgRaise && e.data[1] == 1 && e.data[2] == 0;
            coop::S.flush(now()), g.flush(now());
        }
    };
    pump(400);
    start(), go(REVIVE);
    coop::g_game = true;
    coop::Mate& m = coop::g_mates[1];
    m = {}, m.used = m.fresh = true, m.pos = {50, 0, 0};
    perks::use();
    g_hp = 12, perks::frame(now());
    check(has(REVIVE) && g_hp == 12 && !perks::secondLife(now()), "atouts : pas de deuxieme vie a plusieurs");
    g_hp = 200, m.dead = true, m.pos = {900, 0, 0};  // reparait a l'hopital
    perks::frame(now());
    g_mePos = {50, 1, 0}, g_useHeld = true;
    check(perks::use() && g_target == 1, "atouts : equipier a relever la ou il est tombe");
    g_reviveAt = now() - 1500, perks::frame(now());
    check(g_target == 1, "atouts : pas encore releve");
    g_useHeld = false, perks::frame(now());
    check(g_target < 0, "atouts : touche lachee, annule");
    g_useHeld = true, perks::use(), g_reviveAt = now() - 2010, perks::frame(now());
    pump(150);
    check(got == 1 && fallenNear(me()) < 0, "atouts : releve en 2 s, message recu une fois");
    check((g_own[REVIVE] = false, reviveMs()) == 4000, "atouts : 4 s sans l'atout");
    coop::g_down = true, coop::g_reviveDue = coop::g_reviveHere = false;
    net::Writer w;
    w.u8(kMsgRaise).u8(0).u8(1);
    g.sendReliable(0, w.b);
    pump(150);
    check(coop::g_reviveDue && coop::g_reviveHere, "atouts : l'invite releve l'hote");
    g.close(), coop::S.close();
    // affichage : ne plante pas, avec et sans image
    std::fill(g_own, g_own + COUNT, true);
    coop::g_down = false, g_secondFxAt = now(), perks::drawHud(now());
    coop::g_reviveDue = coop::g_reviveHere = false, m = {}, coop::g_game = false;
    perks::end();
    g_useHeld = false, g_held = 0, g_carry.clear(), g_owned.clear(), g_jobs.clear(), g_hp = g_maxHp = 200;
    boxw::spot = b0, punch::spot = p0, g_mePos = {0, -1.4f, 0};
}

// Carte construite par le mod : murs complets, chemins qui ne traversent rien, apparitions fixes, combat.
void windAndLift() {
    using namespace sky;
    // Faux morceau de jeu : le code verifie, la table des meteos, trois types en cours
    auto* img = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0xAC00000, MEM_RESERVE, PAGE_READWRITE));
    const auto page = [&](uint64_t at) { return VirtualAlloc(img + (at & ~0xFFFull), 0x2000, MEM_COMMIT, PAGE_READWRITE); };
    page(wind::kRead), page(wind::kTable);
    const uint64_t base = reinterpret_cast<uint64_t>(img);
    check(!wind::ready(base), "vent : autre jeu, on n'y touche pas");
    memcpy(img + wind::kRead, wind::kReadCode, sizeof wind::kReadCode);
    check(wind::ready(base), "vent : code reconnu");
    float w[3][16] = {};
    for (auto& x : w) x[1] = 7, x[2] = 3, x[3] = 11, x[4] = 90, x[5] = 0.4f, x[6] = 8;
    uint64_t table[3 * 7] = {};
    for (int i = 0; i < 3; ++i) table[i * 7 + 5] = reinterpret_cast<uint64_t>(w[i]);
    *reinterpret_cast<uint64_t*>(img + wind::kTable) = reinterpret_cast<uint64_t>(table);
    const auto now3 = [&](uint32_t a, uint32_t b, uint32_t c) { const uint32_t v[] = {a, b, c}; for (int i = 0; i < 3; ++i) *reinterpret_cast<uint32_t*>(img + wind::kNow[i]) = v[i]; };
    now3(0, 0, 0xFFFFFFFFu);
    wind::calm(base), wind::calm(base);
    check(w[0][2] == 0 && w[0][3] == 0 && w[0][5] == 0 && w[0][1] == 7 && w[0][4] == 90 && w[0][6] == 8 && w[1][3] == 11, "vent : coupe pour la meteo en cours seulement");
    now3(0, 1, 0xFFFFFFFFu), wind::calm(base);
    check(w[1][3] == 0 && w[2][3] == 11 && wind::g_kept.size() == 2, "vent : la meteo suivante aussi");
    wind::restore();
    check(w[0][2] == 3 && w[0][3] == 11 && w[0][5] == 0.4f && w[1][2] == 3 && w[1][3] == 11 && wind::g_kept.empty(), "vent : rendu tel quel");
    // Vent d'altitude et tourbillons
    page(wind::kLoadScale), page(wind::kScale), page(wind::kOff);
    check(!wind::readyHigh(base), "vent d'altitude : autre jeu, on n'y touche pas");
    memcpy(img + wind::kLoadScale, wind::kLoadScaleCode, sizeof wind::kLoadScaleCode);
    memcpy(img + wind::kTestOff, wind::kTestOffCode, sizeof wind::kTestOffCode);
    check(wind::readyHigh(base), "vent d'altitude : code reconnu");
    float& scale = *reinterpret_cast<float*>(img + wind::kScale);
    uint8_t* off = img + wind::kOff;
    off[-1] = 7, off[1] = 0xFF, scale = 5000.f, wind::calmHigh(base);
    check(scale == 5000.f && !*off && !wind::g_highCut, "vent d'altitude : valeur bizarre, on n'y touche pas");
    scale = 1.25f, wind::calmHigh(base), scale = 1.25f, wind::calmHigh(base);
    check(scale == 0 && *off == 1 && off[-1] == 7 && off[1] == 0xFF, "vent d'altitude : coupe, et recoupe si le jeu le remet");
    wind::restoreHigh(base);
    check(scale == 1.25f && !*off && !wind::g_highCut, "vent d'altitude : rendu tel quel");
    VirtualFree(img, 0, MEM_RELEASE);
    // Zombie a moitie dans le sol
    Zombie z;
    z.ped.a = z.ped.b = 9;
    const uint64_t t = now(), k = id::SET_ENTITY_COORDS_NO_OFFSET;
    const auto at = [&](float high, uint64_t when) { g_mePos = {kX, kY, kFloor + high}, g_calls[k] = 0, sky::lift(z, when); return g_calls[k]; };
    check(at(0.95f, t) == 0 && at(0.78f, t) == 0, "sol : debout, on n'y touche pas");
    check(at(0.4f, t) == 1 && z.liftedAt == t, "sol : enfonce, releve aussitot");
    check(at(0.78f, t + 100) == 1 && at(0.88f, t + 200) == 0, "sol : s'il retombe, tenu de plus pres");
    z.liftedAt = 0, z.species = 0;
    check(at(0.42f, t) == 0 && at(0.3f, t) == 1 && at(0.05f, t) == 1, "sol : un chien est plus bas qu'un homme");
    z.species = -1, z.dead = true;
    check(at(0.2f, t) == 0, "sol : un mort reste par terre");
    g_lifts = 0;
}
void skyTest() {
    using namespace sky;
    const std::vector<Piece> all = pieces();
    int n[KINDS] = {};
    for (const Piece& p : all) ++n[p.kind];
    printf("carte : %zu morceaux, %d dalles, %d murs de 4 m, %d murs de 12 m, %zu lampes\n", all.size(), n[SLAB], n[WALL4], n[WALL12], lamps().size());
    if (FILE* f = _wfopen(L"build\\plan.txt", L"w")) {  // pour l'apercu (tools\carte3d\2_apercu.py)
        for (const Piece& p : all) fprintf(f, "%d %.3f %.3f %.3f %.1f\n", int(p.kind), p.x - kX, p.y - kY, p.z - kFloor, p.heading);
        fclose(f);
    }
    // Le decor laisse les machines et les passages libres
    {
        const auto& b = blocks();
        bool apart = true, in = true;
        for (size_t i = 0; i < b.size(); ++i) {
            for (size_t j = i + 1; j < b.size(); ++j)
                apart = apart && (std::fabs(b[i].x - b[j].x) > b[i].hx + b[j].hx + 0.02f || std::fabs(b[i].y - b[j].y) > b[i].hy + b[j].hy + 0.02f);
            in = in && open(int(std::floor((kTop - b[i].y) / kCell)), int(std::floor((b[i].x - kLeft) / kCell)));
        }
        for (const P2& p : cells('Z')) in = in && !Grid::full(p, 1.3f);
        check(apart, "carte : aucun meuble dans un autre");
        check(in, "carte : meubles dans les salles, apparitions degagees");
    }
    // Chaque bord entre ouvert et plein a un mur, et un seul ; aucun mur en travers d'un passage
    const auto walls = [&](P2 p) {
        int k = 0;
        for (const Piece& w : all) {
            if (w.kind != WALL4 && w.kind != WALL12) continue;
            const float half = w.kind == WALL12 ? 6.f : 2.f, dx = std::fabs(p.x - w.x), dy = std::fabs(p.y - w.y);
            k += w.heading == 0.f ? dx < half && dy < 0.1f : dy < half && dx < 0.1f;
        }
        return k;
    };
    bool closed = true, floor = true;
    for (int r = 0; r < kRows; ++r)
        for (int c = 0; c < kCols; ++c) {
            if (!open(r, c)) continue;
            const P2 m = center(r, c);
            const int side[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
            for (const auto& s : side)
                for (const float off : {-1.5f, 0.f, 1.5f}) {
                    const P2 e{m.x + float(s[1]) * 2.f + (s[0] ? off : 0.f), m.y - float(s[0]) * 2.f + (s[1] ? off : 0.f)};
                    closed = closed && walls(e) == (open(r + s[0], c + s[1]) ? 0 : 1);
                }
            int slabs = 0;
            for (const Piece& p : all) slabs += p.kind == SLAB && std::fabs(p.x - m.x) <= kSlabX / 2 && std::fabs(p.y - m.y) <= kSlabY / 2;
            floor = floor && slabs >= 2;
        }
    check(closed, "carte : murs fermes, passages ouverts");
    check(floor, "carte : sol et plafond partout");
    check(cells('Z').size() == 4 && cells('P').size() == 1 && gap(cells('P')[0], {kX, kY}) < 0.01f, "carte : depart et apparitions du plan");
    for (const Machine& m : kMachines) check(!Grid::full({m.x + 1.5f * std::sin(m.heading / 57.29578f), m.y - 1.5f * std::cos(m.heading / 57.29578f)}, 0.3f), "carte : place libre devant chaque machine");
    // Des centaines de zombies marchent vers une proie au hasard
    Grid g;
    check(!g.sees(cells('Z')[0], {kX, kY}) && g.sees({kX - 3, kY}, {kX + 3, kY + 2}), "carte : un mur cache, la salle non");
    std::mt19937 rng(5);
    const auto spot = [&](float room) {
        for (;;) {
            const P2 p{std::uniform_real_distribution<float>(kLeft, kLeft + kCols * kCell)(rng), std::uniform_real_distribution<float>(kTop - kRows * kCell, kTop)(rng)};
            bool in = Grid::full(p, room);
            for (int q = 0; q < 8; ++q) in = in || Grid::full({p.x + room * std::cos(float(q) * 0.785f), p.y + room * std::sin(float(q) * 0.785f)}, 0.f);
            if (!in) return p;
        }
    };
    int lost = 0, crossed = 0, slow = 0;
    LARGE_INTEGER f0, f1, hz;
    QueryPerformanceFrequency(&hz), QueryPerformanceCounter(&f0);
    int asked = 0;
    for (int k = 0; k < 3000; ++k) {
        P2 a = k < 200 ? cells('Z')[size_t(k % 4)] : spot(0.35f);
        const P2 b = spot(0.35f);
        const float len = g.walk(a, b);
        float went = 0.f;
        while (gap(a, b) > 0.8f && went < 200.f) {
            P2 to;
            ++asked;
            if (!g.next(a, b, &to)) { ++lost; break; }
            const float d = gap(a, to), s = std::min(0.25f, d);
            if (d < 0.01f) { ++lost; break; }
            a = {a.x + (to.x - a.x) / d * s, a.y + (to.y - a.y) / d * s}, went += s;
            for (int q = 0; q < 8; ++q) crossed += Grid::full({a.x + 0.3f * std::cos(float(q) * 0.785f), a.y + 0.3f * std::sin(float(q) * 0.785f)}, 0.f);
        }
        slow += went > len * 1.15f + 2.f;
    }
    QueryPerformanceCounter(&f1);
    printf("carte : %d demandes de chemin, %.3f ms chacune, %d perdus, %d dans un mur, %d detours\n", asked, double(f1.QuadPart - f0.QuadPart) * 1000.0 / double(hz.QuadPart) / asked, lost, crossed, slow);
    check(!lost && !crossed && !slow, "carte : tous arrivent, sans toucher un mur ni faire de detour");
    // Zone : ajoutee une fois, jamais ecrite dans zones.txt, ses machines sont dedans
    const auto keep = g_zones;
    const int zone = g_zone;
    sky::addZone(), sky::addZone();
    check(g_zones.size() == keep.size() + 1 && sky::is(g_zones.back()) && !sky::is(g_zones[0]), "carte : dans la liste, une fois");
    const Zone z = g_zones.back();
    check(box3d::spotFor(z.name) && punch::spotFor(z.name) && box3d::distTo(*punch::spotFor(z.name), z.pos) < z.radius, "carte : boite et Pack a Punch places");
    g_zone = int(g_zones.size()) - 1;
    sky::reset(z);
    float gz = 0;
    check(!sky::on() && !groundZ(kX, kY, kFloor + 1, &gz) && sky::holds(z.pos), "carte : pas de sol avant la construction");
    g_ready = true;
    check(groundZ(kX, kY, kFloor + 1, &gz) && gz == kFloor && !sky::holds({kX, kY, 5}), "carte : sol connu");
    // Apparitions : toujours un des quatre points, loin du joueur
    bool good = true;
    std::set<int> used;
    for (int k = 0; k < 60; ++k) {
        for (Exit& e : g_exits) e.used = 0;
        Vector3 v;
        good = good && sky::spawn({kX, kY, kFloor}, &v);
        for (int i = 0; i < 4; ++i) if (gap(g_exits[size_t(i)].at, {v.x, v.y}) < 1.4f) used.insert(i);
        good = good && !Grid::full({v.x, v.y}, 0.4f) && gap({v.x, v.y}, {kX, kY}) > 12.f;
    }
    check(good && used.size() == 4, "carte : apparitions aux quatre points du plan");
    // Decision d'un zombie : contourner, puis attaquer, puis repartir
    Zombie zo;
    zo.ped.a = zo.ped.b = 9, zo.runner = true;
    const P2 s = cells('Z')[0];
    g_go.clear();
    const uint64_t t = now();
    sky::drive(zo, me(), {s.x, s.y, kFloor + 1}, {kX, kY, kFloor + 1}, t);
    float to[5];
    check(g_go.size() == 12, "carte : ordre de marche complet");
    if (g_go.size() == 12) {
        memcpy(to, &g_go[2], sizeof to);
        check(g_go[0] == 9 && to[2] == kFloor && to[4] == 2.f && int(g_go[4] >> 32) == -1 && std::fabs(to[1] - s.y) < 1.5f && to[0] > s.x + 8.f, "carte : il longe d'abord le couloir");
    }
    g_calls[id::TASK_COMBAT_PED] = 0;
    sky::drive(zo, me(), {kX + 1.5f, kY, kFloor + 1}, {kX, kY, kFloor + 1}, t + 100);
    check(zo.engaged && g_calls[id::TASK_COMBAT_PED] == 1, "carte : tout pres, il attaque");
    g_go.clear();
    sky::drive(zo, me(), {kX + 5.f, kY, kFloor + 1}, {kX, kY, kFloor + 1}, t + 200);
    check(!zo.engaged && !g_go.empty(), "carte : le joueur s'eloigne, il repart");
    for (int k = 1; k < 40; ++k) sky::drive(zo, me(), {kX + 5.f, kY, kFloor + 1}, {kX, kY, kFloor + 1}, t + 200 + uint64_t(k) * 200);
    check(zo.pushes >= 1, "carte : immobile, le mod le pousse");
    g_calls[box3d::kDrawLightWithRange] = 0;
    g_mePos = {kX, kY, kFloor + 1}, sky::frame(now());
    check(g_calls[box3d::kDrawLightWithRange] == int(lamps().size()) && lamps().size() < 300, "carte : toutes les lampes, a chaque image");
    windAndLift();
    g_jobs.clear();
    g_phase = ::Phase::Wave, g_mePos.z = kFloor - 5, sky::frame(now());
    check(g_jobs.size() == 1 && g_ready, "carte : tombe sous le sol, remis au depart");
    g_jobs.clear();
    g_want = g_ready = false, g_zones = keep, g_zone = zone, g_mePos = {0, -1.4f, 0};
}

// Dossier « custom map » : cartes trouvees, incompletes, ranges autrement, fichiers abimes.
std::filesystem::path privateMap() {  // une vraie grande carte, hors du depot : le premier .dat de assets/theatre3d
    for (const auto& f : std::filesystem::directory_iterator("assets/theatre3d")) if (f.path().extension() == ".dat") return f.path();
    return {};
}
void customTest() {
    using namespace theatre;
    namespace fs = std::filesystem;
    const auto keep = g_zones;
    const int picked = coop::g_map;
    const fs::path root = customDir(), perso = root / L"Essai \x00E9t\x00E9";
    const size_t base = 1;  // la salle de test
    std::error_code ec;
    fs::remove_all(root / L"..", ec);
    g_zones.clear(), g_found.clear();
    sky::addZone();
    check(g_zones.size() == base && fs::exists(root / L"README.txt") && broken().empty(), "cartes perso : dossier cree, vide");
    g_page = 0;
    const auto line = [](const char* what) { g_page = 0; for (const Row& r : rows()) if (r.label == what) return true; return false; };
    check(!line(T("CARTE PERSO", "CUSTOM MAP")), "cartes perso : dossier vide, pas de ligne au menu");
    // Un fichier manque
    fs::create_directories(perso);
    fs::copy_file(privateMap(), perso / L"undead_map_essai.dat");
    Plan p;
    check(p.load((perso / L"undead_map_essai.dat").c_str()), "cartes perso : .dat lu");
    const auto touch = [&](const std::wstring& n) { std::ofstream(perso / (L"undead_map_essai" + n)) << "x"; };
    for (size_t k = 0; k < p.parts.size(); ++k) touch(partFile(int(k)));
    for (size_t k = 1; k < p.leaves.size(); ++k) touch(leafFile(p.leaves[k].id));
    scan();
    check(g_zones.size() == base && broken().size() == 1 && line(T("CARTE PERSO", "CUSTOM MAP")), "cartes perso : incomplete, montree mais pas jouable");
    touch(leafFile(p.leaves[0].id));
    scan();
    check(g_zones.size() == base + 1 && broken().empty() && g_zones.back().name == "Essai \xC3\xA9t\xC3\xA9" && is(g_zones.back()), "cartes perso : complete, nom du dossier");
    check(mapsOn(P_MAP).size() == base && mapsOn(P_CUSTOM) == std::vector<int>{int(base)}, "cartes perso : chacune dans sa page");
    const uint32_t map = g_zones.back().map;
    // Choisie, elle le reste quand la liste bouge ; meme carte en double : une seule fois ; un dossier dans un dossier
    coop::g_map = int(base);
    g_zones.push_back(Zone{"Autre", {}, 0.f, 100.f});
    fs::create_directories(root / L"Double" / L"Double");
    for (const auto& f : fs::directory_iterator(perso)) fs::copy_file(f, root / L"Double" / L"Double" / f.path().filename());
    scan();
    check(g_zones.size() == base + 2 && find(map) == int(base) + 1 && coop::g_map == int(base) + 1, "cartes perso : choix garde, doublon ignore");
    fs::remove_all(perso);
    scan();
    check(find(map) >= 0 && g_zones.back().name == "Double" && prepare(g_zones.back()) && g_stem.find(L"Double\\Double") != std::wstring::npos, "cartes perso : dossier dans un dossier");
    // Fichiers abimes : refuses, jamais de plantage
    std::ifstream in_(root / L"Double" / L"Double" / L"undead_map_essai.dat", std::ios::binary);
    const std::string good((std::istreambuf_iterator<char>(in_)), {});
    in_.close();
    const fs::path bad = root / L"bad.dat";
    int crash = 0, taken = 0;
    for (int k = 0; k < 60; ++k) {
        std::string d = good;
        if (k < 10) d.resize(good.size() * size_t(k) / 10);
        else if (k < 42) d[size_t(4 + k - 10)] = char(0xFF);
        else for (int q = 0; q < 200; ++q) d[size_t(g_rng()) % d.size()] = char(g_rng());
        std::ofstream(bad, std::ios::binary) << d;
        Plan q;
        if (q.load(bad.c_str())) { ++taken; float g; q.ground(0, 0, 5, &g); q.walk(q.at(q.exits[0]), q.start); crash += q.machines.size() < kMachineCount; }
    }
    check(!crash && taken < 20, "cartes perso : fichiers abimes supportes");
    std::ofstream(bad, std::ios::binary) << good.substr(0, 1000);
    scan();
    check(broken() == std::vector<std::string>{"bad"}, "cartes perso : .dat abime, signale");
    // Partie en cours : rien ne bouge. Carte enlevee : on ne lance pas
    const Zone gone = g_zones.back();
    fs::remove_all(root / L"Double");
    g_phase = ::Phase::Wave, scan(), g_phase = ::Phase::Off;
    check(find(map) >= 0, "cartes perso : liste figee pendant une partie");
    scan();
    check(find(map) < 0 && coop::g_map == 0 && !prepare(gone) && !g_big, "cartes perso : enlevee, choix remis au debut");
    g_zones.push_back(gone);
    startMode(int(g_zones.size()) - 1);
    check(g_phase == ::Phase::Off && g_jobs.empty(), "cartes perso : enlevee, la partie ne se lance pas");
    // Carte livree avec le mod (dossier « maps ») : page CARTE, difficile ; la meme dans « custom map » n'est pas montree deux fois
    fs::remove(bad);
    const fs::path mine = fs::path(ownDir()) / L"Backrooms";
    for (const fs::path& d : {mine, perso}) {
        fs::create_directories(d);
        std::ofstream(d / L"undead_map_essai.dat", std::ios::binary) << good;
        for (size_t k = 0; k < p.parts.size(); ++k) std::ofstream(d / (L"undead_map_essai" + partFile(int(k)))) << "x";
        for (const Leaf& l : p.leaves) std::ofstream(d / (L"undead_map_essai" + leafFile(l.id))) << "x";
    }
    g_zones.clear(), sky::addZone();
    const int own = find(map);
    check(own >= 0 && g_zones.size() == base + 1 && g_zones[size_t(own)].name == "Backrooms" && g_zones[size_t(own)].ours && !strcmp(diffName(g_zones[size_t(own)].diff), T("DIFFICILE", "HARD")), "carte du mod : trouvee, difficile, une seule fois");
    check(mapsOn(P_MAP).size() == base + 1 && mapsOn(P_CUSTOM).empty() && !line(T("CARTE PERSO", "CUSTOM MAP")), "carte du mod : page CARTE, pas CARTE PERSO");
    coop::g_map = own, g_zone = own;
    check(shopClosed() && prepare(g_zones[size_t(own)]) && g_stem.find(L"\\maps\\Backrooms") != std::wstring::npos, "carte du mod : jouable, pas de boutique");
    g_page = P_MAP;
    check(rows()[size_t(base)].label == "Backrooms" && rows()[size_t(base)].enabled, "carte du mod : ligne au menu");
    g_page = 0, g_zone = -1, g_big = false;
    fs::remove_all(ownDir());
    // Pour la suite des tests
    fs::create_directories(perso);
    std::ofstream(perso / L"undead_map_essai.dat", std::ios::binary) << good;
    for (size_t k = 0; k < p.parts.size(); ++k) touch(partFile(int(k)));
    for (const Leaf& l : p.leaves) touch(leafFile(l.id));
    g_found.clear(), g_zones = keep, coop::g_map = picked, g_loaded = 0;
}

void flickerTest() {  // neons malades : chaque mode fait ce que son nom dit, sur dix minutes
    using namespace flicker;
    double sum[MODES] = {};
    int black[MODES] = {}, bright[MODES] = {}, n = 0, apart = 0, wide = 0;
    for (uint64_t t = 0; t < 600000; t += 33, ++n)
        for (int m = 0; m < MODES; ++m) {
            const float v = level(uint8_t(m), 7, t);
            wide += !(v >= 0.f && v <= 1.01f);
            sum[m] += v, black[m] += v < 0.1f, bright[m] += v > 0.7f;
            if (m == SURGE) apart += v == 0.f && level(SURGE, 90, t) > 0.9f;
        }
    const auto part = [&](int x) { return double(x) / n; };
    check(!wide && sum[STEADY] == n, "neons : force entre 0 et 1, une lampe normale ne bouge pas");
    check(part(bright[FLICKER]) > 0.7 && part(black[FLICKER]) > 0.02 && part(black[FLICKER]) < 0.2, "neons : FLICKER est surtout allume, avec des crises");
    check(part(black[DYING]) > 0.6 && part(bright[DYING]) > 0.03, "neons : DYING est surtout eteint, avec des eclats");
    check(!black[PULSE] && bright[PULSE] > 0, "neons : PULSE respire sans s'eteindre");
    check(part(black[SURGE]) > 0.05 && part(black[SURGE]) < 0.2 && part(apart) < 0.05, "neons : SURGE coupe tout le groupe ensemble, par moments");
}
void theatreTest() {
    using namespace theatre;
    const auto keep = g_zones;
    const int zone = g_zone;
    const std::wstring dir = g_dir;
    sky::addZone();
    check(g_zones.back().map != 0 && prepare(g_zones.back()), "theatre : plan lu");
    if (!g_plan.ready()) return;
    // Plan
    check(g_plan.leaves.size() == 20 && g_plan.lamps.size() <= 384, "theatre : 20 battants, lampes sous la limite du jeu");
    check(std::size(kHosts) >= g_plan.parts.size() + 8 && std::size(kLeafHosts) >= g_plan.leaves.size() + 8, "theatre : assez d'objets a remplacer");
    std::set<uint64_t> once;
    size_t many = 0;
    for (const auto* l : {&kHosts}) for (const uint64_t h : *l) once.insert(h), ++many;
    for (const uint64_t h : kLeafHosts) once.insert(h), ++many;
    for (const uint64_t h : perks::kHosts) once.insert(h), ++many;
    for (const uint64_t h : punch::kHosts) once.insert(h), ++many;
    for (const uint64_t h : drops::kHosts) once.insert(h), ++many;
    for (const uint64_t h : box3d::kArmHosts) once.insert(h), ++many;
    for (const uint64_t h : box3d::load::kBoxHosts) once.insert(h), ++many;
    for (const uint64_t h : box3d::load::kLidHosts) once.insert(h), ++many;
    check(once.size() == many, "theatre : aucun objet pris deux fois");
    // Portes fermees : on ne quitte pas le hall ; chaque salle s'ouvre, et rien n'apparait derriere une porte fermee
    {
        const int gates = int(g_plan.prices.size());
        const auto reach = [&] {
            std::set<int> r;
            const V from = g_plan.start;
            for (const int32_t e : g_plan.exits) if (g_plan.walk(g_plan.at(e), from) < kFar) r.insert(g_plan.nodes[size_t(e)].room);
            return r;
        };
        g_plan.lockAll();
        check(gates == 9 && reach() == std::set<int>{0}, "theatre : tout verrouille, seul le hall est accessible");
        int stray = 0, got = 0, same_ = 0;
        std::mt19937 rng(4);
        for (int k = 0; k < 3000; ++k) {
            const V a = g_plan.at(int(rng() % g_plan.nodes.size())), b = g_plan.at(int(rng() % g_plan.nodes.size()));
            const int ra = g_plan.room(a), rb = g_plan.room(b);
            if (ra >= 0 && rb >= 0 && ra != rb && g_plan.sees(a, b)) ++stray;
        }
        check(!stray, "theatre : personne ne voit a travers une porte fermee");
        // toutes les suites d'achats finissent par tout ouvrir, et chaque porte achetable donne vraiment sur une salle ouverte
        for (int run = 0; run < 12; ++run) {
            g_plan.lockAll();
            size_t before = 1;
            for (int n = 0; n < gates; ++n) {
                std::vector<int> can;
                for (int gt = 0; gt < gates; ++gt) {
                    if (g_plan.isOpen(gt)) continue;
                    for (const Leaf& l : g_plan.leaves) {
                        if (l.gate != gt) continue;
                        const V m = Door::middle(l);
                        bool near_ = false;
                        for (const float s : {-1.f, 1.f}) near_ = near_ || g_plan.walk({m.x + (Door::alongX(l) ? 0.f : s), m.y + (Door::alongX(l) ? s : 0.f), m.z}, g_plan.start) < kFar;
                        if (near_) { can.push_back(gt); break; }
                    }
                }
                if (can.empty()) { ++got; break; }
                g_plan.unlock(can[size_t(rng()) % can.size()], rng() % 2 ? 1 : -1);
                const size_t after = reach().size();
                same_ += after < before, before = after;
            }
            got += reach().size() != 11;
        }
        check(!got && !same_, "theatre : quel que soit l'ordre d'achat, toutes les salles s'ouvrent");
        g_plan.lockAll();
        for (int gt = 0; gt < gates; ++gt) g_plan.unlock(gt, 1);
    }
    // Chemins : chaque apparition mene au depart et a chaque machine, sans jamais quitter les cases ni rester sur place
    LARGE_INTEGER hz, f0, f1;
    QueryPerformanceFrequency(&hz);
    std::vector<V> goals{g_plan.start};
    for (const Spot6& m : g_plan.machines) { const float a = m.heading / 57.29578f; goals.push_back({m.x + std::sin(a) * (m.hy + 0.7f), m.y - std::cos(a) * (m.hy + 0.7f), m.z}); }
    int lost = 0, off = 0, slow = 0, asked = 0;
    double most = 0;
    for (const V& goal : goals)
        for (const int32_t e : g_plan.exits) {
            V a = g_plan.at(e);
            const float len = g_plan.walk(a, goal);
            float went = 0;
            if (len >= kFar) { ++lost; continue; }
            while (flat(a, goal) > 0.9f || std::fabs(a.z - goal.z) > 1.f) {
                V to;
                QueryPerformanceCounter(&f0);
                const bool ok = g_plan.next(a, goal, &to);
                QueryPerformanceCounter(&f1), ++asked;
                most = std::max(most, double(f1.QuadPart - f0.QuadPart) * 1000.0 / double(hz.QuadPart));
                const float d = flat(a, to);
                if (!ok || d < 0.01f || went > len * 1.3f + 8.f) { ++lost; if (lost < 6) printf("  perdu en %.1f %.1f %.1f vers %.1f %.1f %.1f (%d, %.2f)\n", a.x, a.y, a.z, goal.x, goal.y, goal.z, ok, d); break; }
                const float s = std::min(0.3f, d);
                V b{a.x + (to.x - a.x) / d * s, a.y + (to.y - a.y) / d * s, a.z};
                const int k = g_plan.find(b, false, 0.6f, 0.75f);
                if (k < 0) { ++off; break; }
                b.z = g_plan.nodes[size_t(k)].z, went += s, a = b;
            }
            slow += went > len * 1.1f + 3.f;
        }
    printf("theatre : %d demandes, %d perdus, %d hors du sol, %d detours, %.2f ms au plus\n", asked, lost, off, slow, most);
    check(!lost && !off && !slow && most < 12.0, "theatre : de partout, on arrive au depart et aux machines, sur les escaliers aussi");
    V up{0.1f, -17, 6.3f}, low{0.1f, -17, 2.1f};
    check(!g_plan.sees(up, low), "theatre : un etage ne voit pas l'autre");
    float gz = 0;
    check(g_plan.ground(0.1f, -17.f, 7.5f, &gz) && gz > 5.5f && g_plan.ground(0.1f, -17.f, 3.5f, &gz) && gz < 4.f, "theatre : le sol depend de l'etage");
    // Battants : s'ouvrent en s'eloignant de l'acheteur, restent ouverts, ne bouchent pas le passage
    int bad = 0;
    for (const Leaf& l : g_plan.leaves)
        for (const int side : {1, -1}) {
            Door d;
            const bool x = Door::alongX(l);
            const V mid = Door::middle(l), me2{mid.x + (x ? 0.f : float(side)), mid.y + (x ? float(side) : 0.f), mid.z};
            int s2 = 0;
            bad += std::fabs(Door::gap(l, me2, &s2) - 1.f) > 0.15f || s2 != side;
            bad += Door::gap(l, {me2.x, me2.y, me2.z + 4.3f}, &s2) < 90.f;  // a l'etage du dessus
            const float near0 = Door::away(l, 0, me2);
            d.goal = Door::turn(l, side);
            int frames = 0;
            for (; d.step(0.016f) && frames < 400; ++frames) {}
            bad += std::fabs(d.angle) != Door::kOpen || frames > 120 || d.step(0.016f);
            const float r = Door::end(l), sn = std::sin(d.angle);
            bad += (x ? r * sn : -r * sn) * float(side) >= 0;       // parti du cote oppose
            bad += Door::away(l, d.angle, me2) < near0 - 0.4f;
        }
    check(!bad, "theatre : battants, s'ouvrent en s'eloignant et restent la");
    // Fiche d'un modele : agrandie puis rendue ; laissee si elle est bizarre
    float card[12] = {0, 0, 1, 2.3f, -1, -1, 0, 7, 1, 1, 2, 7}, was[12];
    memcpy(was, card, sizeof was);
    Card c;
    check(grow(card, {-10, -8, -6}, {12, 8, 6}, &c) && c.ball && card[4] == -10 && card[8] == 12 && card[7] == 7 && card[0] == 1 && card[3] > 14.f && !memcmp(c.was, was, sizeof was), "theatre : taille declaree agrandie");
    card[8] = -50;
    memcpy(was, card, sizeof was);
    check(!grow(card, {-1, -1, -1}, {1, 1, 1}, &c) && !memcmp(card, was, sizeof was), "theatre : fiche bizarre, rien ecrit");
    // En jeu
    sky::addZone(), sky::addZone();
    const Zone z = g_zones.back();
    check(theatre::is(z) && sky::is(z) && !sky::isRoom(z), "theatre : dans la liste");
    check(int(std::count_if(g_zones.begin(), g_zones.end(), [](const Zone& q) { return theatre::is(q); })) == 1, "theatre : une seule fois");
    check(box3d::spotFor(z.name) && punch::spotFor(z.name) && box3d::distTo(*punch::spotFor(z.name), z.pos) < z.radius, "theatre : boite et Pack a Punch places");
    g_zone = int(g_zones.size()) - 1;
    sky::reset(z);
    check(g_big && sky::holds(z.pos) && !sky::holds({kX, kY, 5}) && !sky::on(), "theatre : choisi, pas encore pose");
    sky::g_ready = true;
    check(!sky::level() && groundZ(z.pos.x, z.pos.y, z.pos.z + 1, &gz) && std::fabs(gz - z.pos.z) < 0.3f, "theatre : sol connu");
    int spots = 0;
    for (int k = 0; k < 40; ++k) {
        for (uint64_t& u : g_used) u = 0;
        Vector3 v;
        const Vector3 who{z.pos.x, z.pos.y, z.pos.z + 0.95f};
        spots += sky::spawn(who, &v) && g_plan.walk(in(v), in(z.pos)) > 8.9f && g_plan.find(in(v), true, 0.3f, 0.4f) >= 0;
    }
    check(spots == 40, "theatre : apparitions, loin et sur le sol");
    Zombie zo;
    zo.ped.a = zo.ped.b = 9;
    const V far_ = g_plan.at(g_plan.exits[0]);
    const uint64_t t = now();
    g_go.clear();
    sky::drive(zo, me(), Vector3{far_.x + kX, far_.y + kY, far_.z + kZ + 0.95f}, Vector3{z.pos.x, z.pos.y, z.pos.z + 0.95f}, t);
    check(g_go.size() == 12 && !zo.engaged && flat(in(zo.prey), far_) > 0.4f, "theatre : il part vers le joueur");
    g_calls[id::TASK_COMBAT_PED] = 0;
    sky::drive(zo, me(), Vector3{z.pos.x + 1.4f, z.pos.y, z.pos.z + 0.95f}, Vector3{z.pos.x, z.pos.y, z.pos.z + 0.95f}, t + 100);
    check(zo.engaged && g_calls[id::TASK_COMBAT_PED] == 1, "theatre : tout pres, il attaque");
    // Apparitions pendant que tout est ferme : le joueur dans le hall, jamais ailleurs que dans le hall
    int wrong = 0;
    for (int k = 0; k < 60; ++k) {
        for (uint64_t& u : g_used) u = 0;
        Vector3 v;
        if (!sky::spawn({z.pos.x, z.pos.y, z.pos.z + 0.95f}, &v) || g_plan.room(in(v)) != 0) ++wrong;
    }
    check(!wrong, "theatre : aucun zombie derriere une porte fermee");
    // Enfonce, jusqu'a tres profond : remis a son etage
    {
        Zombie s;
        s.ped.a = s.ped.b = 9;
        int miss = 0;
        const uint64_t set = id::SET_ENTITY_COORDS_NO_OFFSET;
        for (const int32_t e : g_plan.exits) {
            const V v = g_plan.at(e);
            const uint64_t q = now() + 5000;
            s.grounded = false, s.liftedAt = 0;
            const auto high = [&](float h, uint64_t when) { g_mePos = {v.x + kX, v.y + kY, v.z + kZ + h}, g_calls[set] = g_calls[id::SET_ENTITY_VELOCITY] = 0, sky::lift(s, when); return g_calls[set]; };
            miss += high(0.95f, q) != 0;
            for (const float h : {0.4f, -0.6f, -1.9f, -6.f}) {
                const int moved = high(h, q + 100);
                if (moved != 1 || g_calls[id::SET_ENTITY_VELOCITY] != 1 || g_at[9].z - (v.z + kZ) < 0.75f || g_at[9].z - (v.z + kZ) > 0.95f) printf("  %.2f %.2f %.2f salle %d, hauteur %.1f : %d, %.2f\n", v.x, v.y, v.z, g_plan.nodes[size_t(e)].room, h, moved, g_at[9].z - (v.z + kZ));
                miss += moved != 1 || g_calls[id::SET_ENTITY_VELOCITY] != 1;
                const float up = g_at[9].z - (v.z + kZ);
                miss += up < 0.75f || up > 0.95f;
            }
            miss += high(0.95f, q + 9000) != 0;
        }
        if (miss) printf("  enfonces mal releves : %d\n", miss);
        check(!miss, "theatre : enfonce de 0,5 a 7 m, remis debout au bon etage, sans elan");
    }
    // Achats, solo
    {
        g_phase = ::Phase::Wave, g_loading = false;
        check(here(), "theatre : boutique ouverte");
        {   // pas de boutique dans le menu sur une carte perso ; toujours la sur une carte du mod
            const int zoneWas = g_zone, moneyWas = g_money, pageWas = g_page;
            const size_t jobs = g_jobs.size();
            const auto shopRow = [] { g_page = P_MAIN; for (const Row& r : rows()) if (r.label == T("BOUTIQUE", "SHOP")) return r.enabled && r.act ? 1 : 0; return -1; };
            g_money = 50000;
            g_zone = int(std::find_if(g_zones.begin(), g_zones.end(), [](const Zone& q) { return q.map != 0; }) - g_zones.begin());
            check(shopRow() == 0, "carte perso : boutique du menu coupee");
            g_page = P_SHOP, rows();
            check(g_page == P_MAIN, "carte perso : page boutique fermee");
            for (ShopItem& it : g_shop) buy(it);
            check(g_money == 50000 && g_jobs.size() == jobs && !g_buying, "carte perso : aucun achat par le menu");
            g_zone = int(std::find_if(g_zones.begin(), g_zones.end(), [](const Zone& q) { return q.map == 0; }) - g_zones.begin());
            check(g_zone < int(g_zones.size()) && shopRow() == 1, "carte du mod : boutique ouverte");
            g_page = P_SHOP;
            check(rows().size() > g_shop.size() && g_page == P_SHOP, "carte du mod : page boutique la");
            g_zone = zoneWas, g_money = moneyWas, g_page = pageWas;
        }
        const auto kept = g_carry;
        const uint32_t held = g_held;
        g_carry = {0x5875B5DCu}, g_owned.clear();
        check(giveStartGun(me()) && g_held == 0x5875B5DCu && g_owned == std::vector<uint32_t>{0x5875B5DCu}, "depart : pistolet seul, en main");
        g_carry = kept, g_held = held, g_owned.clear();
        shopReset();
        const auto stand = [&](const Leaf& l, float side) { const V m = Door::middle(l); g_mePos = {m.x + kX + (Door::alongX(l) ? 0.f : side), m.y + kY + (Door::alongX(l) ? side : 0.f), m.z + kZ + 0.95f}; };
        const Leaf& l = *std::find_if(g_plan.leaves.begin(), g_plan.leaves.end(), [](const Leaf& q) { return q.gate == 0; });
        stand(l, 1.f);
        g_money = 100;
        check(use() && !g_plan.isOpen(0) && g_money == 100, "theatre : pas assez d'argent, porte fermee");
        g_money = 2000;
        drawShop();
        check(use() && g_plan.isOpen(0) && g_money == 2000 - g_plan.prices[0], "theatre : porte achetee");
        check(!use() && g_money == 2000 - g_plan.prices[0], "theatre : jamais payee deux fois");
        int bad2 = 0;
        std::set<int> kinds;
        for (const Gun& g : g_plan.guns) {
            kinds.insert(g.kind);
            g_mePos = {g.at.x + g.nx * 0.6f + kX, g.at.y + g.ny * 0.6f + kY, g.floor + kZ + 0.95f};
            const uint32_t w = gunHash(g.kind);
            const int price = kWall[g.kind].price;
            g_carry.erase(w), g_jobs.clear(), g_money = 5000, g_buying = false;
            bad2 += gunNear(in(g_mePos)) == nullptr || (gunNear(in(g_mePos)) && gunNear(in(g_mePos))->kind != g.kind);
            bad2 += !use() || g_money != 5000 - price || g_jobs.size() != 1;
            g_jobs.clear(), g_buying = false, g_carry.insert(w), g_money = 5000;
            drawShop();
            const bool knife = g.kind == 9;
            bad2 += !use() || g_money != (knife ? 5000 : 5000 - price / 2) || g_jobs.size() != (knife ? 0u : 1u);
            g_mePos.z += 4.f;
            bad2 += gunNear(in(g_mePos)) != nullptr;  // depuis l'etage du dessus
            g_carry.erase(w), g_jobs.clear(), g_buying = false;
        }
        check(!bad2 && kinds.size() == std::size(kWall), "theatre : 11 armes murales, puis leurs munitions a moitie prix");
        g_phase = ::Phase::Off;
        g_plan.lockAll();
    }
    g_leaves.assign(g_plan.leaves.size(), me());
    g_doors.assign(g_plan.leaves.size(), Door{}), g_solid.assign(g_plan.leaves.size(), 1);
    const Leaf& l = g_plan.leaves[0];
    openGate(l.gate, 1);
    g_mePos = {l.hinge.x + kX + 0.8f, l.hinge.y + kY + 0.8f, l.hinge.z + l.lo.z + kZ + 0.95f};
    g_calls[box3d::kDrawLightWithRange] = g_calls[id::SET_ENTITY_COLLISION] = 0;
    sky::frame(now() + 1000), sky::frame(now() + 1100);
    check(g_calls[box3d::kDrawLightWithRange] == int(g_plan.lamps.size()) * 2 && g_calls[id::SET_ENTITY_COLLISION] >= 1 && g_doors[0].angle != 0, "theatre : lampes et porte a chaque image");
    for (int k = 2; k < 40; ++k) sky::frame(now() + 1000 + uint64_t(k) * 50);
    check(g_solid[0] == 1 && std::fabs(g_doors[0].angle) == Door::kOpen, "theatre : ouverte, elle arrete de nouveau les corps");
    g_jobs.clear();
    g_phase = ::Phase::Wave;
    g_mePos = {z.pos.x, z.pos.y, z.pos.z + 0.95f}, sky::frame(now() + 4000);
    check(g_jobs.empty() && g_haveLast, "theatre : debout, on retient l'endroit");
    g_climbs = true, g_mePos.x += 0.6f, sky::frame(now() + 4100), g_climbs = false;
    check(g_at[1].z > kZ && std::fabs(g_at[1].x - z.pos.x) < 0.3f && g_jobs.empty(), "theatre : escalade coupee, remis ou il marchait");
    g_mePos.z = kZ - 9, sky::frame(now() + 9000);
    check(g_jobs.size() == 1, "theatre : tombe, remis ou il etait");
    g_jobs.clear(), g_leaves.clear();
    sky::g_want = sky::g_ready = false, sky::g_falls = 0, sky::g_fellAt = 0, g_big = false, g_zones = keep, g_zone = zone, g_mePos = {0, -1.4f, 0};
}

// Les vraies positions : dans la zone, et la boite loin des quatre points d'apparition.
void spotsTest() {
    const struct { const char* zone; float x, y, r, cap; } k[] = {
        {"Prison", -2796.49f, -2839.25f, 150, 2.4f}, {"Junkyard", -8043.38f, 4269.49f, 275, 0.3f},
        {"Port Area / Zone Portuaire", 995.26f, -397.96f, 200, 5.7f}, {"Zoo", 298.58f, 477.43f, 200, 2.2f}};
    for (const auto& z : k) {
        const box3d::Spot* s = box3d::spotFor(z.zone);
        check(s != nullptr, z.zone);
        if (!s) continue;
        const float d = std::hypot(s->pos.x - z.x, s->pos.y - z.y);
        check(d < z.r - 10.f, "boite dans la zone");
        // apparition : au centre, ou a 2,5 m autour en coop (coop::startOffset) ; demi-diagonale de la boite 0,97 m + corps 0,3 m
        for (const auto& o : {std::pair{0.f, 0.f}, {0.f, 2.5f}, {-2.5f, 0.f}, {0.f, -2.5f}})
            check(std::hypot(s->pos.x - z.x - o.first, s->pos.y - z.y - o.second) > 1.27f, "personne n'apparait dans la boite");
        // les « ? » (-Y du modele) regardent la ou le joueur regardait
        const box3d::V3 f = box3d::toWorld(*s, {0, -1, 0});
        check(std::hypot(f.x - s->pos.x + std::sin(z.cap), f.y - s->pos.y - std::cos(z.cap)) < 0.01f, "face avant du bon cote");
        printf("%s : %.1f m du depart\n", z.zone, d);
        if (const box3d::Spot* m = punch::spotFor(z.zone)) {
            const float away = std::hypot(m->pos.x - z.x, m->pos.y - z.y), gap = std::hypot(m->pos.x - s->pos.x, m->pos.y - s->pos.y);
            check(away < z.r - 10.f && away > 4.f, "punch : dans la zone, loin du depart");
            check(gap > 2.f * punch::kUseDist + 1.f, "punch : la touche ne sert jamais aux deux machines");
            printf("%s : pack a punch a %.1f m du depart, %.1f m de la boite\n", z.zone, away, gap);
        }
    }
}

void coopTest(const box3d::Spot& s) {
    std::string err;
    uint16_t port = 0;
    for (uint16_t p = 47811; p < 47831 && !port; ++p)
        if (coop::S.host(p, "Hote", 0, &err)) port = p;
    check(port != 0, "hote ouvert");
    if (!port) return;
    net::Session g;
    const net::Invite to{0x7F000001u, port, coop::S.token()};
    check(g.join(to, "Invite", 0, &err), "invite lance");
    box3d::State gs;
    box3d::Client gc;
    box3d::Grant gg;
    int money = 5000, got = 0;
    std::vector<box3d::NoMsg> refus;
    auto pump = [&](int ms) {
        for (const uint64_t end = now() + ms; now() < end; Sleep(2)) {
            coop::S.poll(now()), g.poll(now());
            for (const net::Event& e : coop::S.take())
                if (e.kind == net::Event::Data) boxw::onData(e.from, e.data);
            for (const net::Event& e : g.take()) {
                if (e.kind != net::Event::Data) continue;
                box3d::StateMsg m;
                box3d::NoMsg n;
                bool paid;
                if (box3d::decode(e.data, now(), &m)) {
                    if (gc.state(gs, m, 1, &paid) && gg.due(gs, 1)) ++got;
                } else if (box3d::decode(e.data, &n) && gc.refused(n, &money)) refus.push_back(n);
            }
            coop::S.flush(now()), g.flush(now());
        }
    };
    pump(400);
    check(g.connected() && g.mySlot() == 1, "invite connecte");
    coop::g_game = true;
    coop::g_mates[1] = {};
    coop::g_mates[1].used = coop::g_mates[1].fresh = true;
    coop::g_mates[1].pos = {0, -1.4f, 0};
    setBox(&s);
    g_phase = ::Phase::Wave, g_round = 2, g_money = 5000;
    pump(100);
    check(gs.serial == boxw::st.serial && gs.serial > 0, "etat de depart recu");
    // L'invite achete, l'hote ne peut pas prendre son arme.
    box3d::BuyMsg b;
    check(gc.buy(gs, box3d::kPrice, &money, &b), "demande");
    g.sendReliable(0, box3d::encode(b));
    pump(100);
    check(gs.phase == BP::Rolling && gs.buyer == 1 && money == 3500 && g_money == 5000, "invite servi, lui seul paie");
    check(gs.pick == boxw::st.pick && gs.seed == boxw::st.seed, "meme tirage des deux cotes");
    check(gs.nextRound == 7 && boxw::st.nextRound == 0, "le delai ne touche que l'acheteur");
    wait(6300), boxw::frame(now()), pump(100);
    check(gs.phase == BP::Offer, "offre vue par l'invite");
    boxw::use();
    check(!boxw::st.taken && gifts() == 0, "l'hote ne vole pas l'arme");
    box3d::TakeMsg k;
    check(gc.take(gs, 1, &k), "prise demandee");
    g.sendReliable(0, box3d::encode(k));
    pump(100);
    check(got == 1 && gifts() == 0, "arme chez l'invite seulement");
    wait(1000), boxw::frame(now()), pump(100);
    // L'invite retente : refus, argent rendu. L'hote, lui, peut jouer.
    check(gc.buy(gs, box3d::kPrice, &money, &b), "seconde demande");
    g.sendReliable(0, box3d::encode(b));
    pump(100);
    check(refus.size() == 1 && refus[0].why == box3d::No::Round && refus[0].round == 7 && money == 3500, "refus : argent rendu, bonne manche");
    boxw::use();
    pump(100);
    check(boxw::st.phase == BP::Rolling && g_money == 3500 && gs.buyer == 0 && gs.nextRound == 7 && boxw::st.nextRound == 7,
          "l'hote joue dans la meme manche");
    wait(6300), boxw::frame(now());
    boxw::use();
    pump(100);
    check(gifts() == 1 && got == 1 && gs.taken, "arme de l'hote chez l'hote");
    wait(1000), boxw::frame(now()), pump(50);
    g_round = 7;
    check(gc.buy(gs, box3d::kPrice, &money, &b), "manche 7");
    g.sendReliable(0, box3d::encode(b));
    pump(100);
    check(gs.phase == BP::Rolling && gs.buyer == 1 && gs.nextRound == 12, "invite resservi a la manche 7");
    boxw::playerLeft(1);
    check(boxw::st.phase == BP::Closing && !boxw::st.taken && boxw::nextBy[1] == 0, "acheteur parti : boite refermee");
    g.close(), coop::S.close();
    coop::g_game = false;
}

// Portes a plusieurs, en vrai reseau local : l'hote decide, tout le monde voit la meme chose, personne ne paie pour rien.
void doorsCoopTest() {
    using namespace theatre;
    const auto keep = g_zones;
    const int zone = g_zone;
    g_phase = ::Phase::Off, g_zones.clear(), sky::addZone();
    g_zone = int(g_zones.size()) - 1;
    check(g_zones.back().map && prepare(g_zones.back()), "coop : carte perso lue");
    sky::reset(g_zones.back()), sky::g_ready = true;
    std::string err;
    uint16_t port = 0;
    for (uint16_t p = 47831; p < 47851 && !port; ++p) if (coop::S.host(p, "Hote", 0, &err)) port = p;
    net::Session g;
    check(port && g_big && g.join({0x7F000001u, port, coop::S.token()}, "Invite", 0, &err), "portes : partie a deux");
    std::vector<DoorsMsg> seen_;
    const auto pump = [&](int ms) {
        for (const uint64_t end = now() + uint64_t(ms); now() < end; Sleep(2)) {
            coop::S.poll(now()), g.poll(now());
            for (const net::Event& e : coop::S.take()) if (e.kind == net::Event::Data) shopData(e.from, e.data);
            for (const net::Event& e : g.take()) {
                if (e.kind != net::Event::Data || e.data[0] != kMsgDoors) continue;
                net::Reader r(e.data);
                r.u8();
                DoorsMsg m;
                m.open = r.u16(), m.sides = r.u16(), m.gate = r.u8(), m.buyer = r.u8();
                if (!r.bad) seen_.push_back(m);
            }
            coop::S.flush(now()), g.flush(now());
        }
    };
    pump(400);
    coop::g_game = true, g_phase = ::Phase::Wave, g_money = 5000;
    coop::g_mates[1] = {};
    coop::g_mates[1].used = coop::g_mates[1].fresh = true;
    const auto front = [&](int gate) {
        for (const Leaf& l : g_plan.leaves) if (l.gate == gate) { const V m = Door::middle(l); return Vector3{m.x + kX + (Door::alongX(l) ? 0.f : 1.f), m.y + kY + (Door::alongX(l) ? 1.f : 0.f), m.z + kZ + 0.95f}; }
        return Vector3{};
    };
    const auto ask = [&](int gate) { net::Writer w; w.u8(kMsgBuy).u8(uint8_t(gate)).u8(1); g.sendReliable(0, w.b); pump(80); };
    coop::g_mates[1].pos = front(5);
    ask(1);
    check(!g_plan.isOpen(1) && seen_.size() == 1 && seen_[0].buyer == 255 && !seen_[0].open, "portes : invite trop loin, refuse et rembourse");
    coop::g_mates[1].pos = front(1);
    ask(1);
    check(g_plan.isOpen(1) && g_money == 5000 && seen_.size() == 2 && seen_[1].open == 2 && seen_[1].buyer == 1 && seen_[1].sides == 2, "portes : l'invite ouvre pour tout le monde, l'hote ne paie rien");
    ask(1);
    check(seen_.size() == 3 && seen_[2].buyer == 255 && seen_[2].open == 2, "portes : deja ouverte, la seconde demande est remboursee");
    g_mePos = front(0);
    check(use() && g_plan.isOpen(0) && g_money == 5000 - g_plan.prices[0], "portes : l'hote ouvre");
    pump(80);
    check(seen_.size() == 4 && seen_[3].open == 3 && seen_[3].buyer == 0, "portes : l'invite voit celle de l'hote");
    net::Writer bad;
    bad.u8(kMsgBuy).u8(200).u8(1);
    g.sendReliable(0, bad.b), g.sendReliable(0, {kMsgBuy}), pump(80);
    check(g_plan.opened() == 3, "portes : demandes abimees ignorees");
    g.close(), coop::S.close();
    // Cote invite
    {
        net::Session h;
        uint16_t q = 0;
        for (uint16_t p = 47851; p < 47871 && !q; ++p) if (h.host(p, "Hote", 0, &err)) q = p;
        g_plan.lockAll(), g_sides = 0;
        check(q && coop::S.join({0x7F000001u, q, h.token()}, "Invite", 0, &err), "portes : invite");
        int asked = 0;
        const auto pump2 = [&](int ms) {
            for (const uint64_t end = now() + uint64_t(ms); now() < end; Sleep(2)) {
                h.poll(now()), coop::S.poll(now());
                for (const net::Event& e : h.take()) if (e.kind == net::Event::Data && e.data[0] == kMsgBuy) ++asked;
                for (const net::Event& e : coop::S.take()) if (e.kind == net::Event::Data) shopData(e.from, e.data);
                h.flush(now()), coop::S.flush(now());
            }
        };
        pump2(400);
        const auto state = [&](uint16_t open, int gate, int buyer) { net::Writer w; w.u8(kMsgDoors).u16(open).u16(open).u8(uint8_t(gate)).u8(uint8_t(buyer)); h.sendReliable(-1, w.b); pump2(80); };
        check(coop::guestGame(), "portes : on est l'invite");
        const int price = g_plan.prices[0];
        g_money = 5000, g_mePos = front(0);
        check(use() && g_money == 5000 - price && !g_plan.isOpen(0), "portes : invite, payee d'avance, fermee jusqu'a la reponse");
        use(), pump2(80);
        check(asked == 1 && g_money == 5000 - price, "portes : une seule demande a la fois");
        state(1, 0, coop::mySlot());
        check(g_plan.isOpen(0) && g_money == 5000 - price && g_asked < 0, "portes : invite servi");
        g_mePos = front(1), use(), pump2(40), state(3, 1, 0);
        check(g_plan.isOpen(1) && g_money == 5000 - price, "portes : devance par l'hote, argent rendu");
        const int m0 = g_money;
        g_mePos = front(2), use(), g_askedAt -= 9000, shopFrame(now());
        check(!g_plan.isOpen(2) && g_money == m0, "portes : l'hote ne repond pas, argent rendu");
        h.close(), coop::S.close();
    }
    coop::g_game = false, g_phase = ::Phase::Off;
    g_leaves.clear();
    sky::g_want = sky::g_ready = false, g_big = false, g_zones = keep, g_zone = zone, g_mePos = {0, -1.4f, 0};
    g_jobs.clear();
}

// Fin du chargement : on ne rend la main qu'une fois tout pose et les images regulieres.
void loadingTest() {
    g_phase = ::Phase::Preparing;
    g_prep = Prep{77};
    uint64_t t = 1000;
    bool done = false;
    int n = 0;
    for (; !done && n < 2000; ++n) t += 16, done = settled(16, t);
    check(done && t > 2900 && t < 3300, "chargement : images regulieres pendant 2 s, puis on joue");
    g_prep = Prep{77}, t = 1000, done = false;
    for (n = 0; !done && n < 2000; ++n) { const double ms = n && n < 200 && n % 20 == 0 ? 180 : 16; t += uint64_t(ms), done = settled(ms, t); }
    check(done && t > 1000 + 180 * 9 + 171 * 16 + 1900, "chargement : tant qu'il y a des a-coups, on attend");
    g_prep = Prep{77}, t = 1000, done = false;
    for (n = 0; !done && n < 2000; ++n) t += 90, done = settled(90, t);
    check(done && t < 3500, "chargement : un PC lent mais regulier n'attend pas");
    g_prep = Prep{77}, t = 1000, done = false;
    for (n = 0; !done && n < 2000; ++n) { const double ms = n % 10 ? 16 : 300; t += uint64_t(ms), done = settled(ms, t); }
    check(done && t < 14000, "chargement : 12 s d'attente au plus");
    g_jobs.clear(), g_loading = false;
    {   // Avancement : dans l'ordre des etapes, il monte de 0 a 100 % sans reculer ; ce qui est affiche ne le depasse pas
        const ::Phase was = g_phase;
        g_phase = ::Phase::Preparing;
        progress::reset();
        bool up = progress::g_at == 0.f, under = true;
        float last = 0.f;
        uint64_t at = 1000;
        const auto seen = [&] {
            up = up && progress::g_at >= last, last = progress::g_at;
            for (int k = 0; k < 5; ++k) under = under && progress::drawn(at += 30) <= progress::g_at;
        };
        for (size_t k = 0; k < 35; ++k) progress::set(progress::MAP, k, 35, "Map pieces"), seen();
        check(progress::g_what == "Map pieces 35/35" && progress::g_at > 0.4f && progress::g_at < 0.44f, "progression : morceaux comptes");
        progress::set(progress::GUNS, 0.f, "Your weapons"), seen();
        progress::g_models = 16;
        for (int k = 0; k < 16; ++k) progress::model("x"), seen(), ++progress::g_modelsDone;
        for (size_t k = 0; k < 48; ++k) progress::set(progress::VIEWS, k, 48, "View"), seen();
        progress::set(progress::CALM, 0.5f, "y"), seen();
        progress::set(progress::CALM, 0.1f, "y"), seen();
        progress::set(progress::CALM, 3.f, "y"), seen();
        for (int k = 0; k < 20; ++k) seen();
        check(up && under && progress::g_at == 1.f && int(progress::g_drawn * 100.f + 0.01f) == 100, "progression : 0 a 100 %, jamais en arriere");
        g_phase = ::Phase::Wave, progress::set(progress::MAP, 0.f, "z");
        check(progress::g_what == "y", "progression : rien ne bouge hors du lancement");
        progress::reset(), g_phase = was;
    }
    perks::g_setting = true;
    g_prep = Prep{now()};
    loadRest(g_prep.startedAt);
    check(g_loading && g_jobs.size() == 1, "chargement : machines pas finies, l'ecran reste");
    g_jobs.clear();
    loadRest(g_prep.startedAt + 1);
    check(g_jobs.empty(), "chargement : ancienne partie, rien");
    // Un seul ecran : la carte posee, il reste jusqu'a finishStart
    for (const bool cover : {true, false}) {
        g_zones.push_back({"Essai 2", {5, 5, 5}, 0.f, 50.f});
        g_cover = cover, g_loading = false;
        const uint64_t keep = g_prep.startedAt;
        g_prep.startedAt = 0;
        g_loading = true;
        teleportTo(Vector3{5, 5, 5}, 0.f);
        check(g_loading == cover, cover ? "chargement : la zone est la, l'ecran ne s'enleve pas" : "teleportation simple : l'ecran s'enleve");
        g_prep.startedAt = keep, g_zones.pop_back();
    }
    g_jobs.clear();
    g_phase = ::Phase::Stopping, loadRest(g_prep.startedAt);
    check(g_jobs.empty(), "chargement : partie arretee, on n'insiste pas");
    cine::g_step = cine::S_SKY, cine::g_id = 5, loadRest(g_prep.startedAt);
    check(!cine::on() && g_jobs.empty(), "chargement : arrete dans le ciel, la camera est rendue");
    // Avec la camera : elle attend dans le ciel tant que tout n'est pas la
    g_phase = ::Phase::Preparing, cine::g_step = cine::S_SKY, cine::g_ready = false;
    loadRest(g_prep.startedAt);
    check(!cine::g_ready && !g_loading && g_jobs.size() == 1, "chargement : la camera reste dans le ciel, pas d'ecran");
    cine::g_step = cine::S_OFF, g_jobs.clear();
    perks::g_setting = false, g_loading = false, g_phase = ::Phase::Off;
}
// Zombies du mod : melange egal, anciens modeles en secours, copies en coop
void modelsTest() {
    std::vector<ZModel> before(std::begin(g_models), std::end(g_models));
    std::set<uint64_t> keys;
    for (const ZModel& m : g_models) keys.insert(m.key);
    check(keys.size() == std::size(g_models), "zombies : cles toutes differentes");
    g_calls.clear(), loadOwnModels(8000);
    check(!ownReady() && !g_calls[id::REQUEST_MODEL], "zombies : sans le chargeur, rien n'est demande ni attendu");
    useOldModels();
    check(copyModel(g_models[2].key, 5) == g_models[kOwnModels + 2].key, "zombies : invite sans les notres, ancien modele");
    check(copyModel(0x1234, 5) == 0x1234, "zombies : invite sans les notres, ancien modele garde");
    for (size_t i = 0; i < std::size(g_models); ++i) g_models[i].ok = i < kOwnModels;
    std::map<const ZModel*, int> n;
    for (size_t i = 0; i < 80 * kOwnModels; ++i) ++n[nextModel()];
    bool even = n.size() == kOwnModels;
    for (const auto& [m, k] : n) even = even && m && m < g_models + kOwnModels && std::abs(k - 80) <= 1;
    check(even, "zombies : les huit sortent autant les uns que les autres, jamais les anciens");
    check(copyModel(g_models[2].key, 5) == g_models[2].key && copyModel(g_models[kOwnModels].key, 5) == g_models[5].key, "zombies : invite avec les notres");
    for (size_t i = 0; i < kOwnModels; ++i) g_models[i].ok = i == 6;
    check(copyModel(g_models[2].key, 5) == g_models[6].key && nextModel() == &g_models[6] && nextModel() == &g_models[6], "zombies : un seul pret, il remplace les autres");
    g_models[6].ok = false;
    check(!nextModel(), "zombies : aucun modele, rien ne sort");
    std::copy(before.begin(), before.end(), g_models);
}
// Manches speciales : que des chiens, en feu, deux balles, corps efface dans une gerbe de flammes sans degat
void houndsTest() {
    const auto kinds = std::vector<Species>(std::begin(g_species), std::end(g_species));
    const auto was = g_zpos;
    const int kills = g_kills, round = g_round, hp = g_hp;
    for (int tier = 1; tier <= 12; ++tier) {
        startRound(tier * 5);
        const int want = std::min(16 + 4 * tier, 40);
        check(g_special && g_toSpawn == want && int(g_queue.size()) == want && g_maxAlive == 5, "chiens : 20, 24... 40 a tuer, 5 a la fois");
        check(std::all_of(g_queue.begin(), g_queue.end(), [](int s) { return s == kHound; }), "chiens : aucun autre animal");
    }
    check(biteDamage(kHound, 200) == 3 && biteDamage(kHound, 1000) == 15, "chiens : morsures trois fois moins fortes");
    uint64_t t = now();
    const auto fresh = [&] {
        g_z.clear(), g_z.emplace_back(), g_gone = 0, g_dead = false, g_burns = false, g_blast.clear(), g_calls.clear();
        Zombie& z = g_z[0];
        z.ped.a = z.ped.b = 900, z.species = kHound, z.hp = g_species[kHound].hp, g_hp = kBuf, z.lastHp = kBuf;
        g_zpos[900] = {4, 5, 6}, g_mePos = {0, 0, 0};
    };
    g_exists = g_deletes = true;
    for (int n : {5, 25, 60}) {
        g_round = n;
        fresh();
        hounds::tick(t += 600);
        check(g_calls[hounds::kFxLoopBone] == 3 && g_calls[hounds::kFxEvolve] == 6 && g_z[0].flames[2] == 78, "chiens : trois flammes accrochees");
        check(!g_burns && !g_calls[id::START_ENTITY_FIRE] && g_calls[hounds::kSetProofs] == 1 && g_calls[hounds::kMutePain] == 1, "chiens : jamais le vrai feu, pas de cris");
        g_burns = true;
        hounds::tick(t += 16), hounds::tick(t += 600);
        check(!g_burns, "chiens : allume par autre chose, eteint aussitot");
        check(g_calls[hounds::kFxLoopBone] == 3, "chiens : les flammes ne sont pas relancees pour rien");
        for (int i = 0; i < 400; ++i) g_hp -= 3, trackHits();
        check(g_z[0].hp == 2.f && !g_z[0].dead && g_hp == kBuf, "chiens : leurs flammes ne les blessent pas");
        g_hp -= 40, trackHits();
        check(!g_z[0].dead && g_blast.empty(), "chiens : une balle ne suffit pas");
        g_hp -= 40, trackHits();
        check(g_calls[zanim::kFxStop] == 3 && !g_z[0].flames[0], "chiens : flammes retirees avec le corps");
        check(g_z[0].dead && g_gone == 900 && g_z[0].diedAt == 0 && !g_visible[900], "chiens : morts a la deuxieme balle, corps efface aussitot");
        float at[3], dmg;
        check(g_blast.size() == 7, "chiens : explosion, 7 valeurs");
        memcpy(at, &g_blast[0], 12), memcpy(&dmg, &g_blast[3], 4);
        check(at[0] == 4 && at[1] == 5 && at[2] == 6 && int(g_blast[2]) == 2 && dmg == 0.f && int(g_blast[5]) == 0, "chiens : flammes la ou il etait, visibles, sans degat");
        const int out = g_calls[id::STOP_FIRE_IN_RANGE];
        hounds::tick(now() + 1000);
        check(g_calls[id::STOP_FIRE_IN_RANGE] == out + 1 && hounds::g_bursts.empty() && hounds::g_fireUntil, "chiens : la gerbe s'eteint, le joueur reste protege");
        hounds::tick(hounds::g_fireUntil);
        check(!hounds::g_fireUntil, "chiens : plus rien ne brule ensuite");
    }
    fresh();
    for (int i = 0; i < 60; ++i) hounds::brake(g_z[0], 15.f);
    check(std::fabs(std::hypot(g_pushed.x, g_pushed.y) - hounds::kTopSpeed) < 0.01f && g_pushed.z == 1.f && g_z[0].stride == 1.8f, "chiens : freines, sans toucher a la hauteur");
    g_calls.clear(), hounds::brake(g_z[0], 5.f);
    check(!g_calls[id::SET_ENTITY_VELOCITY] && g_calls[hounds::kMaxPace] == 1, "chiens : vitesse normale, laisses tranquilles");
    fresh(), g_z[0].size = 1.3f;
    const auto rise = [&](float high) { g_calls.clear(), g_zpos[900] = {4, 5, 10.f + high}, hounds::stand(g_z[0], 10.f); return g_at[900].z - 10.f; };
    check(std::fabs(rise(0.05f) - 0.546f) < 0.01f, "chiens : tres enfonce, remis debout d'un coup");
    const float some = rise(0.35f);
    check(some > 0.39f && some < 0.5f, "chiens : un peu enfonce, remonte sans a-coup");
    rise(0.54f);
    check(!g_calls[id::SET_ENTITY_COORDS_NO_OFFSET], "chiens : bien pose, laisse tranquille");
    rise(1.5f);
    check(!g_calls[id::SET_ENTITY_COORDS_NO_OFFSET], "chiens : en plein saut, laisse tranquille");
    startRound(1);
    check(std::fabs(g_runnerChance - 0.10f) < 1e-4f, "coureurs : 10 % a la manche 1");
    startRound(2);
    check(std::fabs(g_runnerChance - 0.15f) < 1e-4f, "coureurs : 5 % de plus par manche");
    g_species[kHound].ok = false;
    check(usableSpecies(kHound) == 1, "chiens : sans notre modele, un chien du jeu");
    g_exists = true, g_deletes = false, g_gone = 0, g_burns = false, g_special = false, g_queue.clear(), g_z.clear(), g_visible.clear();
    std::copy(kinds.begin(), kinds.end(), g_species);
    g_zpos = was, g_kills = kills, g_round = round, g_hp = hp, hounds::end(), resetBonuses();
}
// Marche, course et attaque des zombies (zanims.h)
void animsTest() {
    const auto before = g_zpos;
    const uint32_t kWalk = zanim::kClips[1].hash, kRun = zanim::kClips[2].hash, kHit = zanim::kClips[3].hash;
    g_phase = ::Phase::Wave, g_mePos = {0, 0, 0}, g_dead = false, g_hp = g_maxHp = 200, g_origMaxHp = 200;
    zanim::g_on = zanim::g_react = true, zanim::g_seen = zanim::g_miss = 0;
    const uint64_t t0 = now() + 100000;
    uint64_t t = t0;
    const auto fresh = [&](float y, float speed, bool runner = false, int species = -1) {
        g_z.clear(), g_z.emplace_back();
        Zombie& z = g_z[0];
        z.ped.a = z.ped.b = 900, z.runner = runner, z.species = species, z.lastNear = z.lastSeen = z.lastMove = z.born = t, z.nextVoice = ~0ull;
        g_zpos[900] = {0, y, 0}, g_zspeed[900] = speed, g_zhead[900] = 3.14159f;  // il regarde le joueur
        g_played.clear(), g_order.clear(), g_calls.clear(), g_blows = g_blowHp = 0, g_fights = false, g_plays = true;
    };
    const auto run = [&](uint64_t ms) { for (const uint64_t end = t + ms; t < end; t += 16) zanim::frame(t); };
    fresh(10.f, 1.3f), run(4000);
    check(!g_played.empty() && g_played.back().clip == kWalk && g_played[0].dict == zanim::kDict, "animations : il marche avec notre marche");
    check(g_played.back().mask == zanim::kNoMover && g_played.back().flags == 1 && g_played.back().task == 1, "animations : en boucle, sans toucher au deplacement");
    check(std::fabs(g_played.back().rate - 1.3f / 1.1f) < 0.15f && g_played.size() <= 6, "animations : cadence de sa vitesse, sans relances en rafale");
    g_zspeed[900] = 3.6f, run(1500);
    check(g_played.back().clip == kRun && std::fabs(g_played.back().rate - 3.6f / 3.2f) < 0.2f, "animations : il court avec notre course");
    const size_t many = g_played.size();
    run(4000);
    check(g_played.size() == many, "animations : course stable, aucune relance");
    g_plays = false, run(700), g_plays = true;
    check(g_played.size() > many, "animations : coupee par le jeu, relancee");
    g_zspeed[900] = 0.f, run(1500);
    check(g_z[0].anim == 0 && g_calls[id::CLEAR_PED_SECONDARY_TASK] > 0, "animations : a l'arret, plus de marche");

    fresh(1.3f, 1.2f), run(480);
    check(g_played.size() == 1 && g_played[0].clip == kHit && g_played[0].mask == 0 && g_played[0].task == 0 && g_blows == 0, "attaque : notre geste, corps entier, rien avant que la main arrive");
    run(60);
    check(g_blows == 1 && g_blowHp == 10, "attaque : premier coup a 0,5 s, 5 % de la vie");
    check(g_played.back().who == 1 && g_played.back().dict == zanim::kReact && g_played.back().mask == zanim::kUpperOnly && g_played.back().ms == 650, "attaque : le joueur encaisse, haut du corps");
    run(260);
    check(g_blows == 2, "attaque : deuxieme coup a 0,73 s");
    run(500);
    check(g_blows == 2 && g_z[0].hitAt, "attaque : deux coups par geste, pas plus");
    run(200);
    check(!g_z[0].hitAt, "attaque : finie a 1,4 s");
    run(3000);
    check(g_blows >= 4 && g_blows <= 6, "attaque : il recommence");
    g_maxHp = 500, g_blowHp = g_blows = 0, run(4000), g_maxHp = 200;
    check(g_blows && g_blowHp == 10 * g_blows, "attaque : Mastodonte ne rend pas les coups plus forts");

    fresh(1.3f, 1.2f), run(200), g_zpos[900] = {0, 3.f, 0}, run(1000);
    check(g_blows == 0, "attaque : esquivee en reculant");
    fresh(1.3f, 1.2f), run(460), g_zpos[900] = {0, -1.3f, 0}, run(500);
    check(g_blows == 0, "attaque : esquivee en passant derriere lui");
    fresh(1.3f, 1.2f), g_zhead[900] = 0.f, run(560);
    check(g_blows == 1 && std::fabs(std::remainder(g_zhead[900] - 3.14159f, 6.2831853f)) < 0.05f, "attaque : il se tourne vers le joueur");
    fresh(1.3f, 1.2f), g_zpos[900].z = 3.f, run(1000);
    check(g_played.empty() || g_played[0].clip != kHit, "attaque : pas d'un etage a l'autre");
    fresh(1.3f, 1.2f), run(200), g_z[0].dead = true, run(1000);
    check(g_blows == 0 && !g_z[0].hitAt, "attaque : tue en plein geste, plus de coup");
    fresh(1.3f, 1.2f), g_dead = true, run(1000), g_dead = false;
    check(g_blows == 0 && std::none_of(g_played.begin(), g_played.end(), [&](const Played& a) { return a.clip == kHit; }), "attaque : joueur mort, on arrete");

    // Jamais le combat du jeu pour un zombie, a toute distance ; les chiens le gardent
    for (const bool runner : {false, true})
        for (const float y : {30.f, 6.f, 2.f, 1.2f}) {
            fresh(y, 1.f, runner), g_fights = y < 3.f;
            setupZombie(g_z[0], me());
            for (int k = 0; k < 40; ++k) updateZombies(), run(100);
            check(g_calls[id::TASK_COMBAT_PED] == 0, "attaque : jamais le combat du jeu");
            check(y < 1.5f || g_calls[id::TASK_GO_TO_ENTITY] > 0, "attaque : il va vers le joueur");
        }
    fresh(10.f, 1.f), g_fights = true, run(500);
    check(g_calls[id::CLEAR_PED_TASKS_IMMEDIATELY] > 0, "attaque : remis en combat par le jeu, il en sort");
    fresh(3.f, 1.f, false, 0), updateZombies();
    check(g_calls[id::TASK_COMBAT_PED] == 1 && gameCombat(kHound), "animaux : rien ne change");
    run(1000);
    check(g_played.empty(), "animaux : pas d'animation de zombie");

    // Sortie du sol a l'apparition
    const uint32_t kRise = zanim::kClips[zanim::RISE].hash;
    const auto buried = [&] { fresh(1.2f, 0.f), g_visible[900] = false, g_calls.clear(); return zanim::bury(g_z[0]); };
    check(buried() && g_z[0].rise == 1, "sortie du sol : le zombie attend, cache");
    zanim::frame(t), t += 16;
    check(g_played.size() == 1 && g_played[0].clip == kRise && g_played[0].mask == 0 && !g_visible[900], "sortie du sol : le clip part avant qu'on le voie");
    run(200);
    check(g_visible[900] && g_calls[zanim::kFxLoopAt] == 1, "sortie du sol : visible, un seul effet de terre");
    g_calls.clear(), updateZombies();
    check(g_calls[id::TASK_COMBAT_PED] == 0 && g_z[0].nextTask == 0, "sortie du sol : aucune tache pendant qu'il sort");
    run(2000);
    check(g_z[0].rise == 2 && g_played.size() == 1 && g_blows == 0 && g_z[0].dust == 0, "sortie du sol : ni attaque ni marche avant la fin, terre arretee");
    run(1500);
    check(g_z[0].rise == 0 && g_played.size() > 1 && g_played[1].clip == kHit, "sortie du sol : ensuite il attaque");
    fresh(10.f, 0.f), g_visible[900] = false, zanim::bury(g_z[0]), run(2560), g_zspeed[900] = 1.3f, run(600);
    check(g_z[0].anim == zanim::WALK && g_played.back().clip == kWalk && g_played[1].phase == 0.f, "sortie du sol : il enchaine sur le debut de la marche");
    buried(), run(300), g_z[0].dead = true, zanim::frame(t);
    check(g_z[0].rise == 0 && g_z[0].dust == 0, "sortie du sol : tue en route, plus rien ne reste");
    buried(), g_plays = false, run(500);
    check(g_z[0].rise == 0 && g_visible[900] && zanim::active(), "sortie du sol refusee : il apparait debout");
    fresh(10.f, 1.f, false, 0);
    check(!zanim::bury(g_z[0]), "animaux : ils ne sortent pas du sol");
    buried(), g_z[0].copy = true, zanim::frame(t);
    check(g_z[0].rise == 1 && g_played.empty(), "invite : attend la position de l'hote");
    { sync::Pose p{}; p.ms = 1, p.vel = {1.2f, 0, 0}; g_z[0].track.push(p); zanim::frame(t); }
    check(g_z[0].rise == 0 && g_visible[900] && g_played.empty(), "invite : un zombie deja en marche ne ressort pas du sol");

    // Le jeu refuse nos clips : retour au combat d'avant
    fresh(1.3f, 1.2f), zanim::g_seen = zanim::g_miss = 0;
    zanim::frame(t), g_plays = false, run(60000);
    check(!zanim::active() && gameCombat(-1), "refus des clips : le combat du jeu revient");
    g_calls.clear(), updateZombies();
    check(g_calls[id::TASK_COMBAT_PED] == 1, "refus des clips : il attaque comme avant");

    std::string why;
    uint32_t file = 0;
    check(box3d::load::checkFile(L"assets\\anims\\undead_anims.zcd", &why, zanim::kZcdVersion) && !box3d::load::checkFile(L"assets\\anims\\undead_anims.zcd", &why), "fichier des animations entier");
    (void)file;
    zanim::g_on = zanim::g_react = false, g_z.clear(), g_zpos = before, g_phase = ::Phase::Off, g_jobs.clear(), g_origMaxHp = 0, g_plays = true, g_fights = false;
}
// readable() est appele plusieurs fois par image : il ne doit rien couter, meme au milieu d'un gros bloc comme ceux du jeu.
void readableTest() {
    const size_t big = 1ull << 30;
    char* a = static_cast<char*>(VirtualAlloc(nullptr, big, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    char* b = static_cast<char*>(VirtualAlloc(nullptr, 0x4000, MEM_RESERVE, PAGE_READWRITE));
    if (!a || !b) { check(false, "memoire lisible : essai impossible"); return; }
    for (size_t i = 0; i < big; i += 4096) a[i] = 1;
    LARGE_INTEGER f, q0, q1;
    QueryPerformanceFrequency(&f), QueryPerformanceCounter(&q0);
    bool ok = true;
    for (int i = 0; i < 1000; ++i) ok = ok && readable(uint64_t(a) + size_t(i) * 4096, 0x18);
    QueryPerformanceCounter(&q1);
    const double each = double(q1.QuadPart - q0.QuadPart) * 1000.0 / double(f.QuadPart) / 1000.0;
    printf("memoire lisible : %.5f ms par question dans un bloc de 1 Go\n", each);
    check(ok && each < 0.05, "memoire lisible : la question ne coute rien dans un gros bloc");
    DWORD old;
    VirtualAlloc(b, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    VirtualAlloc(b + 0x1000, 0x1000, MEM_COMMIT, PAGE_READONLY);
    const uint64_t p = uint64_t(b);
    check(readable(p, 8) && readable(p + 0x1000, 8) && readable(p + 0xFFC, 8) && !readable(p + 0x1FFC, 8) && !readable(p + 0x2000, 8), "memoire lisible : page absente refusee, a cheval aussi");
    VirtualProtect(b + 0x1000, 0x1000, PAGE_NOACCESS, &old);
    check(!readable(p + 0x1000, 8) && !readable(0, 8) && !readable(0x8000, 8) && !readable(~0ull - 4, 8) && !readable(0x00FFFFFFFFFFFFF0ull, 8), "memoire lisible : adresses interdites refusees");
    VirtualFree(a, 0, MEM_RELEASE), VirtualFree(b, 0, MEM_RELEASE);
}

// Bonus au sol : pose la ou l'ennemi meurt, traverse, active au contact, disparait au bout de 30 s.
void dropsTest() {
    using namespace drops;
    const box3d::Spot *b0 = boxw::spot, *p0 = punch::spot;
    boxw::spot = punch::spot = nullptr;
    const int chance = C.bonusChance;
    coop::g_game = false, coop::g_down = false, g_paused = false, g_menuOpen = false;
    g_phase = ::Phase::Wave, g_round = 3, g_special = false, g_dead = false, g_hp = 200, g_wall = 1;
    g_z.clear(), g_jobs.clear();
    each([](int b, Drop& d) { d = Drop{}, d.obj.a = d.obj.b = uint64_t(900 + b * 10 + (&d - g_d[b])), d.ready = true; });
    resetBonuses();
    const auto run = [&](double ms) { for (; ms > 0; ms -= 50) drops::frame(now(), 50); };
    const auto dead = [&](float x) {  // un zombie meurt en x, 0, le milieu du corps a 1 m
        g_zpos[4242] = {x, 0, 1.f};
        Zombie z;
        z.ped.a = z.ped.b = 4242;
        killEnemy(z, "corps", false, 1);
    };
    g_mePos = {0, 0, 1.f};
    C.bonusChance = 0, dead(8.f);
    check(count() == 0, "bonus : 0 % de chances, rien au sol");
    C.bonusChance = 100, dead(8.f);
    check(count() == 1, "bonus : 100 % de chances, un bonus au sol");
    bool idle = true;
    for (double l : g_bonusLeft) idle = idle && l == 0;
    run(1000);
    check(idle && count() == 1 && !g_bonusFxAt, "bonus : rien ne s'active a distance");
    int b = -1;
    uint64_t obj = 0;
    each([&](int k, Drop& d) { if (d.live) b = k, obj = d.obj.a; });
    const Vector3 o = g_at[obj];
    check(b >= 0 && std::fabs(o.x - 8.f) < 0.01f && std::fabs(o.y) < 0.01f && std::fabs(o.z - kHigh) < 0.1f, "bonus : le modele flotte a 1 m du sol, la ou le zombie est mort");
    float lean = 0, sway[2] = {}, yaw = 0;
    for (double a = 0; a < kLifeMs; a += 16) {
        const box3d::V3 r = turn(a);
        lean = std::max(lean, std::acos(std::cos(r.x) * std::cos(r.y))), yaw = std::max(yaw, r.z);
        sway[0] = std::max(sway[0], std::fabs(r.x)), sway[1] = std::max(sway[1], std::fabs(r.y));
    }
    check(yaw > 6.2f && sway[0] > 0.15f && sway[1] > 0.15f && lean < 0.35f, "bonus : tourne et se balance, sans jamais se retourner");
    // chaque sorte s'active en passant dessus
    resetBonuses();
    drops::spawn(B_INSTA, {3, 0, 1}), g_mePos = {3, 0, 1};
    run(300);
    check(count() == 1 && !bonusOn(B_INSTA), "bonus : pas ramasse pendant qu'il sort du corps");
    run(300);
    check(count() == 0 && bonusOn(B_INSTA) && g_bonusFx == B_INSTA && g_bonusFxAt, "bonus : passer dessus lance la mort instantanee");
    drops::spawn(B_DOUBLE, {3, 0, 1}), run(600);
    check(bonusOn(B_DOUBLE) && std::fabs(g_bonusLeft[B_DOUBLE] - 60000) < 1, "bonus : points doubles, 60 s");
    drops::spawn(B_NUKE, {3, 0, 1}), run(600);
    check(g_nukeUntil > now(), "bonus : nuke lancee");
    drops::spawn(B_AMMO, {3, 0, 1}), run(600);
    check(count() == 0 && g_bonusFx == B_AMMO, "bonus : munitions max");
    // pause, mort, etage, duree
    resetBonuses();
    drops::spawn(B_INSTA, {3, 0, 1}), run(600 - 200);
    g_paused = true, run(2000), g_paused = false;
    g_mePos = {3, 0, 4.5f}, run(1000);
    check(count() == 1, "bonus : pas ramasse depuis l'etage du dessus");
    g_mePos = {3, 0, 1}, g_paused = true;
    for (int i = 0; i < 100; ++i) drops::frame(now(), 0);
    check(count() == 1, "bonus : rien pendant la pause");
    g_paused = false, coop::g_down = true, run(500);
    check(count() == 1, "bonus : un joueur a terre ne ramasse rien");
    coop::g_down = false, g_mePos = {50, 0, 1};
    run(31000);
    check(count() == 0 && !bonusOn(B_INSTA), "bonus : parti au bout de 30 s sans s'activer");
    // trois du meme : le plus vieux laisse sa place
    drops::spawn(B_NUKE, {1, 0, 1}), run(100), drops::spawn(B_NUKE, {2, 0, 1}), run(100), drops::spawn(B_NUKE, {7, 0, 1});
    bool one = false, seven = false;
    each([&](int, Drop& d) { one = one || (d.live && d.at.x == 1.f), seven = seven || (d.live && d.at.x == 7.f); });
    check(count() == 2 && !one && seven, "bonus : le plus vieux laisse sa place");
    // nuke : aucun bonus ; manche speciale : munitions max au dernier mort
    resetBonuses();
    {
        g_zpos[4242] = {9, 0, 1};
        Zombie z;
        z.ped.a = z.ped.b = 4242;
        killEnemy(z, "nuke", false, 1);
    }
    check(count() == 0, "bonus : les morts de la nuke n'en laissent pas");
    g_special = true, coop::roundCash(100), g_special = false;
    check(count() == 1 && g_d[B_AMMO][0].live && g_d[B_AMMO][0].at.x == 9.f, "bonus : manche speciale, munitions max la ou tombe le dernier");
    // invite en coop : seulement pour ses propres morts, la ou son zombie est tombe chez lui
    {
        resetBonuses(), g_mePos = {50, 0, 1}, g_zpos[4243] = {12, 0, 1};
        const auto copy = [&](int who, bool nuke) {
            g_z.clear();
            Zombie z;
            z.ped.a = z.ped.b = 4243, z.zid = 77, z.copy = true;
            g_z.push_back(z);
            coop::killCopy(77, who, 50, false, nuke);
            return count();
        };
        const int other = copy(coop::mySlot() + 1, false), burnt = copy(coop::mySlot(), true), mine = copy(coop::mySlot(), false);
        float x = 0;
        each([&](int, Drop& d) { if (d.live) x = d.at.x; });
        check(!other && !burnt && mine == 1 && x == 12.f, "bonus : invite, un bonus pour ses morts a lui");
        g_z.clear(), g_zpos.erase(4243);
    }
    // modele efface par le jeu ou absent : l'icone reste, et s'active pareil
    resetBonuses(), g_d[B_DOUBLE][0].ready = false, g_mePos = {50, 0, 1};
    drops::spawn(B_DOUBLE, {3, 0, 1}), run(600), g_mePos = {3, 0, 1}, run(100);
    check(bonusOn(B_DOUBLE), "bonus : sans modele, il marche aussi");
    drops::spawn(B_NUKE, {60, 0, 1});
    drops::end();
    check(count() == 0 && !g_d[B_NUKE][0].obj.valid() && !GetEnvironmentVariableW(kFlag, nullptr, 0), "bonus : fin de partie, tout est retire");
    resetBonuses();
    g_zpos.erase(4242), C.bonusChance = chance, g_wall = 0, g_z.clear(), g_jobs.clear(), g_money = 0;
    boxw::spot = b0, punch::spot = p0;
}

}  // namespace

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    g_dir = (std::filesystem::temp_directory_path() / (L"undead_gametest_" + std::to_wstring(GetCurrentProcessId()))).wstring();
    std::filesystem::create_directories(g_dir);
    g_zones.push_back({"Essai", {}, 0.f, 120.f});
    g_zone = 0;
    ov::overlayBeginFrame();
    ui::g_textEx = drawTextEx;
    ui::g_measure = [](const char* t, float size, int, float) { return float(strlen(t)) * size * 0.3f; };
    box3d::Spot s;
    s.set = true, s.heading = 30;
    // 1 : boite, machines, carte ; 2 : theatre et chargement ; 3 : animations des zombies ; rien : tout
    const int part = argc > 1 ? atoi(argv[1]) : 0;
    if (part == 0 || part == 3) modelsTest(), houndsTest(), animsTest();
    if (part == 0 || part == 1) spotsTest(), solo(s), musicTest(), spatialTest(), armsTest(s), punchTest(s), perksTest(), readableTest(), dropsTest(), skyTest(), coopTest(s);
    if (part == 0 || part == 2) flickerTest(), customTest(), theatreTest(), doorsCoopTest(), loadingTest();
    printf("%d verifications, %d echec(s)\n", g_count, g_fail);
    return g_fail != 0;
}
