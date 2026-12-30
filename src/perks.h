// Machines a atouts : Juggernog (rouge), Speedcola (verte), Double Tap (jaune), Quick Revive (bleue).
// Inclus dans zombie.cpp apres punch.h, aux memes moments. Une fois par joueur et par partie ; chaque joueur a ses propres
// machines en coop, comme le le Pack a Punch. Seule la reanimation d'un equipier passe par le reseau.
//
//   Juggernog     vie max x1,5
//   Speedcola     rechargement deux fois plus court : le jeu n'a pas de reglage de vitesse, le mod remplit donc le chargeur
//                 a la moitie de la duree normale (mesuree arme par arme) et coupe la fin du geste
//   Double Tap    degats x1,5, toutes les armes (trackHits), s'ajoute au le Pack a Punch
//   Quick Revive  seul : une deuxieme vie, puis l'atout est use ; a plusieurs : equipiers releves deux fois plus vite
#pragma once
namespace perks {

enum Id { JUGG, SPEED, TAP, REVIVE, COUNT };
struct Def {
    const char *name, *file, *fr, *en;
    int price;
    uint32_t color;
    float hx, hy, h;  // demi-largeur, demi-profondeur, hauteur du modele
};
const Def kDef[COUNT] = {
    {"Juggernog", "juggernog", "Vie x1,5", "1.5x health", 2500, 0xE23A32FFu, 0.38f, 0.38f, 2.27f},
    {"Speedcola", "speedcola", "Rechargement 2x plus rapide", "Reload 2x faster", 3000, 0x4FD04AFFu, 0.60f, 0.51f, 2.29f},
    {"Double Tap", "doubletap", "D\xC3\xA9g\xC3\xA2ts x1,5", "1.5x damage", 2000, 0xF2A21EFFu, 0.59f, 0.36f, 1.88f},
    {"Quick Revive", "quickrevive", "Une deuxi\xC3\xA8me chance", "A second chance", 1500, 0x45C8E8FFu, 0.57f, 0.47f, 1.79f},
};
constexpr float kUseDist = 1.9f;  // depuis le milieu de la machine
constexpr float kTap = 1.5f;
constexpr uint32_t kReviveMs = 4000, kReviveFastMs = 2000, kSafeMs = 4000;
constexpr float kReviveDist = 2.2f;

constexpr uint64_t kIsReloading = 0x739BA6AEDB4EFF39ull;     // (ped) -> bool
constexpr uint64_t kSetClip = 0x29A34B68232D56CBull;         // (ped, arme, balles) -> bool
constexpr uint64_t kMaxClip = 0x15769D055C723003ull;         // (ped, arme) -> int
constexpr uint64_t kProbe = 0x5CE1AA79C886F927ull;           // (de, vers, drapeaux, entite ignoree, options) -> test, reponse immediate
constexpr uint64_t kProbeResult = 0xAEF704E212175383ull;     // (test, touche*, point*, normale*, entite*, b) -> 2 = fini

// Places choisies a la main, dans l'ordre de Id : at(x, y, z, cap), comme la boite mystere. `{}` = le mod cherche une place seul,
// contre un mur pres du depart.
struct ZoneSpots { const char* zone; box3d::Spot spot[COUNT]; };
const ZoneSpots kSpots[] = {
    {"Prison", {{}, {}, {}, {}}},
    {"Junkyard", {{}, {}, {}, {}}},
    {"Port Area", {{}, {}, {}, {}}},
    {"Zoo", {{}, {}, {}, {}}},
    {sky::kName, {box3d::inRoom(sky::M_JUGG), box3d::inRoom(sky::M_SPEED), box3d::inRoom(sky::M_TAP), box3d::inRoom(sky::M_REVIVE)}},
};

// Accessoires du jeu remplaces par les machines : plus grands qu'elles, absents des quatre zones.
constexpr uint64_t kHosts[] = {0xC3EF3C7A5FDF9F74ull /* prefab_am_raceway_tent_01 */,
                               0x0C5DF17406E38DB5ull /* prefab_am_raceway_tent_02 */,
                               0x2E617C8CC913C9A1ull /* prefab_am_raceway_tent_03 */,
                               0x54D80227FF5B3C77ull /* prefab_am_machinery_plantation_01a */,
                               0x4EBEB2936EFB375Eull /* mint_ps_evidence_shelf_01a */,
                               0xCBB87AA67DB6CC18ull /* prefab_am_beach_hut_02a */};

struct Machine {
    box3d::load::Swap swap;
    box3d::Spot spot;
    Object obj;
    bool ready = false;
    int lost = 0, blip = 0;
};
Machine g_m[COUNT];
bool g_own[COUNT] = {};
unsigned g_run = 0;
bool g_boosted = false;                 // vie max montee par le mod : a rendre
uint64_t g_nextHealth = 0;
constexpr const wchar_t *kFlag = L"ZOMBIEMODE_ATOUTS", *kHpFlag = L"ZOMBIEMODE_PV";

bool has(int i) { return g_own[i]; }
int owned() { return int(std::count(g_own, g_own + COUNT, true)); }
bool inWorld() { return std::any_of(g_m, g_m + COUNT, [](const Machine& m) { return m.ready; }); }
float damage() { return g_own[TAP] ? kTap : 1.f; }
bool alone() { return !coop::inGame() || coop::S.count() <= 1; }


// ---- vie ----
int wantedMax() {
    const int base = g_origMaxHp + 50 * g_hpUpgrades;
    return g_own[JUGG] ? base * 3 / 2 : base;
}
void holdHealth(const Ped& p, bool fill) {  // le jeu peut remettre la vie max d'origine quand le joueur reapparait
    if (g_origMaxHp <= 0) return;
    const int want = wantedMax();
    if (g_own[JUGG] || g_hpUpgrades) {
        if (maxHealth(p) != want) vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, want);
        if (!g_boosted) {
            g_boosted = true;
            SetEnvironmentVariableW(kHpFlag, std::to_wstring(g_origMaxHp).c_str());
        }
    }
    if (fill) setHealth(p, std::max(want, maxHealth(p)));
}
void giveHealthBack(const Ped& p) {
    if (g_boosted && g_origMaxHp > 0 && exists(p)) {
        vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, g_origMaxHp);
        if (health(p) > g_origMaxHp) setHealth(p, g_origMaxHp);
    }
    g_boosted = false;
    SetEnvironmentVariableW(kHpFlag, nullptr);
}

// ---- rechargement ----
struct Reload {
    uint32_t gun = 0;
    uint64_t since = 0, cutAt = 0;  // debut ; moment ou le mod a rempli le chargeur (0 = pas encore)
    int step = 0, before = -1;
};
Reload g_reload;
std::unordered_map<uint32_t, uint32_t> g_reloadMs;  // duree normale, par arme, mesuree sans l'atout
constexpr uint32_t kReloadGuess = 2200;             // arme jamais rechargee avant l'achat

uint32_t halfOf(uint32_t gun) {
    const auto it = g_reloadMs.find(gun);
    return (it == g_reloadMs.end() ? kReloadGuess : it->second) / 2;
}
int clipOf(const Ped& p) {
    alignas(16) uint64_t guid[4] = {};
    alignas(16) int clip[4] = {-1, -1, -1, -1};
    if (!vh::invoke<bool>(punch::kGetWeaponGuid, p, reinterpret_cast<uint64_t>(guid)) ||
        !vh::invoke<bool>(punch::kGetClip, p, reinterpret_cast<uint64_t>(clip), reinterpret_cast<uint64_t>(guid))) return -1;
    return clip[0];
}
void reload(const Ped& p, uint64_t t) {
    static int logs = 0;
    Reload& r = g_reload;
    const uint32_t gun = punch::inHand(p);
    const bool busy = gun && boxw::alive() && vh::invoke<bool>(kIsReloading, p);
    if (!busy || gun != r.gun) {
        if (r.since && !r.cutAt && gun == r.gun && boxw::alive() && t > r.since) {  // fini tout seul : sa vraie duree
            const uint32_t ms = uint32_t(t - r.since);
            const int clip = clipOf(p);
            if (ms >= 500 && ms <= 9000 && clip >= 0 && clip > r.before) g_reloadMs[gun] = ms;
        }
        if (r.cutAt && logs < 12) ++logs, logf("atouts : rechargement de %08X coupe apres %llu ms (etape %d)", r.gun, (unsigned long long)(r.cutAt - r.since), r.step);
        r = Reload{};
        if (busy) r.gun = gun, r.since = t, r.before = clipOf(p);
        return;
    }
    if (!g_own[SPEED]) return;
    if (!r.cutAt) {
        if (t - r.since < halfOf(gun)) return;
        const int most = vh::invoke<int>(kMaxClip, p, gun);
        const uint32_t type = ammoType(p, gun);
        const int all = type ? vh::invoke<int>(id::GET_PED_AMMO_BY_TYPE, p, type) : 0;  // chargeur compris
        const int want = std::min(most, all);
        if (want <= 0 || want <= r.before) return;  // rien a remettre : le jeu finit seul
        vh::invoke<bool>(kSetClip, p, gun, want);
        if (clipOf(p) == r.before && r.before >= 0) {
            if (logs < 12) ++logs, logf("atouts : le jeu refuse de remplir le chargeur de %08X, rechargement normal", gun);
            r.since = t;  // nouvel essai a la prochaine moitie
            return;
        }
        r.cutAt = t;
        return;
    }
    // Le chargeur est plein : couper le geste, du plus doux au plus fort.
    const uint64_t e = t - r.cutAt;
    if (r.step == 0 && e >= 60) r.step = 1, vh::invoke<void>(id::CLEAR_PED_SECONDARY_TASK, p);
    else if (r.step == 1 && e >= 160) r.step = 2, equip(p, gun);
    else if (r.step == 2 && e >= 320) r.step = 3, vh::invoke<void>(id::CLEAR_PED_TASKS, p, TRUE, FALSE);
}

// ---- deuxieme vie (seul) ----
uint64_t g_safeUntil = 0, g_secondFxAt = 0;
bool g_wait = false;     // vraiment mort : on attend que le jeu fasse reapparaitre le joueur
bool g_waitPosted = false;
bool g_used = false;     // la deuxieme vie a servi
bool waiting() { return g_wait; }
int lowHp(const Ped& p) { return std::max(20, maxHealth(p) * 15 / 100); }

void spend(uint64_t t) {
    g_own[REVIVE] = false;
    g_used = true;
    g_secondFxAt = t;
    g_safeUntil = t + kSafeMs;
    play(S_ROUND_END);
}
// Appele quand le joueur est mort. Vrai : il a une deuxieme vie, la partie continue.
bool secondLife(uint64_t t) {
    if (g_wait) return true;
    if (!g_own[REVIVE] || !alone()) return false;
    logf("atouts : mort a la manche %d, deuxieme chance", g_round);
    spend(t);
    coop::g_down = true;
    g_wait = true, g_waitPosted = false;
    return true;
}
void second(const Ped& p, uint64_t t) {
    if (g_wait) {
        if (g_waitPosted || isDead(p) || g_loading) return;
        g_waitPosted = true;
        post([run = g_run] {
            if (run != g_run) return;
            teleportTo(coop::g_fell, coop::g_fellHeading);
            const Ped q = me();
            if (run != g_run || !exists(q)) return;
            for (uint32_t h : std::vector<uint32_t>(g_owned))  // au cas ou le jeu les ait retirees
                if (!carried(q, h)) giveWeapon(q, h, false);
            holdHealth(q, true);
            g_safeUntil = now() + kSafeMs;
            coop::g_down = false;
            g_wait = false;
        });
        return;
    }
    if (!boxw::alive()) return;
    if (g_own[REVIVE] && alone() && health(p) <= lowHp(p)) {
        logf("atouts : deuxieme chance a %d PV, manche %d", health(p), g_round);
        spend(t);
        holdHealth(p, true);
    } else if (t < g_safeUntil && health(p) < maxHealth(p)) {
        setHealth(p, maxHealth(p));
    }
}

// ---- relever un equipier ----
Vector3 g_fallen[net::kMaxPlayers];
bool g_wasUp[net::kMaxPlayers] = {}, g_sent[net::kMaxPlayers] = {};
int g_target = -1;
uint64_t g_reviveAt = 0;
uint32_t reviveMs() { return g_own[REVIVE] ? kReviveFastMs : kReviveMs; }
int fallenNear(const Ped& p) {
    if (!coop::inGame() || !boxw::alive()) return -1;
    const Vector3 c = coords(p);
    int best = -1;
    float d = kReviveDist;
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        const coop::Mate& m = coop::g_mates[i];
        if (i == coop::mySlot() || !m.used || !m.fresh || !m.dead || g_wasUp[i] || g_sent[i]) continue;
        const float e = dist(c, g_fallen[i]);
        if (e < d) d = e, best = i;
    }
    return best;
}
bool known(int i) { return i >= 0 && i < net::kMaxPlayers; }
void raised(const char* by) {  // moi : de retour la ou je suis tombe
    if (!coop::g_down) return;
    coop::g_reviveDue = coop::g_reviveHere = true;
    notify(fmt(T("%s t'a relev\xC3\xA9 !", "%s revived you!"), by));
    logf("coop : releve par %s", by);
}
void sendRaise(int target, int by, int to) {
    net::Writer w;
    w.u8(kMsgRaise).u8(uint8_t(target)).u8(uint8_t(by));
    coop::S.sendReliable(to, w.b);
}
void raise(int target) {
    g_sent[target] = true;
    if (coop::isHost()) sendRaise(target, coop::mySlot(), target);
    else sendRaise(target, coop::mySlot(), 0);
    play(S_SELECT);
    notify(fmt(T("%s est relev\xC3\xA9.", "%s is back up."), coop::nameOf(target).c_str()));
}
bool onData(int from, const std::vector<uint8_t>& d) {
    if (d.empty() || d[0] != kMsgRaise) return false;
    net::Reader r(d);
    r.u8();
    const int target = r.u8(), by = coop::isHost() ? (r.u8(), from) : r.u8();  // l'hote sait qui parle
    if (r.bad || !known(target) || !known(by) || target == by || !coop::inGame()) return true;
    if (target == coop::mySlot()) raised(coop::nameOf(by).c_str());
    else if (coop::isHost() && coop::g_mates[target].used && coop::g_mates[target].dead) sendRaise(target, by, target);
    return true;
}
void mates(const Ped& p, uint64_t t) {
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        const coop::Mate& m = coop::g_mates[i];
        if (!m.used || !m.fresh) { g_wasUp[i] = g_sent[i] = false; continue; }
        if (!m.dead) g_fallen[i] = m.pos, g_wasUp[i] = true, g_sent[i] = false;
        else if (g_wasUp[i]) g_wasUp[i] = false;  // vient de tomber : sa derniere position debout est gardee
    }
    if (g_target < 0) return;
    if (!g_useHeld || g_menuOpen || fallenNear(p) != g_target) { g_target = -1; return; }
    if (t - g_reviveAt >= reviveMs()) raise(g_target), g_target = -1;
}

// ---- places ----
bool ray(Vector3 a, Vector3 b, Vector3* at, Vector3* normal) {
    const int h = vh::invoke<int>(kProbe, a, b, -1, me(), 7);
    if (!h) return false;
    alignas(16) int hit[4] = {};
    alignas(16) Vector3 pos{}, n{};
    alignas(16) Entity e{};
    const int st = vh::invoke<int>(kProbeResult, h, reinterpret_cast<uint64_t>(hit), reinterpret_cast<uint64_t>(&pos),
                                   reinterpret_cast<uint64_t>(&n), reinterpret_cast<uint64_t>(&e), FALSE);
    if (st != 2 || !hit[0] || !std::isfinite(pos.x + pos.y + pos.z + n.x + n.y + n.z)) return false;
    if (at) *at = pos;
    if (normal) *normal = n;
    return true;
}
bool blocked(Vector3 a, Vector3 b) { return ray(a, b, nullptr, nullptr); }

// Sol plat sous la machine et devant, rien dans son volume, et le joueur la voit depuis `from`.
bool fits(box3d::Spot& s, const Def& d, Vector3 from) {
    float z = 0;
    if (!groundZ(s.pos.x, s.pos.y, from.z + 1.2f, &z) || std::fabs(z - from.z) > 1.5f) return false;
    s.pos.z = z;
    const auto w = [&](float x, float y, float up) { const box3d::V3 v = box3d::toWorld(s, {x, y, up}); return Vector3{v.x, v.y, v.z}; };
    const float x = d.hx + 0.05f, y = d.hy;
    for (const auto& o : {std::pair{-x, -y}, {x, -y}, {-x, y}, {x, y}, {0.f, -y - 0.7f}, {0.f, -y - 1.4f}}) {
        const Vector3 q = w(o.first, o.second, 0);
        float g = 0;
        if (!groundZ(q.x, q.y, z + 1.2f, &g) || std::fabs(g - z) > 0.15f) return false;
    }
    for (float up : {0.35f, 1.1f, d.h - 0.1f}) {
        if (blocked(w(-x, -y, up), w(x, y, up)) || blocked(w(x, -y, up), w(-x, y, up)) || blocked(w(-x, -y, up), w(x, -y, up))) return false;
        if (up < 2.f && blocked(w(0, -y - 1.6f, up), w(0, -y, up))) return false;
    }
    return !blocked(Vector3{from.x, from.y, from.z + 1.2f}, w(0, -y - 0.6f, 1.2f));
}
bool apart(const box3d::Spot& s, const std::vector<box3d::Spot>& taken, Vector3 start) {
    if (std::hypot(s.pos.x - start.x, s.pos.y - start.y) < 4.5f) return false;
    for (const box3d::Spot* o : {boxw::spot, punch::spot})
        if (o && std::hypot(s.pos.x - o->pos.x, s.pos.y - o->pos.y) < 5.2f) return false;
    for (const box3d::Spot& o : taken)
        if (std::hypot(s.pos.x - o.pos.x, s.pos.y - o.pos.y) < 4.2f) return false;
    return true;
}
// Ordre fixe, sans hasard : les joueurs d'une meme partie trouvent les memes places.
bool findSpot(const Def& d, const std::vector<box3d::Spot>& taken, Vector3 start, box3d::Spot* out) {
    std::vector<Vector3> eyes{start};
    for (const box3d::Spot* o : {punch::spot, boxw::spot})
        if (o) { const box3d::V3 f = box3d::toWorld(*o, {0, -1.8f, 0}); eyes.push_back({f.x, f.y, f.z}); }
    float best = 1e9f;
    for (const Vector3& eye : eyes) {  // contre un mur : le plus pres possible
        for (int k = 0; k < 48; ++k) {
            const float a = 6.2831853f * float(k) / 48.f;
            Vector3 at, n;
            const Vector3 from{eye.x, eye.y, eye.z + 1.2f};
            if (!ray(from, Vector3{from.x + 26.f * std::cos(a), from.y + 26.f * std::sin(a), from.z}, &at, &n)) continue;
            const float len = std::hypot(n.x, n.y);
            if (len < 0.95f || std::fabs(n.z) > 0.2f) continue;
            const float nx = n.x / len, ny = n.y / len, off = d.hy + 0.1f;
            box3d::Spot s;
            s.pos = {at.x + nx * off, at.y + ny * off, eye.z};
            s.heading = std::fmod(std::atan2(nx, -ny) * 57.29578f + 360.f, 360.f);  // l'avant (-Y) regarde dans le sens de la normale
            s.set = true;
            const float far_ = dist(eye, at);
            if (far_ < best && apart(s, taken, start) && fits(s, d, eye)) best = far_, *out = s;
        }
        WAIT(0);
        if (best < 1e8f) return true;
    }
    for (const Vector3& eye : eyes) {  // sinon en terrain libre, tournee vers le depart
        for (float r = 6.f; r <= 20.f; r += 2.f)
            for (int k = 0; k < 24; ++k) {
                const float a = 6.2831853f * float(k) / 24.f;
                box3d::Spot s;
                s.pos = {eye.x + r * std::cos(a), eye.y + r * std::sin(a), eye.z};
                s.heading = std::fmod(std::atan2(-std::cos(a), std::sin(a)) * 57.29578f + 360.f, 360.f);
                s.set = true;
                if (apart(s, taken, start) && fits(s, d, eye)) { *out = s; return true; }
            }
        WAIT(0);
    }
    return false;
}

// ---- objets ----
void remember() {
    std::wstring v;
    for (const Machine& m : g_m) {
        wchar_t s[48];
        if (m.obj.valid()) swprintf_s(s, L"%llx,%llx;", m.obj.a, m.obj.b), v += s;
    }
    SetEnvironmentVariableW(kFlag, v.empty() ? nullptr : v.c_str());
}
void recover() {  // mod recharge en pleine partie : machines retirees, vie max rendue
    wchar_t v[512] = {};
    DWORD n = GetEnvironmentVariableW(kFlag, v, 512);
    if (n && n < 512) {
        for (const wchar_t* p = v; *p && wcschr(p, L';'); p = wcschr(p, L';') + 1) {
            Object o;
            if (swscanf_s(p, L"%llx,%llx", &o.a, &o.b) != 2) break;
            if (o.valid() && exists(o)) deleteEntity(o);
        }
        logf("atouts : machines retirees apres un rechargement");
    }
    SetEnvironmentVariableW(kFlag, nullptr);
    n = GetEnvironmentVariableW(kHpFlag, v, 512);
    const int hp = n && n < 512 ? _wtoi(v) : 0;
    const Ped p = me();
    if (hp > 0 && exists(p)) {
        vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, hp);
        if (health(p) > hp) setHealth(p, hp);
    }
    SetEnvironmentVariableW(kHpFlag, nullptr);
}

void clear() {
    std::fill(g_own, g_own + COUNT, false);
    std::fill(g_wasUp, g_wasUp + net::kMaxPlayers, false);
    std::fill(g_sent, g_sent + net::kMaxPlayers, false);
    g_used = g_wait = g_waitPosted = false;
    g_safeUntil = g_secondFxAt = 0;
    g_target = -1;
    g_reload = Reload{};
}
void reset() {  // fibre principale, au lancement
    ++g_run;
    clear();
    for (Machine& m : g_m) m.ready = false, m.lost = 0, m.spot = {};
}
void end() {  // worker
    ++g_run;
    clear();
    giveHealthBack(me());
    for (Machine& m : g_m) {
        m.ready = false;
        removeBlip(m.blip);
        if (m.obj.valid() && exists(m.obj)) deleteEntity(m.obj);
        m.obj = Object{};
    }
    SetEnvironmentVariableW(kFlag, nullptr);
}
void release() {  // worker, apres end() : rend les accessoires au jeu, attend 5 s au plus
    using namespace box3d::load;
    int left = 0;
    for (Machine& m : g_m) if (m.swap.model) ++left, vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, m.swap.model);
    if (!left) return;
    for (const uint64_t stop = now() + kUnloadMs;; WAIT(100)) {
        left = 0;
        for (Machine& m : g_m) if (m.swap.model) left += !swapOut(m.swap);
        if (!left || now() >= stop) break;
    }
    logf("atouts : accessoires du jeu rendus%s", left ? fmt(", %d encore en memoire", left).c_str() : "");
}

bool setup(int i, std::string* why) {
    using namespace box3d::load;
    Machine& m = g_m[i];
    const std::string f = kDef[i].file;
    uint64_t raw = 0;
    uint32_t file = 0;
    if (!verify(&raw, why) || !openFile(raw, g_dir + L"\\ZombieMode\\boite3d\\undead_perk_" + std::wstring(f.begin(), f.end()) + L".zdr", &file, why)) return false;
    if (!(stillOurs(m.swap) && m.swap.raw == file)) {
        m.swap = Swap{};
        if (!swapIn(kHosts, std::size(kHosts), file, &m.swap, why)) return false;
    }
    if (!loadModel(m.swap.model, 5000)) { *why = "modele pas charge"; return false; }
    if (!vspawn::object(m.swap.model, Vector3{m.spot.pos.x, m.spot.pos.y, m.spot.pos.z}, &m.obj, why) || !exists(m.obj)) return false;
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, m.obj, TRUE, TRUE);
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, m.obj, TRUE);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, m.obj, TRUE);
    vh::invoke<void>(id::SET_ENTITY_LOD_DIST, m.obj, 150);
    boxw::place(m.obj, box3d::boxPose(m.spot));
    return true;
}
bool g_setting = false;  // des machines restent a poser
bool loading() { return g_setting; }
void postSetup(int i, bool chain) {  // une machine par travail : le reste du jeu passe entre deux
    post([i, chain, run = g_run] {
        if (run != g_run) return;
        std::string why;
        if (chain) progress::model(fmt("%s %s", T("Machine", "Machine"), kDef[i].name));
        if (g_m[i].spot.set && !g_m[i].ready) {
            const bool ok = setup(i, &why);
            remember();
            if (run != g_run) return;  // end() vient apres et retire l'objet
            g_m[i].ready = ok;
            if (ok) logf("atouts : %s posee", kDef[i].name);
            else logf("atouts : %s absente (%s)", kDef[i].name, why.empty() ? "creation refusee" : why.c_str());
        }
        if (chain) ++progress::g_modelsDone;
        if (chain && i + 1 < COUNT) postSetup(i + 1, true);
        else if (chain) g_setting = false;
    });
}

void begin() {  // worker, pendant la preparation, le joueur est au depart
    const Zone& z = g_zones[size_t(g_zone)];
    const std::string n = z.name.substr(0, z.name.find(" / "));
    const ZoneSpots* given = nullptr;
    for (const ZoneSpots& k : kSpots) if (_stricmp(n.c_str(), k.zone) == 0) given = &k;
    if (theatre::g_big) {
        static ZoneSpots custom;
        custom = {"", {box3d::inTheatre(sky::M_JUGG), box3d::inTheatre(sky::M_SPEED), box3d::inTheatre(sky::M_TAP), box3d::inTheatre(sky::M_REVIVE)}};
        given = &custom;
    }
    Vector3 start = z.pos;
    float g = 0;
    if (groundZ(start.x, start.y, start.z + 1.f, &g) && std::fabs(g - start.z) < 2.5f) start.z = g;
    std::vector<box3d::Spot> taken;
    if (given) for (const box3d::Spot& s : given->spot) if (s.set) taken.push_back(s);
    bool any = false;
    for (int i = 0; i < COUNT; ++i) {
        const std::string f = kDef[i].file;
        std::string why;
        if (!box3d::load::checkFile(g_dir + L"\\ZombieMode\\boite3d\\undead_perk_" + std::wstring(f.begin(), f.end()) + L".zdr", &why)) {
            logf("atouts : %s absente (%s)", kDef[i].name, why.c_str());
            continue;
        }
        box3d::Spot s;
        if (given && given->spot[i].set) {
            s = given->spot[i];
            if (groundZ(s.pos.x, s.pos.y, s.pos.z + 1.f, &g) && std::fabs(g - s.pos.z) < 2.5f) s.pos.z = g;
        } else if (!findSpot(kDef[i], taken, start, &s)) {
            logf("atouts : pas de place libre pour %s", kDef[i].name);
            continue;
        } else taken.push_back(s);
        g_m[i].spot = s;
        any = true;
        logf("atouts : %s en %.2f, %.2f, %.2f, cap %.0f", kDef[i].name, s.pos.x, s.pos.y, s.pos.z, s.heading);
    }
    g_setting = any;
    if (any) progress::g_models += COUNT, postSetup(0, true);
}

// ---- achat ----
int nearMachine(const Ped& p, float reach) {
    const Vector3 c = coords(p);
    int best = -1;
    for (int i = 0; i < COUNT; ++i) {
        if (!g_m[i].ready) continue;
        const float d = box3d::distTo(g_m[i].spot, c);
        if (d < reach) reach = d, best = i;
    }
    return best;
}
bool gone(int i) { return g_own[i] || (i == REVIVE && g_used); }  // une seule fois par partie, meme apres la deuxieme vie

bool use() {  // vrai : la touche etait pour un equipier a terre ou une machine a atout
    const Ped p = me();
    if (!boxw::alive() || !exists(p)) return false;
    if (const int m = fallenNear(p); m >= 0) {
        g_target = m, g_reviveAt = now();
        return true;
    }
    const int i = nearMachine(p, kUseDist);
    if (i < 0) return false;
    const Def& d = kDef[i];
    if (gone(i) || g_money < d.price) { play(S_DENY); return true; }
    g_money -= d.price;
    g_own[i] = true;
    if (i == JUGG) holdHealth(p, true);
    const box3d::Spot& s = g_m[i].spot;
    startVoice(g_sfx[S_BUY], 1.f, true, Entity{}, Vector3{s.pos.x, s.pos.y, s.pos.z + 1.2f});
    notify(std::string(d.name) + " : " + T(d.fr, d.en));
    logf("atouts : %s achete, manche %d, reste %d $", d.name, g_round, g_money);
    return true;
}

// ---- affichage ----
void drawPrompt(const Ped& p, uint64_t t) {
    if (g_menuOpen) return;
    if (const int m = g_target >= 0 ? g_target : fallenNear(p); m >= 0) {
        box3d::Panel n;
        n.at = {g_fallen[m].x, g_fallen[m].y, g_fallen[m].z + 0.2f};
        n.title = ui::upper(coop::nameOf(m));
        n.bar = kDef[REVIVE].color;
        if (g_target >= 0) n.info = T("R\xC3\xA9" "animation\xE2\x80\xA6", "Reviving\xE2\x80\xA6"), n.left = std::min(1.f, float(t - g_reviveAt) / float(reviveMs()));
        else n.what = T("Maintenir pour relever", "Hold to revive");
        box3d::drawPanel(n);
        return;
    }
    const int i = nearMachine(p, kUseDist + 0.6f);
    if (i < 0) return;
    const Def& d = kDef[i];
    const box3d::Spot& s = g_m[i].spot;
    box3d::Panel n;
    n.at = {s.pos.x, s.pos.y, s.pos.z + 0.75f};
    n.title = ui::upper(d.name);
    n.titleCol = d.color;
    const char* does = i == REVIVE && !alone() ? T("Rel\xC3\xA8ve 2x plus vite", "Revives 2x faster") : T(d.fr, d.en);
    if (gone(i)) n.info = g_own[i] ? T("Tu l'as d\xC3\xA9j\xC3\xA0", "You already have it") : T("D\xC3\xA9j\xC3\xA0 utilis\xC3\xA9", "Already used");
    else if (g_money < d.price) n.info = fmt(T("%s  \xE2\x80\xA2  il te manque %s", "%s  \xE2\x80\xA2  you are %s short"), money(d.price).c_str(), money(d.price - g_money).c_str()), n.infoCol = 0xE04A4AFFu;
    else n.what = fmt("%s  \xE2\x80\xA2  %s", does, money(d.price).c_str());
    box3d::drawPanel(n);
}

void light(const box3d::Spot& s, uint32_t c) {  // juste de quoi la voir la nuit
    const box3d::V3 p = box3d::toWorld(s, {0, -1.2f, 1.f});
    vh::invoke<void>(box3d::kDrawLightWithRange, Vector3{p.x, p.y, p.z}, int(c >> 24), int(c >> 16 & 255), int(c >> 8 & 255), 2.4f, 1.5f);
}

void drawHud(uint64_t t) {  // icones des atouts, en permanence, a gauche de l'argent
    const float h = 0.066f, w = h * ui::kAsp, gap = 0.005f;
    float x = 0.762f - float(owned()) * (w + gap);
    for (int i = 0; i < COUNT; ++i) {
        if (!g_own[i]) continue;
        if (ui::g_tex[ui::PERK0 + i] >= 0) ui::img(ui::PERK0 + i, x, 0.862f, w, h);
        else drawRect(x, 0.862f, w, h, kDef[i].color);
        x += w + gap;
    }
    if (g_secondFxAt && t - g_secondFxAt < 3000) {
        const float f = float(t - g_secondFxAt) / 3000.f, a = f < 0.7f ? 1.f : (1.f - f) / 0.3f;
        if (f < 0.15f) drawRect(0, 0, 1, 1, withAlpha(kDef[REVIVE].color, 0.45f * (1.f - f / 0.15f)));
        ui::text(T("DEUXI\xC3\x88ME CHANCE", "SECOND CHANCE"), 0.5f, 0.3f, 0.07f, withAlpha(kDef[REVIVE].color, a), 1, ui::F_SBCOND, 0.08f, true);
    }
}

void shift(uint64_t dt) {  // menu ouvert en solo
    if (g_reload.since) g_reload.since += dt;
    if (g_reload.cutAt) g_reload.cutAt += dt;
    if (g_safeUntil) g_safeUntil += dt;
}

void frame(uint64_t t) {  // chaque image, fibre principale, apres punch::frame
    if (!playing()) return;
    const Ped p = me();
    if (!exists(p)) return;
    second(p, t);
    if (t >= g_nextHealth) {
        g_nextHealth = t + 1000;
        if (boxw::alive() && !g_buying) holdHealth(p, false);
    }
    reload(p, t);
    if (coop::inGame()) mates(p, t);
    for (int i = 0; i < COUNT; ++i) {
        Machine& m = g_m[i];
        if (!m.ready) continue;
        if (!exists(m.obj)) {  // effacee par le jeu
            m.ready = false;
            const bool again = ++m.lost <= 3;
            logf("atouts : %s disparue%s", kDef[i].name, again ? ", reposee" : " trop de fois, abandonnee");
            if (again) postSetup(i, false);
            continue;
        }
        box3d::addBlip(m.blip, m.spot, kDef[i].name);
        if (box3d::distTo(m.spot, coords(p)) < 60.f) light(m.spot, kDef[i].color);
    }
    if (boxw::alive()) drawPrompt(p, t);
}

std::string menuValue() { return fmt("%d/%d", owned(), int(COUNT)); }
std::string menuHelp() {
    std::string s = T("Sur la carte, une fois chacun :", "On the map, once each:");
    for (int i = 0; i < COUNT; ++i) s += fmt("%s %s %s", i ? "," : "", kDef[i].name, money(kDef[i].price).c_str());
    return s + ".";
}

}  // namespace perks
