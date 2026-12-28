// Lit une carte faite par le convertisseur avec le vrai code du mod, et la joue a vide : portes, chemins, machines, armes.
#include "../../src/theatreplan.h"
#include <string>
using namespace theatre;
int main(int argc, char** argv) {
    int bad = 0;
    for (int a = 1; a < argc; ++a) {
        std::wstring w(argv[a], argv[a] + strlen(argv[a]));
        Plan& p = g_plan;
        if (!p.load(w.c_str())) { printf("%s : REFUSE\n", argv[a]); ++bad; continue; }
        const auto fail = [&](const char* s, int k) { printf("  ECHEC %s %d\n", s, k); ++bad; };
        printf("%s : %zu morceaux %zu battants %zu portes %zu apparitions %zu cases\n", argv[a], p.parts.size(), p.leaves.size(), p.prices.size(), p.exits.size(), p.nodes.size());
        const auto reach = [&] { int n = 0; for (int e : p.exits) n += p.walk(p.at(e), p.start) < kFar; return n; };
        printf("  portes fermees : %d apparitions atteignent le joueur\n", reach());
        if (!reach()) fail("depart sans zombie", 0);
        for (int s = 0; s < 2; ++s) {
            p.lockAll();
            for (int g = 0; g < int(p.prices.size()); ++g) { p.unlock(g, s ? 1 : -1); printf("  porte %d ouverte (%d $) : %d\n", g, p.prices[size_t(g)], reach()); }
            if (reach() != int(p.exits.size())) fail("apparitions coupees, sens", s);
            for (size_t k = 0; k < p.machines.size(); ++k) { const Spot6& m = p.machines[k]; const float h = m.heading * 0.0174533f; const V f{m.x + std::sin(h) * (m.hy + .7f), m.y - std::cos(h) * (m.hy + .7f), m.z}; if (p.walk(p.start, f) >= kFar) fail("machine hors d'atteinte", int(k)); }
            for (size_t k = 0; k < p.guns.size(); ++k) { const Gun& g = p.guns[k]; const V f{g.at.x + g.nx * .7f, g.at.y + g.ny * .7f, g.floor}; if (p.find(f, true) < 0 || p.walk(p.start, f) >= kFar || std::fabs(f.z - g.floor) > 1.f) fail("arme hors d'atteinte", int(k)); }
            for (const Leaf& l : p.leaves) { int side; const V m = Door::middle(l); if (Door::gap(l, {m.x + .4f, m.y + .4f, l.hinge.z + l.lo.z}, &side) > 1.f) fail("battant introuvable", l.id); }
        }
        V to; if (!p.next(p.at(p.exits[0]), p.start, &to)) fail("zombie sans chemin", 0);
        for (const Part& q : p.parts) if (!(q.lo.x < q.hi.x) || q.hi.x - q.lo.x > 200) fail("morceau", int(&q - p.parts.data()));
        // un joueur ne sort pas : hors des cases, il y a un mur ou un mur invisible (verifie dans essai.js)
    }
    puts(bad ? "ECHECS" : "OK");
    return bad != 0;
}
