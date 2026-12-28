// Theatre : portes a acheter et armes accrochees aux murs. Inclus dans zombie.cpp apres skymap.h.
// Portes : une seule fois pour tout le monde. L'hote decide (la premiere demande gagne) et envoie l'etat ; un invite paie d'avance
// et recupere son argent si quelqu'un l'a devance. Armes : chacun pour soi, rien ne passe par le reseau.
#pragma once
namespace theatre {

constexpr float kDoorDist = 1.9f, kGunDist = 1.7f;
int g_asked = -1;        // invite : porte demandee, deja payee
uint64_t g_askedAt = 0;

// Memes places que tools/theatre3d/donnees.py (ARMES). La premiere arme que le jeu accepte ; la derniere est une arme deja vue en jeu.
struct WallGun { const char* name[3]; uint32_t hash[3]; int price; };
const WallGun kWall[] = {
    {{"Girardi AZ1200"}, {0x2E40179Cu}, 1500},                                    // Ithaca : fusil a pompe
    {{"Fortune & Son Moreland 850", "Girardi AZ1200"}, {0xF238661Cu, 0x2E40179Cu}, 500},  // Olympia : fusil de chasse
    {{"Wortham W-14", "Duke 556"}, {0x77080F3Eu, 0x298D4E30u}, 500},               // M14
    {{"Duke 556"}, {0x298D4E30u}, 1200},                                          // M16
    {{"Schlamm DW-9", "Vom Feuer VF5"}, {0x42A2194Au, 0x9B877501u}, 1000},         // MP5
    {{"Wortham W-10", "Vom Feuer VF5"}, {0x241C85A2u, 0x9B877501u}, 1000},         // MPL
    {{"Scorpio Akulus"}, {0xA96D4140u}, 1000},                                    // PM63 : pistolet automatique
    {{"Kozlov Hind", "Kozlov KZ-59"}, {0x01B42DD9u, 0x5DD5E66Du}, 1200},           // AK74u : AK courte
    {{"Zhang Wu Type 9", "Vom Feuer VF5"}, {0x817F229Bu, 0x9B877501u}, 1000},      // MP40
    {{nullptr}, {0x4969611Cu}, 1000},                                             // couteau de chasse
    {{nullptr}, {0xC24E18BFu}, 1000},                                             // Claymore : pas de mine dans le jeu, des grenades
};
static_assert(std::size(kWall) == size_t(kGunKinds));
int g_pick[std::size(kWall)];  // laquelle des trois ; avance si le jeu refuse de la donner

bool here() { return g_big && sky::on() && boxw::alive(); }
uint32_t gunHash(int kind) { return kWall[kind].hash[g_pick[kind]]; }
const char* gunName(int kind) {
    if (kWall[kind].name[g_pick[kind]]) return kWall[kind].name[g_pick[kind]];
    return kind == 9 ? T("Couteau de combat", "Combat Knife") : T("Grenades", "Grenades");
}
void nextGun(int kind) { while (g_pick[kind] < 2 && kWall[kind].hash[g_pick[kind] + 1]) { ++g_pick[kind]; if (weaponValid(gunHash(kind))) return; } }
bool lastGun(int kind) { return g_pick[kind] >= 2 || !kWall[kind].hash[g_pick[kind] + 1]; }
void shopReset() {
    g_asked = -1;
    for (int k = 0; k < int(std::size(kWall)); ++k) { g_pick[k] = 0; if (!weaponValid(gunHash(k))) nextGun(k); }
}

int doorNear(V p, int* side, V* at) {  // porte verrouillee devant laquelle on se tient
    float best = kDoorDist;
    int gate = -1;
    for (const Leaf& l : g_plan.leaves) {
        if (g_plan.isOpen(l.gate)) continue;
        int s;
        const float d = Door::gap(l, p, &s);
        if (d < best) best = d, gate = l.gate, *side = s, *at = Door::middle(l);
    }
    if (gate >= 0) for (const Leaf& l : g_plan.leaves) {  // deux battants : le message au milieu
        const V m = Door::middle(l);
        if (l.gate == gate && flat(m, *at) > 0.1f && flat(m, *at) < 3.f && std::fabs(m.z - at->z) < 0.5f) { *at = {(m.x + at->x) / 2, (m.y + at->y) / 2, at->z}; break; }
    }
    return gate;
}
const Gun* gunNear(V p) {
    const Gun* best = nullptr;
    float bd = kGunDist;
    for (const Gun& g : g_plan.guns) {
        const float d = flat(g.at, p), front = (p.x - g.at.x) * g.nx + (p.y - g.at.y) * g.ny;
        if (d < bd && front > -0.1f && std::fabs(p.z - g.floor) < 1.f) bd = d, best = &g;
    }
    return best;
}

// ---- portes ----
void sendDoors(int gate, int buyer) {
    if (!coop::hostGame()) return;
    net::Writer w;
    w.u8(kMsgDoors).u16(uint16_t(g_plan.opened())).u16(uint16_t(g_sides)).u8(uint8_t(gate)).u8(uint8_t(buyer));
    coop::S.sendReliable(-1, w.b);
}
void opened(int gate, int side, int buyer) {
    openGate(gate, side);
    for (const Leaf& l : g_plan.leaves)
        if (l.gate == gate) { const Vector3 v = out(Door::middle(l)); startVoice(g_sfx[S_BUY], 1.f, true, Entity{}, Vector3{v.x, v.y, v.z + 1.2f}); break; }
    logf("theatre : porte %d ouverte par le joueur %d, manche %d", gate, buyer + 1, g_round);
    if (coop::inGame() && buyer != coop::mySlot()) notify(fmt(T("%s a ouvert une porte.", "%s opened a door."), coop::nameOf(buyer).c_str()));
}
bool useDoor(V p) {
    int side = 1;
    V at;
    const int gate = doorNear(p, &side, &at);
    if (gate < 0) return false;
    const int price = g_plan.prices[size_t(gate)];
    if (g_money < price || g_asked >= 0) { play(S_DENY); return true; }
    g_money -= price;
    popup(fmt("-%d", price), 0xE05050FF);
    if (coop::guestGame()) {
        g_asked = gate, g_askedAt = now();
        net::Writer w;
        w.u8(kMsgBuy).u8(uint8_t(gate)).u8(side > 0 ? 1 : 0);
        coop::S.sendReliable(0, w.b);
        return true;
    }
    opened(gate, side, coop::inGame() ? coop::mySlot() : 0);
    sendDoors(gate, 0);
    return true;
}
bool shopData(int from, const std::vector<uint8_t>& d) {
    if (d.empty() || (d[0] != kMsgBuy && d[0] != kMsgDoors)) return false;
    net::Reader r(d);
    const uint8_t type = r.u8();
    if (type == kMsgBuy) {
        const int gate = r.u8(), side = r.u8() ? 1 : -1;
        if (r.bad || !coop::hostGame() || from <= 0 || from >= net::kMaxPlayers || !g_big || gate >= int(g_plan.prices.size())) return true;
        const coop::Mate& m = coop::g_mates[from];
        float near_ = kFar;
        int s;
        if (m.used && m.fresh && !m.dead && playing())
            for (const Leaf& l : g_plan.leaves) if (l.gate == gate) near_ = std::min(near_, Door::gap(l, feet(m.pos), &s));
        const bool ok = !g_plan.isOpen(gate) && near_ < kDoorDist + 2.5f;
        if (ok) opened(gate, side, from);
        sendDoors(gate, ok ? from : 255);  // refus : l'etat part quand meme, celui qui avait paye est rembourse
        return true;
    }
    const uint32_t open = r.u16(), sides = r.u16();
    const int gate = r.u8(), buyer = r.u8();
    if (r.bad || !coop::guestGame() || from != 0 || !g_big) return true;
    for (int k = 0; k < int(g_plan.prices.size()); ++k)
        if (open >> k & 1u && !g_plan.isOpen(k)) opened(k, sides >> k & 1u ? 1 : -1, k == gate && buyer < net::kMaxPlayers ? buyer : 0);
    if (g_asked >= 0 && gate == g_asked) {
        if (buyer != coop::mySlot() && (buyer == 255 || g_plan.isOpen(gate))) g_money += g_plan.prices[size_t(gate)], play(S_DENY);  // devance
        g_asked = -1;
    }
    return true;
}

// ---- armes ----
int gunPrice(int kind) { return carried(me(), gunHash(kind)) && kind != 9 ? kWall[kind].price / 2 : kWall[kind].price; }
bool useGun(V p) {
    const Gun* g = gunNear(p);
    if (!g) return false;
    const int kind = g->kind;
    const bool had = carried(me(), gunHash(kind));
    const int price = gunPrice(kind);
    if (g_money < price || g_buying || (had && kind == 9)) { play(S_DENY); return true; }
    g_money -= price;
    g_buying = true;
    post([kind, price, had] {
        const Ped q = me();
        bool ok = false;
        for (;;) {
            ok = exists(q) && giveWeapon(q, gunHash(kind), kind != 10);
            if (ok || lastGun(kind) || !exists(q)) break;
            logf("theatre : %s refusee par le jeu, la suivante", gunName(kind));
            nextGun(kind);
        }
        if (ok) {
            if (!owns(gunHash(kind))) g_owned.push_back(gunHash(kind));
            g_owned.erase(std::remove_if(g_owned.begin(), g_owned.end(), [&](uint32_t h) { return !carried(q, h); }), g_owned.end());
            notify(fmt(had ? T("%s : munitions au maximum", "%s: ammo full") : T("%s : achet\xC3\xA9", "%s: bought"), gunName(kind)));
            popup(fmt("-%d", price), 0xE05050FF);
            play(S_BUY);
        } else {
            g_money += price;
            notify(T("Achat impossible, argent rendu (voir ZombieMode.log)", "Purchase failed, money refunded (see ZombieMode.log)"));
        }
        logf("theatre : arme murale %d, %s : %s", kind, gunName(kind), ok ? had ? "munitions" : "donnee" : "echec");
        g_buying = false;
    });
    return true;
}

bool use() {  // vrai : la touche etait pour une porte ou une arme murale
    if (!here()) return false;
    const V p = feet(coords(me()));
    return useDoor(p) || useGun(p);
}
void drawShop() {
    if (!here() || g_menuOpen) return;
    const V p = feet(coords(me()));
    box3d::Panel n;
    const auto price = [&](const char* what, int cost) {
        if (g_money < cost) n.info = fmt(T("%s  \xE2\x80\xA2  il te manque %s", "%s  \xE2\x80\xA2  you are %s short"), money(cost).c_str(), money(cost - g_money).c_str()), n.infoCol = 0xE04A4AFFu;
        else n.what = fmt("%s  \xE2\x80\xA2  %s", what, money(cost).c_str());
    };
    int side;
    V at;
    if (const int gate = doorNear(p, &side, &at); gate >= 0) {
        const Vector3 w = out(at);
        n.at = {w.x, w.y, w.z + 1.35f};
        n.title = T("PORTE VERROUILL\xC3\x89" "E", "LOCKED DOOR");
        if (g_asked >= 0) n.info = T("Ouverture\xE2\x80\xA6", "Opening\xE2\x80\xA6");
        else price(T("D\xC3\xA9verrouiller", "Unlock"), g_plan.prices[size_t(gate)]);
    } else if (const Gun* g = gunNear(p)) {
        const Vector3 w = out(g->at);
        n.at = {w.x, w.y, w.z + 0.25f};
        n.title = ui::upper(gunName(g->kind));
        const bool had = carried(me(), gunHash(g->kind));
        if (had && g->kind == 9) n.info = T("Tu l'as d\xC3\xA9j\xC3\xA0", "You already have it");
        else price(had ? T("Acheter des munitions", "Buy ammo") : T("Acheter", "Buy"), gunPrice(g->kind));
    } else {
        return;
    }
    box3d::drawPanel(n);
}
void shopFrame(uint64_t t) {
    if (!g_big || !playing()) return;
    if (g_asked >= 0 && t - g_askedAt > 8000) g_money += g_plan.prices[size_t(g_asked)], g_asked = -1;  // l'hote n'a pas repondu
    drawShop();
}

}  // namespace theatre
