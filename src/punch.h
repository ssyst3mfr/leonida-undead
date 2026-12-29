// Machine Pack a Punch : ameliore l'arme a feu tenue en main. Inclus dans zombie.cpp apres box3d_game.h.
//
// On paie, l'arme quitte les mains, la machine travaille, puis l'arme revient avec d'autres couleurs et des degats doubles.
// Une seule fois par arme. Chaque joueur a sa propre machine en coop : personne n'attend, et rien ne passe par le reseau
// (les degats doubles partent deja avec chaque coup, voir trackHits et coop::sendHit).
//
// Couleurs : l'arme du jeu garde sa finition, calculee par son shader. On accroche dessus la meme arme peinte par
// tools\box-render\arme3d.js (undead_punch_v1_<nom>.zdr, faite chez le joueur), a peine plus epaisse. Sans ce fichier,
// l'arme est amelioree quand meme, sans changer de couleur.
#pragma once
namespace punch {

constexpr int kPrice = 5000;
constexpr float kDamage = 2.f;
constexpr uint32_t kInMs = 1100, kWorkMs = 3400, kOutMs = 1300, kTotalMs = kInMs + kWorkMs + kOutMs;
constexpr float kUseDist = 2.3f;
constexpr float kSlotZ = 0.83f, kSlotIn = 0.05f, kSlotOut = -0.72f;  // l'ouverture aux rouleaux, dans le repere de la machine (avant = -Y)

constexpr uint64_t kGetWeaponEntity = 0x650F4A03C4C6F56Cull;   // (ped, point d'attache : 0 = main) -> entite
constexpr uint64_t kGetWeaponGuid = 0xC498B5E24B6DE1D7ull;     // (ped, guid*) -> bool : l'arme en main
constexpr uint64_t kRemoveByGuid = 0x6E7EEB7AAE3C48EAull;      // (ped, guid*, u32 raison)
constexpr uint64_t kAttach = 0x54F86920946442C7ull;            // (entite, entite, os, v3, v3 radians, b, b, b, b, ordre)
constexpr uint64_t kDetach = 0x4071352C9B321629ull;            // (entite, b, b)
constexpr uint64_t kIsAttachedTo = 0x6B68FAC1EAB5C3ADull;      // (entite, entite) -> bool
constexpr uint64_t kGetRotation = 0x3CD34B701F635079ull;       // (entite, ordre) -> v3

constexpr uint64_t kGetClip = 0x767F0AE99870FF7Aull;           // (ped, int* balles, guid*) -> bool : chargeur de cette arme
constexpr uint64_t kStartScene = 0x3A047146DD236909ull;        // (u32 scene, bool)
constexpr uint64_t kStopScene = 0xB73045758BE4BD10ull;         // (u32 scene)
// Scene du mixeur du jeu (audio.rpf, DynamicMixer) dont le seul effet est de couper la categorie guns_shots_player,
// sans fondu : les tirs des autres, les impacts et les explosions restent.
constexpr uint32_t kMuteShots = 0x569E694Eu;
constexpr uint64_t kIsShooting = 0x32F80E5ECB9E97D7ull;        // (ped) -> bool

// Une par zone : at(x, y, z, cap), les quatre nombres de F4 > PARAMETRES > COPIER MA POSITION, comme la boite mystere.
// `{}` = pas encore placee : pas de machine dans cette zone.
const box3d::ZoneSpot kSpots[] = {
    {"Prison", box3d::at(-2814.15f, -2809.48f, 12.04f, 3.2f)},
    {"Junkyard", box3d::at(-8016.54f, 4273.62f, 22.15f, 1.4f)},
    {"Port Area", box3d::at(1030.38f, -378.14f, 7.88f, 2.5f)},
    {"Zoo", box3d::at(278.46f, 492.25f, 4.23f, 5.4f)},
    {sky::kName, box3d::inRoom(sky::M_PUNCH)},
};

// Accessoires du jeu remplaces par la machine : meubles d'interieur au moins aussi grands qu'elle.
constexpr uint64_t kHosts[] = {0xE5CB976DABE2C4E9ull /* mint_desk_mail_sorting_01a */,
                               0xC37C3C2B1AD3ADA4ull /* mint_garage_shelf_01a */,
                               0xB5248B4DBF798A27ull /* mint_garage_shelf_03a */,
                               0xE631A32E8950826Eull /* mint_artisan_display_04a */};

// Armes a feu que la machine accepte : les 12 de la boite (kBox), puis celles qu'on n'achete que sur les murs des grandes
// cartes (kWall, theatre_shop.h). skin : couleurs, index dans g_skins ; -1 = amelioree sans changer de couleur, tant que ses
// pieces exactes dans le jeu ne sont pas connues (un autre modele depasserait de l'arme).
// kWallSkin : memes noms que PUNCH_ONLY dans tools\box-render\arme3d.js.
const char* const kWallSkin[] = {"mur_moreland", "mur_dw9", "mur_w10", "mur_type9"};
constexpr int kSkins = kBoxModels + int(std::size(kWallSkin));
struct Gun { uint32_t hash; const char* name; int skin; };
const Gun kWallGun[] = {
    {0xF238661Cu, "Fortune & Son Moreland 850", kBoxModels},
    {0x42A2194Au, "Schlamm DW-9", kBoxModels + 1},
    {0x241C85A2u, "Wortham W-10", kBoxModels + 2},
    {0x817F229Bu, "Zhang Wu Type 9", kBoxModels + 3},
    {0x77080F3Eu, "Wortham W-14", -1},
    {0x01B42DD9u, "Kozlov Hind", -1},
};
Gun gunAt(int i) {
    const int n = int(std::size(kBox));
    return i < n ? Gun{kBox[i].hash, kBox[i].name, kBox[i].model} : kWallGun[i - n];
}
const char* skinName(int i) { return i < kBoxModels ? kBoxModel[i] : kWallSkin[i - kBoxModels]; }

// Milieu de l'arme le long du canon (metres), depuis son origine a la poignee ; ordre de skinName.
constexpr float kMidX[] = {0.008f, 0.007f, 0.045f, 0.179f, 0.084f, 0.f, 0.119f, 0.186f, 0.052f, -0.009f, 0.006f, 0.007f,
                          0.097f, 0.025f, 0.135f, 0.042f};
static_assert(std::size(kMidX) == kSkins);

struct Skin {
    box3d::load::Swap swap;
    Object obj;
    bool ready = false, asked = false, shown = false;
    Entity on;              // arme sur laquelle il est accroche
    bool manual = false;    // l'accroche ne tient pas : replace a chaque image
    int bad = 0, seen = 0;  // images de suite loin de l'arme ; images depuis l'accroche
};
Skin g_skins[kSkins];

struct Upgraded {
    uint32_t hash;
    int missing = 0;  // verifications de suite ou le joueur ne la porte plus
};
std::vector<Upgraded> g_up;

enum class Step : uint8_t { Idle, Taking, Working, Giving };
struct Job {
    Step step = Step::Idle;
    int pick = 0;        // index pour gunAt
    uint64_t at = 0;     // debut du travail (arme retiree)
    int ticks = 0;
    bool sung = false, rung = false;
} g_job;

box3d::load::Swap g_swap;
const box3d::Spot* spot = nullptr;
box3d::Spot placed;
Object base;
bool ready = false;
int lost = 0, g_blip = 0;
unsigned g_run = 0;
uint64_t g_nextCheck = 0;
Clip g_music;  // sons\punch_musique.wav, facultatif : a la place des bruits de la machine
Clip g_shot;   // sons\punch_tir.wav, facultatif : tir d'une arme amelioree
constexpr float kShotVolume = 0.7f, kMusicVolume = 0.8f;
constexpr const wchar_t* kFlag = L"ZOMBIEMODE_PUNCH";

bool inWorld() { return spot && ready; }
bool isUp(uint32_t h) {
    return h && std::any_of(g_up.begin(), g_up.end(), [h](const Upgraded& u) { return u.hash == h; });
}
uint32_t inHand(const Ped& p) {
    alignas(16) uint64_t cur[2] = {};
    return vh::invoke<bool>(id::GET_CURRENT_PED_WEAPON, p, reinterpret_cast<uint64_t>(cur), 0, FALSE) ? uint32_t(cur[0]) : 0;
}
int gunOf(uint32_t h) {  // index pour gunAt, ou -1
    for (int i = 0; h && i < int(std::size(kBox) + std::size(kWallGun)); ++i)
        if (gunAt(i).hash == h) return i;
    return -1;
}
// Multiplicateur des coups du joueur, lu au moment ou le coup touche.
float damage() {
    if (g_up.empty()) return 1.f;
    const Ped p = me();
    return exists(p) && isUp(inHand(p)) ? kDamage : 1.f;
}
void shift(uint64_t dt) { g_job.at += dt; }
float range() {
    const Ped p = me();
    return spot && exists(p) ? box3d::distTo(*spot, coords(p)) : 1e9f;
}

const box3d::Spot* spotFor(const std::string& zone) {
    static box3d::Spot custom;
    if (theatre::g_big) return custom = box3d::inTheatre(sky::M_PUNCH), &custom;
    const std::string n = zone.substr(0, zone.find(" / "));
    for (const box3d::ZoneSpot& z : kSpots)
        if (z.spot.set && _stricmp(n.c_str(), z.zone) == 0) return &z.spot;
    return nullptr;
}

// ---- objets ----
void remember() {
    std::wstring v;
    const auto add = [&](const Object& o) {
        wchar_t s[48];
        if (o.valid()) swprintf_s(s, L"%llx,%llx;", o.a, o.b), v += s;
    };
    add(base);
    for (const Skin& s : g_skins) add(s.obj);
    SetEnvironmentVariableW(kFlag, v.empty() ? nullptr : v.c_str());
}

bool g_muted = false;
void muteGame(bool on) {  // le tir du jeu se tait tant qu'une arme amelioree est en main
    if (g_muted == on) return;
    g_muted = on;
    if (on) vh::invoke<void>(kStartScene, kMuteShots, FALSE);
    else vh::invoke<void>(kStopScene, kMuteShots);
}

void recover() {  // machine laissee par un rechargement du mod en pleine partie
    wchar_t v[1024] = {};
    const DWORD n = GetEnvironmentVariableW(kFlag, v, 1024);
    if (!n || n >= 1024) return;
    for (const wchar_t* p = v; *p; p = wcschr(p, L';') + 1) {
        Object o;
        if (!wcschr(p, L';') || swscanf_s(p, L"%llx,%llx", &o.a, &o.b) != 2) break;
        if (o.valid() && exists(o)) deleteEntity(o);
    }
    SetEnvironmentVariableW(kFlag, nullptr);
    vh::invoke<void>(kStopScene, kMuteShots);
    logf("pack a punch : retiree apres un rechargement");
}

void setShown(Skin& s, bool on) {
    if (s.shown == on) return;
    s.shown = on;
    if (exists(s.obj)) vh::invoke<void>(id::SET_ENTITY_VISIBLE, s.obj, on ? TRUE : FALSE);
}

void takeOff(Skin& s) {  // decroche et cache
    setShown(s, false);
    if (s.on.valid() && !s.manual && exists(s.obj)) {
        vh::invoke<void>(kDetach, s.obj, FALSE, FALSE);
        vh::invoke<void>(id::FREEZE_ENTITY_POSITION, s.obj, TRUE);  // sans collision, elle tomberait sous la carte
    }
    s.on = Entity{};
    s.bad = s.seen = 0;
}

std::wstring skinPath(const std::wstring& dir, int i) {
    const char* n = skinName(i);
    return dir + L"\\undead_punch_v1_" + std::wstring(n, n + strlen(n)) + L".zdr";
}
int skinFiles(const std::wstring& dir) {
    int n = 0;
    std::string why;
    for (int i = 0; i < kSkins; ++i) n += box3d::load::checkFile(skinPath(dir, i), &why);
    return n;
}

void loadSkin(int i) {  // demandee au paiement : prete quand l'arme ressort
    Skin& s = g_skins[i];
    if (s.asked) return;
    s.asked = true;
    post([i, run = g_run] {
        if (run != g_run) return;
        Skin& s = g_skins[i];
        std::string why;
        uint64_t raw = 0;
        uint32_t file = 0;
        using namespace box3d::load;
        bool ok = verify(&raw, &why) && openFile(raw, skinPath(g_dir + L"\\ZombieMode\\boite3d", i), &file, &why);
        if (ok && !(stillOurs(s.swap) && s.swap.raw == file)) {
            s.swap = Swap{};
            ok = swapIn(box3d::kArmHosts, std::size(box3d::kArmHosts), file, &s.swap, &why);
        }
        if (ok && !loadModel(s.swap.model, 5000)) ok = false, why = "modele pas charge";
        const Vector3 at = spot ? Vector3{spot->pos.x, spot->pos.y, spot->pos.z + kSlotZ} : coords(me());
        ok = ok && vspawn::object(s.swap.model, at, &s.obj, &why) && exists(s.obj);
        remember();
        if (!ok) {
            logf("pack a punch : couleurs de %s absentes (%s)", skinName(i), why.c_str());
            return;
        }
        vh::invoke<void>(id::SET_ENTITY_VISIBLE, s.obj, FALSE);
        vh::invoke<void>(id::SET_ENTITY_COLLISION, s.obj, FALSE, FALSE, FALSE);
        vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, s.obj, TRUE, TRUE);
        vh::invoke<void>(id::FREEZE_ENTITY_POSITION, s.obj, TRUE);
        vh::invoke<void>(id::SET_ENTITY_LOD_DIST, s.obj, 150);
        s.shown = false;
        if (run != g_run) return;  // partie finie pendant le chargement : end() vient apres et retire l'objet
        s.ready = true;
        logf("pack a punch : couleurs de %s pretes", skinName(i));
    });
}

// ---- debut et fin de partie ----
void clear() {
    g_job = Job{};
    g_up.clear();
    box3d::g_busyArm = -1;
}

void reset() {  // fibre principale, au lancement
    ready = false;
    ++g_run;
    lost = 0;
    clear();
    spot = nullptr;
    const Zone& z = g_zones[size_t(g_zone)];
    const box3d::Spot* s = spotFor(z.name);
    if (s && box3d::distTo(*s, z.pos) <= z.radius) spot = s;
}

void removeEntities() {
    removeBlip(g_blip);
    for (Skin& s : g_skins) {
        takeOff(s);
        if (s.obj.valid() && exists(s.obj)) deleteEntity(s.obj);
        const box3d::load::Swap keep = s.swap;
        s = Skin{};
        s.swap = keep;
    }
    if (base.valid() && exists(base)) deleteEntity(base);
    base = Object{};
    SetEnvironmentVariableW(kFlag, nullptr);
}

void end() {  // worker
    ready = false;
    ++g_run;
    clear();
    muteGame(false);
    removeEntities();
}

void release() {  // worker, apres end() : rend les accessoires au jeu, attend 5 s au plus
    using namespace box3d::load;
    std::vector<Swap*> all;
    if (g_swap.model) all.push_back(&g_swap);
    for (Skin& s : g_skins) if (s.swap.model) all.push_back(&s.swap);
    if (all.empty()) return;
    for (Swap* s : all) vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, s->model);
    int left = 0;
    for (const uint64_t stop = now() + kUnloadMs;; WAIT(100)) {
        left = 0;
        for (Swap* s : all) left += !swapOut(*s);
        if (!left || now() >= stop) break;
    }
    logf("pack a punch : accessoires du jeu rendus%s", left ? fmt(", %d encore en memoire", left).c_str() : "");
}

bool setup(std::string* why) {
    using namespace box3d::load;
    uint64_t raw = 0;
    uint32_t file = 0;
    if (!verify(&raw, why) || !openFile(raw, g_dir + L"\\ZombieMode\\boite3d\\undead_punch.zdr", &file, why)) return false;
    if (!(stillOurs(g_swap) && g_swap.raw == file)) {
        g_swap = Swap{};
        if (!swapIn(kHosts, std::size(kHosts), file, &g_swap, why)) return false;
    }
    if (!loadModel(g_swap.model, 5000)) { *why = "modele pas charge"; return false; }
    return vspawn::object(g_swap.model, Vector3{spot->pos.x, spot->pos.y, spot->pos.z}, &base, why) && exists(base);
}

void begin() {  // worker, pendant la preparation
    if (!spot) return;
    placed = *spot;
    float ground = 0;
    if (groundZ(placed.pos.x, placed.pos.y, placed.pos.z + 1.f, &ground) && std::fabs(ground - placed.pos.z) < 2.5f) placed.pos.z = ground;
    else logf("pack a punch : sol pas trouve, hauteur donnee gardee");
    spot = &placed;
    std::string why;
    const bool ok = setup(&why);
    remember();
    if (!ok) {
        logf("pack a punch : %s ; pas de machine", why.empty() ? "creation refusee" : why.c_str());
        end();
        release();
        return;
    }
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, base, TRUE, TRUE);
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, base, TRUE);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, base, TRUE);
    vh::invoke<void>(id::SET_ENTITY_LOD_DIST, base, 150);
    boxw::place(base, box3d::boxPose(*spot));
    if (!g_music.ok()) loadWav(g_dir + L"\\ZombieMode\\sons\\punch_musique.wav", g_music);
    if (!g_shot.ok()) loadWav(g_dir + L"\\ZombieMode\\sons\\punch_tir.wav", g_shot);
    ready = true;
    logf("pack a punch : posee");
}

// ---- retrait de l'arme ----
// D'abord cette arme precise (son numero d'inventaire), sinon par classe de port, comme stripAll ; ce qui part avec elle
// est rendu tout de suite.
bool takeWeapon(const Ped& p, uint32_t w) {
    const auto gone = [&](int frames) {
        for (int f = 0; f < frames && carried(p, w); ++f) WAIT(0);
        return !carried(p, w);
    };
    alignas(16) uint64_t guid[4] = {};
    if (inHand(p) == w && vh::invoke<bool>(kGetWeaponGuid, p, reinterpret_cast<uint64_t>(guid)) && (guid[0] || guid[1])) {
        vh::invoke<int>(kRemoveByGuid, p, reinterpret_cast<uint64_t>(guid), joaat("default"));
        if (gone(40)) return true;
        logf("pack a punch : retrait par numero sans effet, retrait par classe");
    }
    const std::vector<uint32_t> before = carriedAll(p);
    for (int cls : {3, 2, 1, 4, 0, 5})
        for (int attempt = 0; attempt < 3 && carried(p, w); ++attempt) {
            const size_t had = carriedAll(p).size();
            vh::invoke<uint64_t>(id::REMOVE_PED_WEAPONS_OF_TYPE, p, cls);
            for (int f = 0; f < 40 && carriedAll(p).size() == had; ++f) WAIT(0);
            if (carriedAll(p).size() == had) break;
        }
    for (uint32_t h : before)
        if (h != w && !isThrown(h) && !carried(p, h)) giveOne(p, h, kFitKeep);
    return !carried(p, w);
}

// ---- achat ----
enum class No : uint8_t { Ok, Busy, NoGun, Done, Money };
No check(uint32_t held, int* pick) {
    *pick = gunOf(held);
    if (g_job.step != Step::Idle) return No::Busy;
    if (*pick < 0) return No::NoGun;
    if (isUp(held)) return No::Done;
    return g_money < kPrice ? No::Money : No::Ok;
}

Vector3 soundAt() { return Vector3{spot->pos.x, spot->pos.y, spot->pos.z + kSlotZ}; }

// Touche d'action. Vrai : le joueur est a la machine, la touche etait pour elle.
bool use() {
    if (!inWorld() || !boxw::alive() || range() > kUseDist) return false;
    const Ped p = me();
    int pick = -1;
    const uint32_t held = inHand(p);
    const No why = check(held, &pick);
    if (why == No::NoGun) logf("pack a punch : arme en main %08X (groupe %08X), pas une arme a feu connue", held, held ? vh::invoke<uint32_t>(id::GET_WEAPONTYPE_GROUP, held) : 0);
    if (why != No::Ok || g_buying) { play(S_DENY); return true; }
    g_money -= kPrice;
    g_job = Job{};
    g_job.step = Step::Taking;
    g_job.pick = pick;
    startVoice(g_sfx[S_BUY], 1.f, true, Entity{}, soundAt());
    if (const int skin = gunAt(pick).skin; skin >= 0) loadSkin(skin);
    post([pick, run = g_run] {
        if (run != g_run) return;
        const Ped p = me();
        const bool ok = exists(p) && takeWeapon(p, gunAt(pick).hash);
        if (run != g_run) return;
        if (!ok) {  // rien n'est perdu : l'argent revient
            logf("pack a punch : %s pas retiree, remboursee", gunAt(pick).name);
            g_money += kPrice;
            g_job = Job{};
            play(S_DENY);
            return;
        }
        for (auto h = g_owned.rbegin(); h != g_owned.rend(); ++h)  // une autre arme en main pendant l'attente
            if (*h != gunAt(pick).hash && !isThrown(*h) && carried(p, *h)) { equip(p, *h); break; }
        g_job.at = now();
        g_job.step = Step::Working;
        logf("pack a punch : %s dans la machine", gunAt(pick).name);
    });
    return true;
}

void giveBack() {
    g_job.step = Step::Giving;
    post([pick = g_job.pick, run = g_run] {
        if (run != g_run) return;
        const Gun w = gunAt(pick);
        const Ped p = me();
        bool ok = false;
        for (int i = 0; i < 3 && !ok; ++i) ok = exists(p) && giveWeapon(p, w.hash, true);
        if (run != g_run) return;
        g_job = Job{};
        if (!ok) {
            g_money += kPrice;
            notify(fmt(T("%s n'a pas pu \xC3\xAAtre rendue : tu es rembours\xC3\xA9 (voir ZombieMode.log).",
                         "%s could not be given back: refunded (see ZombieMode.log)."), w.name));
            return;
        }
        if (!owns(w.hash)) g_owned.push_back(w.hash);
        if (!isUp(w.hash)) g_up.push_back({w.hash});
        notify(fmt(T("%s am\xC3\xA9lior\xC3\xA9" "e : d\xC3\xA9g\xC3\xA2ts x2.", "%s upgraded: double damage."), w.name));
        logf("pack a punch : %s rendue, amelioree", w.name);
    });
}

// ---- couleurs dans la main ----
void wear(Skin& s, const Entity& gun) {
    s.on = gun;
    s.bad = s.seen = 0;
    if (s.manual) return;
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, s.obj, FALSE);
    vh::invoke<void>(kAttach, s.obj, gun, -1, Vector3{}, Vector3{}, FALSE, FALSE, FALSE, FALSE, box3d::kRotOrder);
}

void follow(Skin& s, const Entity& gun, int model) {
    if (s.on != gun) takeOff(s), wear(s, gun);
    const Vector3 at = coords(gun);
    if (s.manual) {
        const Vector3 r = vh::invoke<Vector3>(kGetRotation, gun, box3d::kRotOrder);
        boxw::place(s.obj, {{at.x, at.y, at.z}, {r.x, r.y, r.z}});
    } else if (++s.seen > 2) {
        const float gap = dist(coords(s.obj), at);
        const bool held = vh::invoke<bool>(kIsAttachedTo, s.obj, gun);
        if (s.seen == 10) logf("pack a punch : couleurs de %s sur l'arme, accroche %d, ecart %.3f m", skinName(model), int(held), gap);
        s.bad = held && gap < 0.1f ? 0 : s.bad + 1;
        if (s.bad > 20) {
            logf("pack a punch : l'accroche ne tient pas (accroche %d, ecart %.3f m), objet replace a chaque image", int(held), gap);
            vh::invoke<void>(kDetach, s.obj, FALSE, FALSE);
            vh::invoke<void>(id::FREEZE_ENTITY_POSITION, s.obj, TRUE);
            s.manual = true;
        }
    }
    setShown(s, true);
}

void dress(const Ped& p) {
    int want = -1;
    Entity gun;
    if (boxw::alive()) {
        const uint32_t h = inHand(p);
        if (isUp(h)) {
            gun = vh::invoke<Entity>(kGetWeaponEntity, p, 0);
            if (gun.valid() && exists(gun)) want = gunAt(gunOf(h)).skin;
        }
    }
    const int machine = g_job.step == Step::Idle ? -1 : gunAt(g_job.pick).skin;
    for (int i = 0; i < kSkins; ++i) {
        Skin& s = g_skins[i];
        if (!s.ready) continue;
        if (!exists(s.obj)) {  // effacee par le jeu : refaite
            const box3d::load::Swap keep = s.swap;
            s = Skin{};
            s.swap = keep;
            if (i == want || i == machine) loadSkin(i);
            continue;
        }
        if (i == want) follow(s, gun, i);
        else if (i != machine && (s.on.valid() || s.shown)) takeOff(s);
    }
    if (want >= 0 && !g_skins[want].asked) loadSkin(want);
}

// Une arme remplacee ou perdue n'est plus amelioree : la meme, rachetee, est une nouvelle arme.
void forget(const Ped& p, uint64_t t) {
    if (t < g_nextCheck || g_buying || g_job.step != Step::Idle || !boxw::alive()) return;
    g_nextCheck = t + 500;
    for (size_t i = 0; i < g_up.size();) {
        Upgraded& u = g_up[i];
        u.missing = carried(p, u.hash) ? 0 : u.missing + 1;
        if (u.missing < 6) { ++i; continue; }
        logf("pack a punch : %08X n'est plus portee, amelioration perdue", u.hash);
        g_up.erase(g_up.begin() + ptrdiff_t(i));
    }
}

// ---- la machine ----
void light(float y, float z, float hue, float range, float power) {
    const box3d::V3 p = box3d::toWorld(*spot, {0, y, z});
    const auto c = [&](float n) {
        const float k = std::fmod(n + hue * 6.f, 6.f);
        return int(255.f * (1.f - 0.85f * std::max(0.f, std::min({k, 4.f - k, 1.f}))));
    };
    vh::invoke<void>(box3d::kDrawLightWithRange, Vector3{p.x, p.y, p.z}, c(5), c(3), c(1), range, power);
}

void work(uint64_t t) {
    if (!g_job.sung) {  // en stereo, pas dans l'espace : le joueur entend toujours sa machine, meme en s'eloignant
        g_job.sung = true;
        const bool ok = startVoice(g_music, kMusicVolume, false, Entity{}, Vector3{});
        logf("pack a punch : son de la machine %s (%llu ms, %zu sons en cours)", ok ? "lance" : "PAS lance", g_music.ms, g_voices.size());
    }
    const int model = gunAt(g_job.pick).skin;
    const float e = t > g_job.at ? float(t - g_job.at) : 0.f;
    const float h = box3d::headingRad(*spot);
    const auto slide = [&](const Object& o, float k, float mid) {  // k : 0 devant la machine, 1 dedans
        const box3d::V3 p = box3d::toWorld(*spot, {-mid, kSlotOut + (kSlotIn - kSlotOut) * box3d::gsmooth(k), kSlotZ});
        boxw::place(o, {p, {0, 0, h}});
    };
    // entree : l'arme d'origine (celle de la boite mystere, si la boite ne s'en sert pas)
    if (model >= 0 && model < kBoxModels) {
        box3d::Arm& a = box3d::g_arms[model];
        const bool in = e < float(kInMs) && a.ready && exists(a.obj) && !boxw::rolling();
        box3d::g_busyArm = in ? model : -1;
        if (in) {
            slide(a.obj, e / float(kInMs), 0.f);
            if (!a.shown) a.shown = true, vh::invoke<void>(id::SET_ENTITY_VISIBLE, a.obj, TRUE);
        } else if (a.shown && !boxw::rolling()) {
            a.shown = false;
            if (exists(a.obj)) vh::invoke<void>(id::SET_ENTITY_VISIBLE, a.obj, FALSE);
        }
    }
    // travail : elle tremble, les couleurs defilent
    const float w = e - float(kInMs);
    const bool busy = w >= 0.f && w < float(kWorkMs);
    box3d::Pose pose = box3d::boxPose(*spot);
    if (busy) pose.rot.y = 0.006f * std::sin(w * 0.071f), pose.rot.x = 0.004f * std::sin(w * 0.093f);
    boxw::place(base, pose);
    if (busy) {
        light(-0.6f, kSlotZ, std::fmod(w * 0.0009f, 1.f), 4.f, 18.f + 6.f * std::sin(w * 0.02f));
        const int tick = int(w / 190.f) + 1;
        if (!g_music.ok() && tick > g_job.ticks) g_job.ticks = tick, startVoice(g_sfx[S_BOX_TICK], 0.6f, true, Entity{}, soundAt());
    }
    // sortie : la meme arme, en couleurs
    const float o = w - float(kWorkMs);
    if (o < 0.f) return;
    if (!g_job.rung) g_job.rung = true, startVoice(g_sfx[S_BOX_WEAPON], 1.f, true, Entity{}, soundAt());
    light(-0.9f, kSlotZ + 0.3f, std::fmod(o * 0.0005f, 1.f), 3.5f, 16.f);
    if (model >= 0)
        if (Skin& s = g_skins[model]; s.ready && exists(s.obj)) slide(s.obj, 1.f - o / (0.6f * float(kOutMs)), kMidX[model]), setShown(s, true);
    if (o >= float(kOutMs) && g_job.step == Step::Working && boxw::alive()) giveBack();
}

// ---- tir ----
// Une balle partie = une balle de moins dans le chargeur. Un chargeur qu'on retire en perd plusieurs d'un coup, sans tirer.
struct Trigger {
    uint64_t gun[2] = {};
    int clip = -1;
    bool shooting = false;
    uint64_t shotAt = 0;
} g_trigger;

// Vrai : au moins une balle est partie depuis l'image d'avant.
bool fired(Trigger& s, const uint64_t gun[2], int clip, bool shooting, uint64_t t) {
    if (shooting) s.shotAt = t;
    const bool same = s.gun[0] == gun[0] && s.gun[1] == gun[1];
    const int less = same && s.clip >= 0 && clip >= 0 ? s.clip - clip : 0;
    const bool edge = same && clip < 0 && shooting && !s.shooting;  // chargeur illisible : debut du tir
    s.gun[0] = gun[0], s.gun[1] = gun[1], s.clip = clip, s.shooting = shooting;
    return edge || less == 1 || (less > 1 && less <= 4 && t - s.shotAt < 300);
}

void shots(const Ped& p, uint64_t t) {
    const bool up = boxw::alive() && isUp(inHand(p));
    muteGame(up && g_shot.ok());
    if (!up || !g_shot.ok()) { g_trigger = Trigger{}; return; }
    alignas(16) uint64_t guid[4] = {};
    alignas(16) int clip[4] = {-1, -1, -1, -1};
    if (!vh::invoke<bool>(kGetWeaponGuid, p, reinterpret_cast<uint64_t>(guid)) ||
        !vh::invoke<bool>(kGetClip, p, reinterpret_cast<uint64_t>(clip), reinterpret_cast<uint64_t>(guid))) clip[0] = -1;
    if (fired(g_trigger, guid, clip[0], vh::invoke<bool>(kIsShooting, p), t)) {
        startVoice(g_shot, kShotVolume, false, Entity{}, Vector3{});
        static bool told = false;
        if (!told) told = true, logf("pack a punch : premier tir, chargeur %d", clip[0]);
    }
}

void drawPrompt(const Ped& p, uint64_t t) {
    if (g_menuOpen || range() > kUseDist + 0.6f) return;
    box3d::Panel n;
    n.at = {spot->pos.x, spot->pos.y, spot->pos.z + 0.55f};
    n.title = "PACK A PUNCH";
    int pick = -1;
    switch (check(inHand(p), &pick)) {
    case No::Busy:
        n.title = ui::upper(gunAt(g_job.pick).name);
        n.info = T("Am\xC3\xA9lioration en cours\xE2\x80\xA6", "Upgrading\xE2\x80\xA6");
        n.left = g_job.step == Step::Taking ? 0.f : std::min(1.f, float(t > g_job.at ? t - g_job.at : 0) / float(kTotalMs));
        n.bar = 0xE86FD8FFu;
        break;
    case No::NoGun: n.info = T("Prends une arme \xC3\xA0 feu en main", "Hold a gun to upgrade it"); break;
    case No::Done: n.info = fmt(T("%s est d\xC3\xA9j\xC3\xA0 am\xC3\xA9lior\xC3\xA9" "e", "%s is already upgraded"), gunAt(pick).name); break;
    case No::Money:
        n.info = fmt(T("%s  \xE2\x80\xA2  il te manque %s", "%s  \xE2\x80\xA2  you are %s short"), money(kPrice).c_str(), money(kPrice - g_money).c_str());
        n.infoCol = 0xE04A4AFFu;
        break;
    case No::Ok: n.what = fmt(T("Am\xC3\xA9liorer %s pour %s", "Upgrade %s for %s"), gunAt(pick).name, money(kPrice).c_str()); break;
    }
    box3d::drawPanel(n);
}

void frame(uint64_t t) {  // chaque image, fibre principale, apres boxw::frame
    if (!playing()) return;
    const Ped p = me();
    if (!exists(p)) return;
    if (ready && !exists(base)) {  // effacee par le jeu
        ready = false;
        const bool again = ++lost <= 3;
        logf("pack a punch : disparue%s", again ? ", reposee" : " trop de fois, abandonnee");
        if (again) post([run = g_run] {
            std::string why;
            if (run != g_run || !playing()) return;
            const bool ok = setup(&why);
            remember();
            if (!ok) { logf("pack a punch : pas reposee (%s)", why.c_str()); return; }
            vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, base, TRUE, TRUE);
            vh::invoke<void>(id::FREEZE_ENTITY_POSITION, base, TRUE);
            vh::invoke<void>(id::SET_ENTITY_LOD_DIST, base, 150);
            boxw::place(base, box3d::boxPose(*spot));
            ready = true;
        });
    }
    if (g_job.step == Step::Working || g_job.step == Step::Giving) {
        if (ready) work(t);
        else if (g_job.step == Step::Working && t > g_job.at + kTotalMs && boxw::alive()) giveBack();  // machine disparue : l'arme revient quand meme
    }
    forget(p, t);
    dress(p);
    shots(p, t);
    if (!ready) return;
    box3d::addBlip(g_blip, *spot, "pack a punch");
    if (g_job.step == Step::Idle) light(-0.9f, 0.7f, 0.55f, 2.2f, 1.5f);  // juste de quoi la voir la nuit 
    if (boxw::alive()) drawPrompt(p, t);
}

std::string menuValue() { return fmt(T("\xC3\xA0 %.0f m", "%.0f m away"), range()); }
std::string menuHelp() {
    return fmt(T("Sur la carte. Va la voir avec une arme \xC3\xA0 feu en main et appuie sur E : %s, d\xC3\xA9g\xC3\xA2ts x2, une fois par arme.",
                 "On the map. Walk up to it holding a gun and press E: %s, double damage, once per gun."), money(kPrice).c_str());
}

}  // namespace punch
