// Bonus au sol : un zombie tue peut laisser un bonus la ou il tombe. Le modele flotte et tourne dans une lueur verte, on
// passe au travers et il s'active tout de suite. Inclus dans zombie.cpp apres perks.h.
//
// Modeles : ZombieMode\boite3d\undead_bonus_<nom>.zdr (tools\bonus3d), mis a la place d'objets du jeu comme la boite
// (box3d_load.h). kEach objets par bonus sont crees caches a la preparation, puis deplaces : rien a creer en plein combat.
// Un modele absent ou refuse laisse son icone a la place. En coop, chacun voit et ramasse les siens, comme les machines.
#pragma once
namespace drops {

constexpr const char* kFile[B_COUNT] = {"mort", "double", "munitions", "nuke"};  // ordre de BonusId ; noms de tools\bonus3d\3_zdr.js
// Comptoirs du jeu poses seulement dans des interieurs, ou nulle part, releves dans les placements.
constexpr uint64_t kHosts[] = {0x79E50F5E32A4E886ull /* mint_counter_deli_04a */,
                               0x9B684A014DB248A8ull /* mint_counter_dam_01a */,
                               0x941B4F214B4B5930ull /* mint_counter_branded_xero_01a */,
                               0x9D17CE079B7EFC2Full /* mint_desk_hotel_01a */,
                               0xA1EAF6566A537B57ull /* mint_counter_tattoo_01a */,
                               0x5C82A05EC5F1CA5Aull /* mint_counter_barber_02a */};
constexpr int kEach = 2;
constexpr double kLifeMs = 30000, kBlinkMs = 8000;
constexpr float kHigh = 1.0f;       // milieu du modele au-dessus du sol
constexpr float kTouch = 1.25f;     // a plat, depuis le milieu
constexpr double kAppearMs = 450;   // le temps de sortir du corps ; pas ramassable avant
constexpr wchar_t kFlag[] = L"ZOMBIEMODE_BONUS";

struct Drop {
    Object obj;
    bool ready = false, shown = false;  // objet cree ; objet visible
    bool live = false;
    Vector3 at{};                       // au sol
    double left = 0;                    // ms, fige pendant la pause
    float halo = 0.f;                   // 0 cache par un mur, 1 en vue
    uint64_t lookAt = 0;                // prochaine verification de la vue
    bool seen = false;
};
Drop g_d[B_COUNT][kEach];
box3d::load::Swap g_swap[B_COUNT];
unsigned g_run = 0;

template <class F> void each(F f) { for (int b = 0; b < B_COUNT; ++b) for (Drop& d : g_d[b]) f(b, d); }
int count() { int n = 0; each([&](int, Drop& d) { n += d.live; }); return n; }

void show(Drop& d, bool on) {
    if (!d.ready || d.shown == on) return;
    d.shown = on;
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, d.obj, on ? TRUE : FALSE);
}
void drop(Drop& d) { d.live = false, d.left = 0, show(d, false); }

void clear() { each([](int, Drop& d) { drop(d); }); }  // nouvelle partie

// Le sol sous le mort. Un corps projete ou sur une marche : au pire, sa propre hauteur.
Vector3 floorAt(Vector3 at) {
    float z = 0;
    if (groundZ(at.x, at.y, at.z + 0.5f, &z) && at.z - z > -0.5f && at.z - z < 3.f) at.z = z;
    else at.z -= 0.95f;
    return at;
}

void spawn(int b, Vector3 body) {
    if (b < 0 || b >= B_COUNT) return;
    Drop* d = &g_d[b][0];
    for (Drop& e : g_d[b]) {  // une place libre, sinon le plus vieux
        if (!e.live) { d = &e; break; }
        if (e.left < d->left) d = &e;
    }
    const Object obj = d->obj;
    const bool ready = d->ready, shown = d->shown;
    *d = Drop{};
    d->obj = obj, d->ready = ready, d->shown = shown;
    d->at = floorAt(body);
    d->left = kLifeMs;
    d->live = true;
    startVoice(g_sfx[S_BONUS_GET], 1.f, true, Entity{}, Vector3{d->at.x, d->at.y, d->at.z + kHigh});
    logf("bonus au sol : %s en %.1f, %.1f, %.1f%s", kBonus[b].fr, d->at.x, d->at.y, d->at.z, d->ready ? "" : " (en image)");
}

// ---- objets ----
void remember() {
    std::wstring v;
    each([&](int, Drop& d) {
        wchar_t s[48];
        if (d.obj.valid()) swprintf_s(s, L"%llx,%llx;", d.obj.a, d.obj.b), v += s;
    });
    SetEnvironmentVariableW(kFlag, v.empty() ? nullptr : v.c_str());
}
void recover() {  // mod recharge en pleine partie
    wchar_t v[1024] = {};
    const DWORD n = GetEnvironmentVariableW(kFlag, v, 1024);
    if (n && n < 1024)
        for (const wchar_t* p = v; *p && wcschr(p, L';'); p = wcschr(p, L';') + 1) {
            Object o;
            if (swscanf_s(p, L"%llx,%llx", &o.a, &o.b) != 2) break;
            if (o.valid() && exists(o)) deleteEntity(o);
        }
    SetEnvironmentVariableW(kFlag, nullptr);
}

bool create(int b, Drop& d, Vector3 at, std::string* why) {
    if (!vspawn::object(g_swap[b].model, at, &d.obj, why) || !exists(d.obj)) return false;
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, d.obj, FALSE);
    vh::invoke<void>(id::SET_ENTITY_COLLISION, d.obj, FALSE, FALSE, FALSE);  // on passe au travers, les balles aussi
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, d.obj, TRUE, TRUE);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, d.obj, TRUE);
    vh::invoke<void>(id::SET_ENTITY_LOD_DIST, d.obj, 150);
    d.shown = false;
    d.ready = true;
    return true;
}
bool setup(int b, Vector3 at, std::string* why) {
    using namespace box3d::load;
    const std::string f = kFile[b];
    uint64_t raw = 0;
    uint32_t file = 0;
    if (!verify(&raw, why) || !openFile(raw, g_dir + L"\\ZombieMode\\boite3d\\undead_bonus_" + std::wstring(f.begin(), f.end()) + L".zdr", &file, why)) return false;
    if (!(stillOurs(g_swap[b]) && g_swap[b].raw == file)) {
        g_swap[b] = Swap{};
        if (!swapIn(kHosts, std::size(kHosts), file, &g_swap[b], why)) return false;
    }
    if (!loadModel(g_swap[b].model, 5000)) { *why = "modele pas charge"; return false; }
    for (Drop& d : g_d[b])
        if (!create(b, d, at, why)) { if (why->empty()) *why = "creation refusee"; return false; }
    return true;
}
void begin() {  // worker, pendant la preparation, le joueur est au depart
    const unsigned run = ++g_run;
    each([](int, Drop& d) { d = Drop{}; });
    const Vector3 at = g_zones[size_t(g_zone)].pos;
    int n = 0;
    for (int b = 0; b < B_COUNT; ++b) {
        std::string why;
        const bool ok = setup(b, at, &why);
        remember();
        if (run != g_run) return;
        n += ok;
        if (!ok) logf("bonus au sol : %s en image (%s)", kBonus[b].fr, why.c_str());
        if (why == "modele pas charge") break;  // 5 s d'attente chacun : le jeu ne charge plus rien
    }
    logf("bonus au sol : %d/%d modeles prets", n, int(B_COUNT));
}
void end() {  // worker
    ++g_run;
    each([](int, Drop& d) {
        if (d.obj.valid() && exists(d.obj)) deleteEntity(d.obj);
        d = Drop{};
    });
    SetEnvironmentVariableW(kFlag, nullptr);
}
void release() {  // worker, apres end() : rend les objets au jeu, attend 5 s au plus
    using namespace box3d::load;
    int left = 0;
    for (Swap& s : g_swap) if (s.model) ++left, vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, s.model);
    if (!left) return;
    for (const uint64_t stop = now() + kUnloadMs;; WAIT(100)) {
        left = 0;
        for (Swap& s : g_swap) left += !swapOut(s);
        if (!left || now() >= stop) break;
    }
    logf("bonus au sol : objets du jeu rendus%s", left ? fmt(", %d encore en memoire", left).c_str() : "");
}

// ---- chaque image ----
bool visibleAt(double left) {  // clignote de plus en plus vite sur la fin
    if (left >= kBlinkMs) return true;
    const double step = left > kBlinkMs * 0.5 ? 400 : left > kBlinkMs * 0.2 ? 220 : 120;
    return std::fmod(left, step * 2) >= step * 0.8;
}
bool touches(Vector3 me_, Vector3 at) {
    const float x = me_.x - at.x, y = me_.y - at.y, z = me_.z - at.z;  // me_ : milieu du corps, environ 1 m
    return x * x + y * y < kTouch * kTouch && z > -0.8f && z < 2.4f;
}

// Halo vert face a la camera, et l'icone si le modele manque.
void glow(int b, Drop& d, Vector3 mid, uint64_t t, float strength) {
    const Vector3 cam = vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_COORD), rot = vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_ROT, 2);
    const intro::V3 f = intro::direction({rot.x, rot.y, rot.z});
    const float depth = (mid.x - cam.x) * f.x + (mid.y - cam.y) * f.y + (mid.z - cam.z) * f.z;
    float sx = 0.f, sy = 0.f;
    if (!(depth > 0.4f) || depth > 60.f || !dmg::g_toScreen(mid, &sx, &sy)) return;
    if (t >= d.lookAt) d.lookAt = t + 120, d.seen = !perks::blocked(cam, mid);  // l'image passe par-dessus le decor : pas a travers un mur
    d.halo += ((d.seen ? 1.f : 0.f) - d.halo) * 0.3f;
    const float th = std::tan(std::clamp(vh::invoke<float>(id::GET_GAMEPLAY_CAM_FOV), 10.f, 130.f) * 0.5f * 3.14159265f / 180.f);
    const float view = 2.f * th * depth;  // hauteur visible a cette distance
    const float a = d.halo * strength * std::clamp((60.f - depth) / 20.f, 0.f, 1.f), beat = 1.f + 0.06f * std::sin(float(t % 100000) * 0.004f);
    const float h = 1.9f * beat / view, w = h * ui::g_aspect();
    ui::img(ui::HALO, sx - w * 0.5f, sy - h * 0.5f, w, h, a * std::clamp((depth - 0.4f) / 1.2f, 0.f, 1.f));
    if (!d.ready) ui::img(ui::ICON0 + b, sx - w * 0.15f, sy - h * 0.15f, w * 0.3f, h * 0.3f, a);
}

// Toupie, un tour en 3,5 s, et un balancement penche de 14 degres au plus sur les deux autres axes, jamais en phase.
// Pas de tour complet la-dessus : le x2 et le crane se liraient a l'envers.
box3d::V3 turn(double age) {
    return {0.24f * float(std::sin(age * 0.0021)), 0.20f * float(std::sin(age * 0.0013 + 1.0)), float(std::fmod(age * 0.0018, 6.283185307))};
}

void frame(uint64_t t, double dt) {  // dt = 0 pendant la pause ; appele par updateBonuses, partie en cours
    const Ped p = me();
    const bool up = exists(p) && boxw::alive();
    const Vector3 c = up ? coords(p) : Vector3{};
    int taken = -1;
    each([&](int b, Drop& d) {
        if (!d.live) return;
        d.left -= dt;
        if (d.left <= 0) { drop(d); return; }
        if (d.ready && !exists(d.obj)) d.ready = d.shown = false, logf("bonus au sol : modele %s efface par le jeu", kFile[b]);
        const double age = kLifeMs - d.left;
        if (taken < 0 && !g_paused && up && age >= kAppearMs && touches(c, d.at)) { taken = b; drop(d); return; }  // un par image
        const float rise = 1.f - float(std::pow(1.0 - std::min(1.0, age / kAppearMs), 3));
        const Vector3 mid{d.at.x, d.at.y, d.at.z + 0.25f + (kHigh - 0.25f) * rise + 0.06f * float(std::sin(age * 0.0025))};
        const bool on = visibleAt(d.left);
        if (d.ready) boxw::place(d.obj, {{mid.x, mid.y, mid.z}, turn(age)});
        show(d, on);
        const float power = rise * (on ? 1.f : 0.35f) * (1.f + 0.12f * float(std::sin(age * 0.004)));
        if (up && dist(c, d.at) < 60.f) {
            // Vert au sol et autour ; blanc chaud entre le modele et le joueur, sinon l'or parait noir la nuit.
            vh::invoke<void>(box3d::kDrawLightWithRange, Vector3{mid.x, mid.y, mid.z - 0.45f}, 60, 255, 70, 3.6f, 9.f * power);
            const float x = c.x - mid.x, y = c.y - mid.y, l = std::max(0.5f, std::sqrt(x * x + y * y));
            vh::invoke<void>(box3d::kDrawLightWithRange, Vector3{mid.x + x / l * 0.9f, mid.y + y / l * 0.9f, mid.z + 0.5f}, 235, 255, 190, 2.f, 5.f * power);
        }
        glow(b, d, mid, t, power);
    });
    if (taken >= 0) useBonus(taken);
}

}  // namespace drops
