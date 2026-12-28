// Boite mystere 3D : colle entre les morceaux (box3d_*.h) et le mode. Inclus dans zombie.cpp apres le namespace coop.
#pragma once
namespace boxw {
box3d::State st;
const box3d::Spot* spot = nullptr;  // la zone a une boite
box3d::Spot placed;                 // la meme, posee sur le vrai sol
int nextBy[net::kMaxPlayers] = {};  // hote : le delai entre deux tirages est propre a chaque joueur (st.nextRound = le mien)
bool ready = false;                 // caisse et couvercle presents chez CE joueur
Object base, lid;
box3d::Host host;
box3d::Client client;
box3d::Grant grant;
int lost = 0;                       // fois ou le jeu a efface la boite pendant cette partie
unsigned g_run = 0;                 // numero de partie : arrete la pose des armes d'une partie finie
constexpr const wchar_t* kFlag = L"ZOMBIEMODE_BOITE3D";  // entites a retirer si le mod est recharge en pleine partie

bool inWorld() { return spot && ready; }
bool rolling() { return st.phase == box3d::Phase::Rolling || st.phase == box3d::Phase::Offer; }
void shift(uint64_t dt) { st.phaseAt += dt; }
float range() {
    const Ped p = me();
    return spot && exists(p) ? box3d::distTo(*spot, coords(p)) : 1e9f;
}
bool alive() {
    const Ped p = me();
    return playing() && exists(p) && !isDead(p) && !coop::g_down;
}
std::string menuValue() { return box3d::menuValue(st, *spot, coords(me()), std::max(1, g_round)); }

void broadcast() {
    if (!coop::hostGame()) return;
    for (int i = 1; i < net::kMaxPlayers; ++i) {
        if (!coop::g_mates[i].used) continue;
        box3d::StateMsg m{st, host.req};
        m.s.nextRound = nextBy[i];
        coop::S.sendReliable(i, box3d::encode(m, now()));
    }
}

// Au lancement, dans la fibre principale et avant le travail poste. Hote : appele apres l'envoi de M_START.
void reset() {
    ready = false;
    ++g_run;
    lost = 0;
    spot = nullptr;
    client.newGame();
    for (int& n : nextBy) n = 0;
    if (coop::guestGame()) {
        st.phase = box3d::Phase::Closed, st.nextRound = 0;  // serial garde : l'etat de l'hote (serial + 1) sera plus recent
    } else {
        host.newGame(st, now());
        broadcast();
    }
    // Pose tout de suite (pas dans begin) : l'hote doit pouvoir arbitrer des la premiere manche.
    const Zone& z = g_zones[size_t(g_zone)];
    const box3d::Spot* s = box3d::spotFor(z.name);
    if (s && box3d::distTo(*s, z.pos) <= z.radius) spot = s;  // zone deplacee dans zones.txt : pas de boite
}

void place(const Object& o, const box3d::Pose& p) {
    vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, o, Vector3{p.pos.x, p.pos.y, p.pos.z}, FALSE, FALSE, FALSE, -1.f);
    vh::invoke<void>(id::SET_ENTITY_ROTATION, o, Vector3{p.rot.x, p.rot.y, p.rot.z}, box3d::kRotOrder, FALSE);
}

void remember() {
    std::wstring v;
    const auto add = [&](const Object& o) {
        wchar_t s[48];
        if (o.valid()) swprintf_s(s, L"%llx,%llx;", o.a, o.b), v += s;
    };
    add(base), add(lid);
    for (const box3d::Arm& a : box3d::g_arms) add(a.obj);
    SetEnvironmentVariableW(kFlag, v.empty() ? nullptr : v.c_str());
}

void removeEntities() {
    box3d::removeBoxBlip();
    box3d::removeArms();
    for (Object* o : {&lid, &base}) {
        if (o->valid() && exists(*o)) deleteEntity(*o);
        *o = Object{};
    }
    SetEnvironmentVariableW(kFlag, nullptr);
}

bool g_arming = false;  // des armes 3D restent a charger
void end() {  // worker
    g_arming = false;
    ready = false;  // avant tout ce qui attend
    ++g_run;
    box3d::fxReset();
    removeEntities();
}
void release() { box3d::restoreArms(), box3d::restore(); }  // worker, apres end() : rend les accessoires au jeu, attend 5 s au plus

// Une arme par travail : les zombies et les achats passent entre deux. Le premier modele que le jeu ne charge pas arrete
// tout (5 s d'attente chacun) ; les armes sans objet gardent leur image.
bool loading() { return g_arming; }
void nextArm(int i, unsigned run, int made) {
    if (run != g_run) return;
    if (!ready || i >= kBoxModels) g_arming = false;
    if (!ready) return;
    if (i >= kBoxModels) {
        logf("boite 3D : %d/%d armes en 3D", made, kBoxModels);
        return;
    }
    progress::model(fmt(T("Armes 3D de la bo\xC3\xAEte %d/%d", "3D box weapons %d/%d"), i + 1, kBoxModels));
    const std::wstring dir = g_dir + L"\\ZombieMode\\boite3d";
    std::string why;
    box3d::Arm& a = box3d::g_arms[i];
    if (box3d::prepareArm(dir, i, &why)) {
        const box3d::Pose p = box3d::boxPose(*spot);
        const bool ok = box3d::createArm(i, Vector3{p.pos.x, p.pos.y, p.pos.z + box3d::kWeaponRestZ}, &why);
        remember();
        if (run != g_run || !ready) return;  // partie finie pendant le chargement : end() vient apres, il retire tout
        if (ok) a.ready = true, ++made;
        else if (why == "modele pas charge") {
            logf("boite 3D : arme %s, %s ; les autres gardent leur image", kBoxModel[i], why.c_str());
            g_arming = false;
            return;
        }
    }
    if (!a.ready) logf("boite 3D : arme %s en image (%s)", kBoxModel[i], why.c_str());
    ++progress::g_modelsDone;
    post([i, run, made] { nextArm(i + 1, run, made); });
}

void begin() {  // worker, pendant la preparation
    if (!spot) return;
    std::string why;
    if (!box3d::prepare(g_dir + L"\\ZombieMode\\boite3d", &why)) {
        logf("boite 3D : %s ; pas de boite", why.c_str());
        return;
    }
    placed = *spot;
    float ground = 0;
    if (groundZ(placed.pos.x, placed.pos.y, placed.pos.z + 1.f, &ground) && std::fabs(ground - placed.pos.z) < 2.5f) placed.pos.z = ground;
    else logf("boite 3D : sol pas trouve, hauteur donnee gardee");
    spot = &placed;
    const Vector3 at{spot->pos.x, spot->pos.y, spot->pos.z};
    bool ok = loadModel(box3d::boxModel(), 5000) && loadModel(box3d::lidModel(), 5000);
    if (!ok) why = "modele pas charge";
    ok = ok && vspawn::object(box3d::boxModel(), at, &base, &why) && exists(base);
    if (ok) remember();
    ok = ok && vspawn::object(box3d::lidModel(), at, &lid, &why) && exists(lid);
    if (!ok) {
        logf("boite 3D : creation refusee (%s) ; pas de boite", why.c_str());
        end();
        release();
        return;
    }
    remember();
    for (const Object& o : {base, lid}) {
        vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, o, TRUE, TRUE);
        vh::invoke<void>(id::SET_ENTITY_VISIBLE, o, TRUE);
        vh::invoke<void>(id::FREEZE_ENTITY_POSITION, o, TRUE);
        vh::invoke<void>(id::SET_ENTITY_LOD_DIST, o, 150);  // 60 m sinon, comme les accessoires remplaces
    }
    vh::invoke<void>(id::SET_ENTITY_COLLISION, lid, FALSE, FALSE, FALSE);  // il bouge : ne doit pousser personne
    place(base, box3d::boxPose(*spot));
    place(lid, box3d::lidPose(*spot, box3d::kLidClosedDeg));
    ready = true;  // en dernier : la fibre principale ne voit que du fini
    logf("boite 3D : posee");
    g_arming = true;
    progress::g_models += kBoxModels;
    post([run = g_run] { nextArm(0, run, 0); });
}

void recover() {  // au demarrage de la fibre principale : boite laissee par un rechargement en pleine partie
    wchar_t v[1024] = {};
    const DWORD n = GetEnvironmentVariableW(kFlag, v, 1024);
    if (!n || n >= 1024) return;
    for (const wchar_t* p = v; *p; p = wcschr(p, L';') + 1) {
        Object o;
        if (!wcschr(p, L';') || swscanf_s(p, L"%llx,%llx", &o.a, &o.b) != 2) break;
        if (o.valid() && exists(o)) deleteEntity(o);
    }
    SetEnvironmentVariableW(kFlag, nullptr);
    base = lid = Object{};
    logf("boite 3D : retiree apres un rechargement");
}

void settle() {  // arme prise : donnee une seule fois, chez l'acheteur seulement
    if (playing() && grant.due(st, coop::mySlot())) giveBoxWeapon(st.pick);
}

void open(int slot, uint32_t req) {  // hote ou solo : conditions deja verifiees
    host.req = req;
    box3d::buy(st, uint8_t(slot), uint8_t(drawPick(slot == coop::mySlot())), uint32_t(g_rng()), std::max(1, g_round), now());
    nextBy[slot] = st.nextRound;
    st.nextRound = nextBy[coop::mySlot()];
    logf("boite 3D : joueur %d, tirage %s", slot + 1, kBox[st.pick].name);
    broadcast();
}

void use() {
    if (!inWorld() || !alive() || range() > box3d::kUseDist) return;
    const int slot = coop::mySlot();
    if (box3d::canTake(st, uint8_t(slot), range())) {
        if (coop::guestGame()) {
            box3d::TakeMsg m;
            if (client.take(st, slot, &m)) coop::S.sendReliable(0, box3d::encode(m));
            return;
        }
        bool dup = false;
        if (box3d::Host::take(st, slot, st.serial, now(), &dup) == box3d::No::Ok && !dup) broadcast(), settle();
        return;
    }
    if (st.phase != box3d::Phase::Closed) return;
    if (g_buying || client.waiting() || !box3d::canBuy(st, std::max(1, g_round), g_money, range(), *spot)) { play(S_DENY); return; }
    if (coop::guestGame()) {
        box3d::BuyMsg m;
        if (client.buy(st, box3d::kPrice, &g_money, &m)) coop::S.sendReliable(0, box3d::encode(m));
        return;
    }
    g_money -= box3d::kPrice;
    open(slot, 0);
}

// Coop : messages de la boite. Vrai si D en etait un.
bool onData(int from, const std::vector<uint8_t>& d) {
    if (d.empty() || d[0] < box3d::M_BOX_BUY || d[0] > box3d::M_BOX_NO) return false;
    const uint64_t t = now();
    if (coop::hostGame() && from > 0 && from < net::kMaxPlayers) {
        const coop::Mate& mate = coop::g_mates[from];
        const bool nearBox = playing() && spot && mate.used && mate.fresh && !mate.dead &&
                             box3d::distTo(*spot, mate.pos) <= box3d::kUseDist + 2.f;
        bool dup = false;
        box3d::BuyMsg b;
        box3d::TakeMsg k;
        if (box3d::decode(d, &b)) {
            box3d::State theirs = st;
            theirs.nextRound = nextBy[from];
            const box3d::No no = host.buy(theirs, from, b, {spot != nullptr, nearBox, std::max(1, g_round)}, &dup);
            if (dup) return true;
            if (no == box3d::No::Ok) open(from, b.req);
            else coop::S.sendReliable(from, box3d::encode(box3d::NoMsg{b.req, no, std::max(0, theirs.nextRound)}));
        } else if (box3d::decode(d, &k)) {
            const box3d::No no = nearBox ? box3d::Host::take(st, from, k.serial, t, &dup) : box3d::No::Far;
            if (no != box3d::No::Ok) coop::S.sendReliable(from, box3d::encode(box3d::NoMsg{0, no, 0}));
            else if (!dup) broadcast();
        }
    } else if (coop::guestGame() && from == 0) {
        box3d::StateMsg m;
        box3d::NoMsg n;
        bool paid = false;
        if (box3d::decode(d, t, &m)) {
            if (client.state(st, m, coop::mySlot(), &paid)) settle();
        } else if (box3d::decode(d, &n) && client.refused(n, &g_money)) {
            play(S_DENY);
        }
    }
    return true;
}

void joined() { client.reset(), grant.reset(); }  // nouvel hote : ses numeros de tirage n'ont rien a voir

void playerLeft(int slot) {
    if (!coop::hostGame() || slot <= 0 || slot >= net::kMaxPlayers) return;
    nextBy[slot] = 0;  // la place peut resservir
    if (host.left(st, slot, now())) broadcast();
}

// L'arme en 3D. Faux : elle n'est pas la, dessiner l'image.
bool showArm(int model, uint64_t t) {
    if (model < 0 || model >= kBoxModels) return false;
    box3d::Arm& a = box3d::g_arms[model];
    if (a.ready && !exists(a.obj)) a.ready = a.shown = false;  // effacee par le jeu
    if (!a.ready) { box3d::hideArms(); return false; }
    place(a.obj, {box3d::weaponPos(*spot, st, t), {0, 0, box3d::weaponHeading(*spot, st, t)}});
    if (!a.shown) a.shown = true, vh::invoke<void>(id::SET_ENTITY_VISIBLE, a.obj, TRUE);
    box3d::hideArms(model);  // apres : jamais une image sans arme
    return true;
}

void frame(uint64_t t) {  // chaque image, fibre principale
    if (!playing() || !spot) return;
    if (!coop::guestGame() && box3d::tick(st, t)) broadcast();  // meme si la boite manque chez l'hote : il arbitre
    if (!ready) return;
    if (!exists(base) || !exists(lid)) {  // effacee par le jeu
        ready = false;
        const bool again = ++lost <= 3;  // le tirage et le delai (st) restent
        logf("boite 3D : disparue%s", again ? ", reposee" : " trop de fois, abandonnee");
        post([again, run = g_run] {
            if (run != g_run) return;  // partie finie entre-temps
            end();
            if (again && playing()) begin();
            else release();
        });
        return;
    }
    box3d::addBoxBlip(*spot);
    place(lid, box3d::lidPose(*spot, box3d::lidOpenDeg(st, t)));
    const BoxWeapon& w = kBox[st.pick];
    const uint32_t e = uint32_t(box3d::elapsedMs(st, t));
    const int model = box3d::shownModel(st, e, kBoxModels, w.model);
    if (!rolling() || (st.phase == box3d::Phase::Rolling && e < 1700)) {
        box3d::hideArms();  // couvercle encore presque ferme
    } else if (showArm(model, t)) {
        // l'arme est un vrai objet : il lui faut de la lumiere devant, pas seulement celle de la caisse
        box3d::fxGunLight(*spot, box3d::weaponHeight(st, t), st.phase == box3d::Phase::Offer ? kTierLight[w.tier] : nullptr);
    } else {
        const box3d::V3 p = box3d::weaponPos(*spot, st, t);
        const bool offer = st.phase == box3d::Phase::Offer;
        const float a = offer ? 1.f : bclamp((float(e) - 2350.f) / 300.f, 0, 1);  // invisible tant que le couvercle est ferme
        box3d::drawWeaponSprite(model, Vector3{p.x, p.y, p.z}, a, 1.f,
                                offer ? kTierLight[w.tier] : nullptr, offer ? 0.6f : 0.f);
    }
    box3d::fxFrame(*spot, st, t, w.tier);
    if (alive()) {
        box3d::PromptIn in;
        in.state = &st, in.spot = spot, in.me = coords(me());
        in.slot = coop::mySlot(), in.round = std::max(1, g_round), in.cash = g_money;
        in.weapon = w.name, in.color = kTierText[w.tier], in.t = t;
        box3d::drawPrompt(in);
    }
}
}  // namespace boxw
