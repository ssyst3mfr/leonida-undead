// Animations des zombies : marche, course et attaque faites pour le mod (tools\anims3d), a la place de celles du jeu.
// Le fichier .zcd est lu par le jeu lui-meme, a la place d'un dictionnaire qu'il n'utilise pas en balade (mini-jeu
// d'arcade), avec la methode de box3d_load.h. L'attaque ne passe plus par le combat du jeu : le mod joue le geste, puis
// enleve la vie et fait reagir le joueur au moment ou les mains arrivent sur lui.
// Rien ne marche (fichier absent, jeu different, clip refuse) : active() devient faux et le combat du jeu revient.
// Bloc de PLAY_ENTITY_SCRIPTED_ANIM et masque : OpenSix (GPL-3.0) et VISE (MIT).
#pragma once

namespace zanim {
constexpr uint32_t kClipDict = 0x43, kZcdVersion = 0x1F41;
constexpr uint32_t kDict = 0x1BF6FF90u;  // gameplay@melee@unarmed@arcade@zombie@standard@attack
constexpr uint32_t kReact = 0xA46B535Fu;  // gameplay@melee@unarmed@hit_reacts@stationary
constexpr uint32_t kReacts[] = {0x3CE7AC03u, 0x4C222E9Cu};  // torse, main gauche puis main droite
constexpr uint32_t kNoMover = 0x30DFE311u, kUpperOnly = 0xD89921AEu;  // NoMover_filter, BONEMASK_UPPERONLY
constexpr uint64_t kExists = 0xF280EAF2AC80BB34ull, kRequest = 0xCDE06B4B579D5D52ull, kLoaded = 0xFF64BF35D8009017ull, kRemove = 0xAC5CC2B9B89CEBAFull;
constexpr uint64_t kPlay = 0xB818030E885E113Aull, kPlaying = 0x593B6EB7211B62A3ull, kSpeed = 0x5ACC207E04945AEFull, kPadShake = 0xECA72F2AB74C7793ull;

struct Clip { uint32_t hash; float seconds, speed; };  // speed : m/s du clip a sa cadence normale
constexpr Clip kClips[] = {{0, 0, 0}, {0x914ACB39u, 68 / 30.f, 1.10f}, {0x429B008Eu, 22 / 30.f, 3.20f}, {0x44DF08F2u, 1.4f, 0.f}, {0xD2581CEEu, 2.6f, 0.f}};
enum { NONE, WALK, RUN, ATTACK, RISE };

box3d::load::Swap g_swap;
bool g_on = false, g_react = false;
int g_seen = 0, g_miss = 0;  // clips vus en train de jouer ; refus de suite
bool active() { return g_on; }

// --- fichier ---
bool callFindClips(uint64_t img, uint32_t hash, uint32_t* index) {
    using namespace box3d::load;
    *index = kNoIndex;
    __try {
        const uint64_t mod = reinterpret_cast<uint64_t (*)(uint32_t)>(img + kGetModule)(kClipDict);
        if (!mod || !readable(mod, 0x10)) return false;
        const uint64_t vt = *reinterpret_cast<uint64_t*>(mod);
        if (!vspawn::inImage(vt) || !readable(vt, 0xD0)) return false;
        const uint64_t find = *reinterpret_cast<uint64_t*>(vt + 0x10), wide = *reinterpret_cast<uint64_t*>(vt + 0xC8);
        if (!vspawn::inImage(find) || !vspawn::inImage(wide)) return false;
        if (reinterpret_cast<uint8_t (*)(uint64_t)>(wide)(mod)) return false;  // cles 64 bits : pas la build attendue
        const Key key = {3, 0, hash};
        uint32_t local = kNoSlot;
        reinterpret_cast<void (*)(uint64_t, uint32_t*, const Key*)>(find)(mod, &local, &key);
        if (local == kNoSlot) return true;
        uint32_t at = kNoIndex;
        reinterpret_cast<uint32_t* (*)(uint32_t, uint32_t*, uint32_t)>(img + kMakeIndex)(*reinterpret_cast<uint32_t*>(mod + 8), &at, local);
        *index = at;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *index = kNoIndex;
        return false;
    }
}

bool prepare(std::string* why) {
    using namespace box3d::load;
    uint64_t raw = 0;
    uint32_t file = 0;
    if (!verify(&raw, why) || !openFile(raw, g_dir + L"\\ZombieMode\\anims\\undead_anims.zcd", &file, why, kClipDict, kZcdVersion)) return false;
    if (stillOurs(g_swap)) return true;
    g_swap = {};
    const uint64_t img = vspawn::g_imgLo;
    Swap s;
    s.raw = file, s.model = kDict;
    if (!callFindClips(img, kDict, &s.index) || s.index == kNoIndex) { *why = "dictionnaire du jeu introuvable"; return false; }
    if (!readHandle(s.index, &s.old, &s.oldResource)) { *why = "case illisible"; return false; }
    if (s.old == file) {
        s.keep = true;
    } else {
        if (s.old == 0xFFFFFFFFu || s.old <= 0xFFFFu) { *why = "deja remplace par un autre mod"; return false; }
        if (callLoaded(img, s.index)) { *why = "dictionnaire deja charge par le jeu"; return false; }
        uint32_t now_ = 0;
        bool res = false;
        if (!callSet(img, s.index, file, true) || !readHandle(s.index, &now_, &res) || now_ != file || !res) {
            callSet(img, s.index, s.old, s.oldResource);
            *why = "remplacement refuse";
            return false;
        }
    }
    g_swap = s;
    return true;
}

bool waitFor(uint32_t dict, uint64_t ms) {
    if (!vh::invoke<bool>(kExists, dict)) return false;
    for (const uint64_t end = now() + ms; now() < end; WAIT(50)) {
        vh::invoke<void>(kRequest, dict);
        if (vh::invoke<bool>(kLoaded, dict)) return true;
    }
    return false;
}

void begin() {  // worker, pendant la preparation
    std::string why;
    g_on = false, g_seen = g_miss = 0;
    if (!prepare(&why)) { logf("animations des zombies : %s ; celles du jeu restent", why.c_str()); return; }
    if (!waitFor(kDict, 5000)) { logf("animations des zombies : le jeu ne charge pas le fichier ; les siennes restent"); return; }
    g_react = waitFor(kReact, 3000);
    g_on = true;
    logf("animations des zombies : chargees (case %u, fichier %u), reaction du joueur %s", g_swap.index, g_swap.raw, g_react ? "prete" : "absente");
}
void end() { g_on = false; }
void release() {  // worker, une fois les zombies retires
    g_on = false;
    if (!g_swap.model) return;
    vh::invoke<void>(kRemove, kDict);
    if (g_react) vh::invoke<void>(kRemove, kReact), g_react = false;
    for (const uint64_t end = now() + box3d::load::kUnloadMs; now() < end; WAIT(100))
        if (box3d::load::swapOut(g_swap)) { logf("animations des zombies : rendues au jeu"); return; }
    logf("animations des zombies : encore en memoire, rendues plus tard");
}

// --- jouer ---
struct alignas(16) Params { uint8_t b[0x90]; };
Params params(uint32_t dict, uint32_t clip, float phase, float rate, uint32_t mask, float in, float out, int ms, uint64_t anim, uint64_t task) {
    Params p{};
    const auto put = [&](int at, auto v) { memcpy(p.b + at, &v, sizeof v); };
    put(0x08, dict), put(0x0C, clip), put(0x10, phase), put(0x14, rate), put(0x18, 1.f), put(0x1C, mask);
    put(0x20, in), put(0x24, out);  // en secondes
    put(0x28, int32_t(ms)), put(0x38, anim), put(0x40, task), put(0x50, -1.f);
    return p;
}
void play(const Ped& p, const Params& a) { vh::invoke<void>(kPlay, p, reinterpret_cast<uint64_t>(&a)); }
bool playing(const Ped& p, int clip) { return vh::invoke<bool>(kPlaying, p, kDict, kClips[clip].hash, 1); }

void stop(Zombie& z) {
    if (z.anim && exists(z.ped)) vh::invoke<void>(id::CLEAR_PED_SECONDARY_TASK, z.ped);
    z.anim = NONE;
}
void surface(Zombie& z);
void giveUp() {
    logf("animations des zombies : le jeu ne les joue pas (%d refus) ; son combat revient", g_miss);
    g_on = false;
    for (Zombie& z : g_z) {
        if (z.rise) surface(z);
        if (z.dead) continue;
        stop(z);
        z.hitAt = 0, z.engaged = false, z.nextTask = 0;
    }
}
void seenPlaying(bool yes) {
    if (yes) {
        if (!g_seen++) logf("animations des zombies : premier clip vu en train de jouer");
        g_miss = 0;
    } else if (++g_miss >= 25 && !g_seen) {
        giveUp();
    }
}

// Marche ou course par-dessus le deplacement du jeu, a la cadence de sa vraie vitesse : les pieds ne glissent pas.
int pick(int was, float speed) {
    if (speed < (was ? 0.2f : 0.35f)) return NONE;
    return speed < (was == RUN ? 1.9f : 2.3f) ? WALK : RUN;
}
float cadence(int clip, float speed) { return std::clamp(speed / kClips[clip].speed, 0.5f, 2.f); }
float phaseOf(const Zombie& z, uint64_t t) {
    const float p = z.phase + float(t - z.animSet) / 1000.f * z.rate / kClips[z.anim].seconds;
    return p - std::floor(p);
}
void move(Zombie& z, uint64_t t) {
    if (t < z.animAt) return;
    z.animAt = t + 100;
    z.speed += (vh::invoke<float>(kSpeed, z.ped) - z.speed) * 0.5f;
    const bool off = vh::invoke<bool>(id::IS_PED_RAGDOLL, z.ped) || vh::invoke<bool>(sky::kGettingUp, z.ped) || vh::invoke<bool>(sky::kIsClimbing, z.ped);
    const int want = off ? NONE : pick(z.anim, z.speed);
    if (want == NONE) return stop(z);
    if (z.anim && t >= z.checkAt) {  // une tache du mod ou du jeu a pu le couper
        z.checkAt = t + 500;
        const bool ok = playing(z.ped, z.anim);
        seenPlaying(ok);
        if (!g_on) return;
        if (!ok) z.phase = phaseOf(z, t), z.animSet = t, z.rate = 0.f;  // relance plus bas, au meme pas
    }
    const float rate = cadence(want, z.speed);
    if (want == z.anim && (z.rate > 0.f ? std::fabs(rate / z.rate - 1.f) < 0.15f || t - z.animSet < 300 : false)) return;
    z.phase = z.anim ? phaseOf(z, t) : z.fresh ? 0.f : frand(0.f, 1.f);  // sorti du sol : la sortie finit sur la premiere image de la marche
    z.fresh = false;
    z.anim = want, z.rate = rate, z.animSet = t, z.checkAt = t + 500;
    play(z.ped, params(kDict, kClips[want].hash, z.phase, rate, kNoMover, 0.2f, 0.2f, -1, 1, 1));
}

// --- attaque ---
constexpr uint32_t kBlows[] = {500, 733};  // images 15 et 22 : une main, puis l'autre
constexpr uint32_t kAttackMs = 1400;
constexpr float kStart = 1.6f, kReach = 2.0f;
bool inReach(Vector3 z, float heading, Vector3 p, float reach) {
    const float dx = p.x - z.x, dy = p.y - z.y, d = std::sqrt(dx * dx + dy * dy);
    if (d > reach || std::fabs(p.z - z.z) > 1.3f) return false;
    return d < 0.4f || (-std::sin(heading) * dx + std::cos(heading) * dy) / d > 0.35f;
}
bool sees(Vector3 a, Vector3 b) {
    if (!sky::on()) return true;
    return theatre::g_big ? theatre::sees(a, b) : sky::g_grid.sees({a.x, a.y}, {b.x, b.y});
}
// La part de la vie de depart, pas de la vie augmentee : Mastodonte et la boutique doivent servir a quelque chose.
int blowDamage(int maxHp) { return std::max(3, int(float(g_origMaxHp > 0 ? std::min(g_origMaxHp, maxHp) : maxHp) * 0.05f)); }

void hurt(const Zombie& z, const Ped& p, int blow, uint64_t t) {
    static uint64_t last = 0;
    vh::invoke<void>(id::APPLY_DAMAGE_TO_PED, p, blowDamage(maxHealth(p)), 0, z.ped, FALSE, 0u);
    if (t - last < 200 || isDead(p)) return;  // plusieurs zombies a la fois : un seul sursaut
    last = t;
    vh::invoke<void>(kPadShake, 0, 180, 160);
    if (g_react && !vh::invoke<bool>(id::IS_PED_RAGDOLL, p))
        play(p, params(kReact, kReacts[blow & 1], 0.f, 1.f, kUpperOnly, 0.06f, 0.25f, 650, 0, 1));
}
void cancel(Zombie& z, uint64_t t) {
    z.hitAt = 0, z.nextTask = 0, z.chasedAt = 0;
    z.nextHit = t + uint64_t(frand(150.f, 500.f));
}
void attack(Zombie& z, const coop::Target& prey, uint64_t t) {
    const Vector3 at = coords(z.ped);
    const uint64_t e = t - z.hitAt;
    if (e < 450) {  // il se tourne vers sa proie, sans la suivre jusqu'au bout : on peut esquiver
        const float want = std::atan2(-(prey.pos.x - at.x), prey.pos.y - at.y), was = vh::invoke<float>(id::GET_ENTITY_HEADING, z.ped);
        const float turn = std::remainder(want - was, 6.2831853f), most = 7.f * std::min(float(t - z.turnAt) / 1000.f, 0.1f);
        vh::invoke<void>(id::SET_ENTITY_HEADING, z.ped, was + std::clamp(turn, -most, most));
    }
    z.turnAt = t;
    if (e >= 250 && !z.checked) {
        z.checked = true;
        seenPlaying(playing(z.ped, ATTACK));
        if (!g_on) return;
    }
    while (z.blows < int(std::size(kBlows)) && e >= kBlows[z.blows]) {
        const int blow = z.blows++;
        // En coop, chaque PC ne blesse que son joueur : la copie du zombie chez l'autre s'en charge pour lui.
        if (prey.slot == coop::mySlot() && inReach(at, vh::invoke<float>(id::GET_ENTITY_HEADING, z.ped), prey.pos, kReach) && sees(at, prey.pos)) hurt(z, prey.ped, blow, t);
    }
    if (e >= kAttackMs) cancel(z, t);
}
void strike(Zombie& z, uint64_t t) {
    stop(z);
    vh::invoke<void>(id::CLEAR_PED_TASKS, z.ped, FALSE, FALSE);
    z.hitAt = z.turnAt = t, z.blows = 0, z.checked = false;
    play(z.ped, params(kDict, kClips[ATTACK].hash, 0.f, 1.f, 0, 0.12f, 0.2f, -1, 0, 0));
}

// --- sortie du sol, a l'apparition ---
// Le corps du jeu reste debout a sa place ; seul le squelette descend de 1,8 m puis rampe dehors. La terre est un effet du jeu
// (dictionnaire ent_core_amb, toujours charge) lance en boucle puis arrete : il ne peut donc pas rester apres le zombie.
constexpr uint64_t kFxAsset = 0x3DCB22ED5EF24F80ull, kFxLoopAt = 0x98DF1D7AC33CD18Cull, kFxStop = 0xF774ECC4DD68F0C5ull, kFxExists = 0x9E1770D5622A500Aull;
constexpr uint64_t kLegIk = 0x900601423C690A47ull;  // (ped, mode) : 0 sans, 2 complet
constexpr uint32_t kCoreAmb = 0x416E9243u, kSoil = 0x02A5B3F8u;  // ent_core_amb, ent_amb_soil_uprooted
constexpr uint64_t kRiseMs = 2550, kDustFrom = 100, kDustTo = 1300;
constexpr float kHole = 0.55f;  // le trou est derriere lui : il rampe jusqu'a sa place

bool bury(Zombie& z) {
    if (z.species >= 0 || !g_on) return false;
    z.rise = 1, z.shown = false;
    return true;
}
void endDust(Zombie& z) {
    if (z.dust && vh::invoke<bool>(kFxExists, z.dust)) vh::invoke<void>(kFxStop, z.dust, FALSE);
    z.dust = 0;
}
void show(Zombie& z) {
    if (!z.shown && exists(z.ped)) vh::invoke<void>(id::SET_ENTITY_VISIBLE, z.ped, TRUE);
    z.shown = true;
}
void surface(Zombie& z) {  // sorti, ou coupe en route
    endDust(z);
    show(z);
    if (z.rise == 2 && exists(z.ped)) vh::invoke<void>(kLegIk, z.ped, 2);
    const uint64_t t = now();
    z.rise = 0, z.nextTask = 0, z.chasedAt = 0, z.speed = 0.f, z.fresh = true;
    z.nextHit = t + 300, z.lastMove = t;
}
void rise(Zombie& z, uint64_t t) {
    static int logs = 0;
    if (z.rise == 1) {
        if (z.copy) {  // invite : un zombie deja en marche chez l'hote (partie rejointe en route) ne ressort pas du sol
            if (z.track.empty() && t - z.born < 500) return;
            if (!z.track.empty() && sync::len(z.track.newest().vel) > 0.4f) return surface(z);
        }
        vh::invoke<void>(kLegIk, z.ped, 0);  // les pieds ne cherchent pas le sol
        play(z.ped, params(kDict, kClips[RISE].hash, 0.f, 1.f, 0, 0.f, 0.25f, -1, 0, 0));
        z.rise = 2, z.riseAt = t, z.checked = false;
        return;
    }
    const uint64_t e = t - z.riseAt;
    if (!z.checked && e >= 60) {  // cache tant que le clip n'a pas pris : sinon on le verrait debout une image
        const bool ok = playing(z.ped, RISE);
        if (ok || e >= 400) {
            z.checked = true;
            if (++logs <= 12) logf("sortie du sol : ennemi %u, clip %s apres %llu ms", unsigned(z.zid), ok ? "joue" : "refuse", static_cast<unsigned long long>(e));
            if (!ok) return surface(z);
            show(z);
        }
    }
    if (!z.dust && e >= kDustFrom && e < kDustTo && z.checked) {
        const Vector3 at = coords(z.ped);
        const float h = vh::invoke<float>(id::GET_ENTITY_HEADING, z.ped);
        const Vector3 hole{at.x + std::sin(h) * kHole, at.y - std::cos(h) * kHole, at.z - 0.93f};
        vh::invoke<void>(kFxAsset, kCoreAmb);
        z.dust = vh::invoke<int>(kFxLoopAt, kSoil, hole, Vector3{}, 1.f, FALSE, FALSE, FALSE, TRUE, 0);
        static int seenFx = 0;
        if (++seenFx <= 3) logf("sortie du sol : effet de terre %d", z.dust);
        if (!z.dust) z.dust = -1;  // refuse : ne pas redemander a chaque image
    }
    if (z.dust && e >= kDustTo) endDust(z);
    if (e >= kRiseMs || (z.checked && vh::invoke<bool>(id::IS_PED_RAGDOLL, z.ped))) surface(z);
}

void frame(uint64_t t) {  // principale, chaque image
    if (!g_on) return;
    for (Zombie& z : g_z) {
        if (z.species >= 0) continue;
        if (z.dead || z.frozen || !exists(z.ped)) {
            if (z.rise) surface(z);
            stop(z);
            z.hitAt = 0;
            continue;
        }
        if (z.rise) {
            rise(z, t);
            continue;
        }
        if (z.hitAt || t >= z.nextHit) {
            const Vector3 at = coords(z.ped);
            coop::Target prey;
            const bool any = g_phase == Phase::Wave && coop::nearest(at, &prey);
            const bool down = vh::invoke<bool>(id::IS_PED_RAGDOLL, z.ped) || vh::invoke<bool>(sky::kGettingUp, z.ped);
            if (z.hitAt) {
                if (!any || down) cancel(z, t);
                else attack(z, prey, t);
                if (!g_on) return;
                if (z.hitAt) continue;
            } else if (any && !down && !z.burnAt && std::fabs(prey.pos.z - at.z) < 1.3f && std::hypot(prey.pos.x - at.x, prey.pos.y - at.y) < kStart && sees(at, prey.pos)) {
                strike(z, t);
                continue;
            } else {
                z.nextHit = t + 60;
                // Le jeu l'a remis en combat de lui-meme : pas de coup de poing
                if (any && t >= z.peaceAt) {
                    z.peaceAt = t + 300;
                    if (vh::invoke<bool>(id::IS_PED_IN_COMBAT, z.ped, prey.ped)) vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, z.ped, FALSE, FALSE), z.nextTask = 0, z.chasedAt = 0;
                }
            }
        }
        move(z, t);
        if (!g_on) return;
    }
}
}  // namespace zanim
