// Test hors du jeu des messages coop de la boite 3D (src\box3d_net.h).
#include <cstdio>
#include <random>
#include <vector>

#include "../src/box3d_net.h"

using namespace box3d;
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { ++g_fail; printf("ECHEC ligne %d : %s\n", __LINE__, #c); } } while (0)
using Bytes = std::vector<uint8_t>;

template <class F> static void sizes(const Bytes& b, F ok) {
    CHECK(ok(b));
    for (size_t n = 0; n < b.size(); ++n) CHECK(!ok(Bytes(b.begin(), b.begin() + n)));
    Bytes more = b;
    more.push_back(0);
    CHECK(!ok(more));
}

static void codec() {
    sizes(encode(BuyMsg{7, 9}), [](const Bytes& d) { BuyMsg m; return decode(d, &m) && m.req == 7 && m.serial == 9; });
    sizes(encode(TakeMsg{5}), [](const Bytes& d) { TakeMsg m; return decode(d, &m) && m.serial == 5; });
    sizes(encode(NoMsg{3, No::Round, 12}), [](const Bytes& d) { NoMsg m; return decode(d, &m) && m.req == 3 && m.why == No::Round && m.round == 12; });
    StateMsg a;
    a.s.phase = Phase::Offer, a.s.buyer = 2, a.s.pick = 11, a.s.seed = 0xDEADBEEF, a.s.serial = 77, a.s.nextRound = 8, a.s.phaseAt = 5000, a.req = 4;
    const Bytes b = encode(a, 6500);
    sizes(b, [](const Bytes& d) {  // horloge de l'autre PC : 1 000 000, l'age (1500) est garde
        StateMsg m;
        return decode(d, 1000000, &m) && m.s.phase == Phase::Offer && m.s.buyer == 2 && m.s.pick == 11 && m.s.seed == 0xDEADBEEF &&
               m.s.serial == 77 && m.s.nextRound == 8 && m.s.phaseAt == 998500 && m.req == 4;
    });
    StateMsg m;
    const struct { int first; int second; } wrong[] = {{0, 12}, {1, 4}, {2, 4}, {3, 12}, {4, 1}, {4, 2}, {16, 0x80}, {20, 0x80}};
    for (auto& w : wrong) {
        Bytes c = b;
        c[size_t(w.first)] = uint8_t(w.second);
        CHECK(!decode(c, 1000000, &m));
    }
    Bytes c = encode(NoMsg{3, No::Busy, 0});
    c[5] = 0; NoMsg n; CHECK(!decode(c, &n));
    c[5] = 8; CHECK(!decode(c, &n));
    CHECK(decode(b, 100, &m) && m.s.phaseAt == 0);  // PC allume depuis moins longtemps que l'age
    std::mt19937 g(1);  // octets au hasard : jamais de lecture hors limites ni de valeur interdite
    for (int i = 0; i < 300000; ++i) {
        Bytes d(g() % 30);
        for (auto& x : d) x = uint8_t(g());
        if (!d.empty()) d[0] = uint8_t(11 + g() % 4);
        BuyMsg bm; TakeMsg tm; NoMsg nm;
        decode(d, &bm), decode(d, &tm), decode(d, &nm);
        if (decode(d, 1u << 30, &m)) CHECK(m.s.buyer < 4 && m.s.pick < kPicks && m.s.taken < 2);
    }
}

// Partie simulee : 1 hote et 3 invites. LOSSY = copies en double, pertes et desordre (pire que le canal du mod).
struct Sim {
    struct Pkt { uint64_t at; int to, from; Bytes d; };
    struct Guest { State s; Client c; int money = 0, granted = 0, paid = 0, sent = 0, back = 0; Grant g; bool here = true; };
    std::mt19937 rng;
    bool lossy;
    uint64_t t = 1000, lastAt[4][4] = {};
    State s;
    Host h;
    Grant hg;
    Guest p[4];
    int opened[4] = {}, taken[4] = {}, hostGranted = 0, round = 1;
    std::vector<Pkt> line;

    Sim(unsigned seed, bool l) : rng(seed), lossy(l) {}
    void post(int from, int to, const Bytes& d) {
        if (!lossy) {  // fiable et dans l'ordre
            uint64_t at = std::max(lastAt[from][to], t + 20 + rng() % 150);
            lastAt[from][to] = at;
            line.push_back({at, to, from, d});
            return;
        }
        if (rng() % 5 == 0) return;
        for (int k = 1 + int(rng() % 3); k--;) line.push_back({t + rng() % 1500, to, from, d});
    }
    void all() { for (int i = 1; i < 4; ++i) if (p[i].here) post(0, i, encode(StateMsg{s, h.req}, t)); }
    void open(int who) {
        s.phase = Phase::Rolling, s.buyer = uint8_t(who), s.pick = uint8_t(rng() % 12), s.taken = 0, s.seed = rng();
        ++s.serial, s.nextRound = round + kEveryRounds, s.phaseAt = t;
        ++opened[who];
        all();
    }
    void newGame() {
        h.newGame(s, t);
        round = 1;
        for (int i = 1; i < 4; ++i) p[i].c.newGame(), p[i].money = 20000, p[i].paid = p[i].back = p[i].sent = 0, opened[i] = 0;
        all();
    }
    void deliver(const Pkt& k) {
        if (k.to == 0) {
            if (!p[k.from].here) return;
            BuyMsg b; TakeMsg tk; bool dup;
            if (decode(k.d, &b)) {
                const No why = h.buy(s, k.from, b, {true, rng() % 10 != 0, round}, &dup);
                if (dup) return;
                if (why == No::Ok) open(k.from);
                else post(0, k.from, encode(NoMsg{b.req, why, s.nextRound}));
            } else if (decode(k.d, &tk)) {
                const No why = Host::take(s, k.from, tk.serial, t, &dup);
                if (dup) return;
                if (why == No::Ok) ++taken[k.from], all();
                else post(0, k.from, encode(NoMsg{0, why, 0}));
            } else CHECK(false);
            return;
        }
        Guest& q = p[k.to];
        StateMsg m; NoMsg n; bool paid;
        if (decode(k.d, t, &m)) {
            const State was = q.s;
            if (q.c.state(q.s, m, k.to, &paid)) CHECK(q.s.serial != was.serial || rankOf(q.s) > rankOf(was) || was.serial == 0);
            q.paid += paid;
            if (q.g.due(q.s, k.to)) ++q.granted;
        } else if (decode(k.d, &n)) {
            const int before = q.money;
            q.c.refused(n, &q.money);
            q.back += q.money != before;
        } else CHECK(false);
    }
    void step(bool play) {
        t += 16;
        for (size_t i = 0; i < line.size();) {
            if (line[i].at > t) { ++i; continue; }
            const Pkt k = line[i];
            line.erase(line.begin() + long(i));
            deliver(k);
        }
        const uint64_t e = t - s.phaseAt;
        if (s.phase == Phase::Rolling && e >= kSpinMs) s.phase = Phase::Offer, s.phaseAt = t, all();
        else if (s.phase == Phase::Offer && e >= kHoldMs) s.phase = Phase::Closing, s.phaseAt = t, all();
        else if (s.phase == Phase::Closing && e >= kCloseMs) s.phase = Phase::Closed, s.phaseAt = t, all();
        if (hg.due(s, 0)) ++hostGranted;
        if (rng() % 200 == 0) ++round;
        if (!play) return;
        for (int i = 1; i < 4; ++i) {
            Guest& q = p[i];
            BuyMsg b; TakeMsg tk;
            if (q.here && rng() % 60 == 0 && q.c.buy(q.s, kPrice, &q.money, &b)) ++q.sent, post(i, 0, encode(b));
            if (q.here && rng() % 90 == 0 && q.c.take(q.s, i, &tk)) post(i, 0, encode(tk));
        }
        if (rng() % 300 == 0 && Host::canBuy(s, {true, true, round}) == No::Ok) h.req = 0, open(0);
        bool dup;
        if (s.buyer == 0 && s.phase == Phase::Offer && rng() % 200 == 0 && Host::take(s, 0, s.serial, t, &dup) == No::Ok && !dup) ++taken[0], all();
    }
};

static void games() {
    int buys = 0, backs = 0, takes = 0;
    for (unsigned seed = 1; seed <= 40; ++seed) {
        Sim m(seed, false);
        for (int game = 0; game < 3; ++game) {  // la partie d'avant laisse des messages en route
            m.newGame();
            for (int i = 0; i < 9000; ++i) m.step(true);
            if (game < 2) continue;
            for (int i = 0; i < 3000; ++i) m.step(false);
            for (int i = 1; i < 4; ++i) {
                const Sim::Guest& q = m.p[i];
                CHECK(!q.c.waiting());
                CHECK(q.paid == m.opened[i]);                       // paye = tirage ouvert, exactement
                CHECK(q.sent == q.paid + q.back);                   // chaque demande : confirmee ou rendue
                CHECK(q.money == 20000 - kPrice * q.paid);          // ni double debit ni argent perdu
                CHECK(q.granted == m.taken[i]);                     // une arme par prise
                CHECK(q.s.serial == m.s.serial && q.s.phase == m.s.phase && q.s.pick == m.s.pick && q.s.seed == m.s.seed);
                buys += q.paid, backs += q.back, takes += q.granted;
            }
            CHECK(m.hostGranted == m.taken[0]);
        }
    }
    CHECK(buys > 50 && backs > 50 && takes > 20);
    printf("canal fiable : %d achats, %d refus rembourses, %d armes prises\n", buys, backs, takes);
    // Ligne cassee : pertes, doublons, desordre. Une reponse perdue laisse le prix de cote, mais rien ne se paie deux fois.
    int o = 0;
    for (unsigned seed = 1; seed <= 40; ++seed) {
        Sim m(seed, true);
        m.newGame();
        for (int i = 0; i < 12000; ++i) m.step(true);
        for (int i = 0; i < 3000; ++i) m.step(false);
        for (int i = 1; i < 4; ++i) {
            const Sim::Guest& q = m.p[i];
            CHECK(q.paid <= m.opened[i] && m.opened[i] <= q.sent && q.granted <= m.taken[i]);
            CHECK(q.money == 20000 - kPrice * (q.paid + (q.c.waiting() ? 1 : 0)));
            o += m.opened[i];
        }
    }
    printf("ligne cassee : %d tirages\n", o);
}

static void cases() {
    State s, g; Host h; Client c; Grant gr; bool dup, paid;
    BuyMsg b; TakeMsg tk; int money = 2000;
    h.newGame(s, 100);
    CHECK(c.state(g, {s, 0}, 1, &paid) && !paid);
    CHECK(!c.state(g, {s, 0}, 1, &paid));  // doublon
    int poor = 1499; CHECK(!c.buy(g, kPrice, &poor, &b) && poor == 1499);
    CHECK(c.buy(g, kPrice, &money, &b) && money == 500);
    CHECK(!c.buy(g, 0, &money, &b));  // deja en attente
    const Host::View ok{true, true, 1};
    CHECK(h.buy(s, 1, b, ok, &dup) == No::Ok && !dup);
    s.phase = Phase::Rolling, s.buyer = 1, ++s.serial, s.phaseAt = 200, s.nextRound = 6;
    CHECK(h.buy(s, 1, b, ok, &dup) == No::Ok && dup);      // la meme demande n'ouvre pas deux fois
    CHECK(h.buy(s, 2, {1, 1}, ok, &dup) == No::Busy);      // deux acheteurs a la fois : le second est refuse
    const StateMsg roll{s, h.req};
    CHECK(c.state(g, roll, 1, &paid) && paid && !c.waiting() && money == 500);
    CHECK(!c.refused({b.req, No::Busy, 0}, &money) && money == 500);  // refus en retard : rien a rendre
    CHECK(!c.take(g, 1, &tk));  // pas encore offerte
    s.phase = Phase::Offer, s.phaseAt = 300;
    CHECK(c.state(g, {s, h.req}, 1, &paid) && !paid);
    CHECK(!c.state(g, roll, 1, &paid) && g.phase == Phase::Offer);  // ancien etat ignore
    CHECK(Host::take(s, 2, s.serial, 400, &dup) == No::NotYours && Host::take(s, 1, s.serial - 1, 400, &dup) == No::Late);
    CHECK(!c.take(g, 2, &tk) && c.take(g, 1, &tk) && !c.take(g, 1, &tk));
    State late = s;
    late.phase = Phase::Closing, late.phaseAt = 1000;
    State l2 = late;
    CHECK(Host::take(late, 1, s.serial, 1300, &dup) == No::Ok && late.taken && late.phaseAt == 1000);
    CHECK(newer(late, l2) && !newer(l2, late));
    CHECK(Host::take(l2, 1, s.serial, 1500, &dup) == No::Late && !l2.taken);
    CHECK(Host::take(s, 1, tk.serial, 400, &dup) == No::Ok && !dup && s.phase == Phase::Closing);
    CHECK(Host::take(s, 1, tk.serial, 400, &dup) == No::Ok && dup);
    c.state(g, {s, h.req}, 1, &paid);
    CHECK(gr.due(g, 1) && !gr.due(g, 1) && !gr.due(g, 2));
    CHECK(!h.left(s, 1, 500));  // arme deja prise : rien a changer
    s.phase = Phase::Closed;
    CHECK(h.buy(s, 1, {2, s.serial}, {true, true, 5}, &dup) == No::Round);
    CHECK(h.buy(s, 1, {3, s.serial}, {true, false, 6}, &dup) == No::Far);
    CHECK(h.buy(s, 1, {4, s.serial}, {false, true, 6}, &dup) == No::NoBox);
    CHECK(h.buy(s, 1, {5, s.serial - 1}, {true, true, 6}, &dup) == No::Stale);
    CHECK(h.buy(s, 0, {6, s.serial}, {true, true, 6}, &dup) == No::Ok && dup);
    // Depart de l'acheteur pendant le defilement : la boite se referme sans arme, et la place peut resservir.
    CHECK(h.buy(s, 1, {6, s.serial}, {true, true, 6}, &dup) == No::Ok && !dup);
    s.phase = Phase::Rolling, s.buyer = 1, s.taken = 0, ++s.serial;
    CHECK(!h.left(s, 2, 600) && h.left(s, 1, 600) && s.phase == Phase::Closing && !s.taken && s.phaseAt == 600);
    CHECK(c.state(g, {s, h.req}, 1, &paid) && !gr.due(g, 1));
    s.phase = Phase::Closed;
    CHECK(h.buy(s, 1, {1, s.serial}, {true, true, 99}, &dup) == No::Ok && !dup);  // nouveau joueur, numeros repartis de 1
    // Depart de l'hote avec une demande en attente, puis autre hote dont le serial est plus petit.
    money = 1500;
    c.buy(g, kPrice, &money, &b);
    c.reset(), gr.reset(), g = State{};
    CHECK(!c.waiting());
    State s2; Host h2;
    h2.newGame(s2, 1);
    CHECK(c.state(g, {s2, 0}, 1, &paid) && g.serial == 1);
    // Demande de la partie d'avant, arrivee apres la relance : refusee, et l'invite l'ignore.
    const uint32_t old = s2.serial;
    h2.newGame(s2, 2);
    CHECK(h2.buy(s2, 1, {1, old}, ok, &dup) == No::Stale);
    money = 1500;
    c.newGame();
    CHECK(!c.refused({1, No::Stale, 0}, &money) && money == 1500);
}

int main() {
    codec();
    cases();
    games();
    printf(g_fail ? "%d ECHEC(S)\n" : "OK\n", g_fail);
    return g_fail != 0;
}
