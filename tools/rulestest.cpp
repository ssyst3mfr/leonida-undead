// Test des regles d'apparition et de remplacement (issue #8). Aucun jeu necessaire.
#include "../src/rules.h"
#include <cstdio>

static int g_bad = 0;
#define CHECK(x) do { if (!(x)) ++g_bad, std::printf("ECHEC ligne %d : %s\n", __LINE__, #x); } while (0)

int main() {
    using namespace rules;
    // --- camera a l'origine, regarde vers le nord (y+)
    const float cam[3] = {0, 0, 0}, fwd[3] = {0, 1, 0};
    const float front[3] = {0, 30, 0}, side[3] = {30, 0, 0}, back[3] = {0, -30, 0}, edge[3] = {30, 30, 0}, roof[3] = {0, 20, 10};
    CHECK(inView(true, cam, fwd, front));
    CHECK(inView(true, cam, fwd, edge));   // 45 degres : bord de l'ecran
    CHECK(inView(true, cam, fwd, roof));
    CHECK(!inView(true, cam, fwd, side));
    CHECK(!inView(true, cam, fwd, back));
    CHECK(inView(false, cam, fwd, back));  // camera inconnue : prudence

    // --- sol, joueur a z = 10
    float z = -1;
    CHECK(pickGround(true, 10.2f, true, 10.2f, 10.f, true, &z) && z == 10.2f);     // cour de la prison
    CHECK(!pickGround(true, 16.f, true, 10.f, 10.f, true, &z));                    // toit a 6 m : refuse
    CHECK(!pickGround(true, 12.5f, true, 10.f, 10.f, true, &z));                   // toit bas a 2,5 m : refuse
    CHECK(!pickGround(true, 13.f, false, 0.f, 10.f, true, &z));                    // rien dessous : on ne sait pas
    z = -1;
    CHECK(pickGround(true, 16.f, true, 10.f, 10.f, false, &z) && z == 10.f);       // secours : dessous, jamais le toit
    CHECK(pickGround(true, 5.f, true, 5.f, 10.f, false, &z) && z == 5.f);          // terrain en pente
    CHECK(!pickGround(true, -3.f, true, -3.f, 10.f, false, &z));                   // trop bas
    CHECK(!pickGround(true, 16.f, false, 0.f, 10.f, false, &z));                   // toit seul : refuse meme en secours
    CHECK(pickGround(true, 10.f, true, 10.f, 10.f, false, &z) && z == 10.f);       // joueur lui-meme sur un toit

    // --- remplacement
    Watch w;
    const uint64_t t = 100000;
    w.born = 1000, w.lastNear = 50000, w.lastMove = t;
    CHECK(shouldRecycle(w, t, 60.f, false));          // coince depuis longtemps, jamais vu : oui
    w.lastSeen = t;
    CHECK(!shouldRecycle(w, t, 60.f, false));         // a l'ecran : non (avant : disparaissait)
    CHECK(!shouldRecycle(w, t, 150.f, false));        // meme loin
    CHECK(!shouldRecycle(w, t + 2000, 60.f, true));   // vu il y a 2 s
    CHECK(shouldRecycle(w, t + 3000, 60.f, false));   // dos tourne depuis 3 s
    w.lastHit = t;
    CHECK(!shouldRecycle(w, t + 5000, 150.f, true));  // on lui tire dessus : non
    CHECK(shouldRecycle(w, t + 9000, 150.f, false));
    Watch dog;
    dog.born = 1000, dog.lastNear = 5000, dog.lastMove = 17000;
    CHECK(shouldRecycle(dog, 18000, 40.f, true));     // animal parti : 12 s suffisent
    CHECK(!shouldRecycle(dog, 18000, 40.f, false));   // zombie en milieu de manche : patience
    CHECK(!shouldRecycle(dog, 14000, 40.f, true));    // trop recent
    dog.lastNear = 17000;
    CHECK(!shouldRecycle(dog, 18000, 40.f, true));    // il etait pres il y a 1 s
    Watch wall;  // coince a 15 m derriere un mur, dans l'axe de la camera
    wall.born = 1000, wall.lastNear = wall.lastSeen = 80000, wall.lastMove = 20000;
    wall.lastSeen = 50000;
    CHECK(shouldRecycle(wall, 80000, 15.f, false));   // immobile depuis 60 s, pas vu
    wall.lastSeen = 80000;
    CHECK(shouldRecycle(wall, 80000, 15.f, false));   // immobile depuis 60 s, meme dans le champ
    CHECK(!shouldRecycle(wall, 80000, 4.f, false));   // au contact du joueur : il attaque, ce n'est pas un blocage
    wall.lastMove = 60000;
    CHECK(!shouldRecycle(wall, 80000, 15.f, false));  // immobile depuis 20 s mais dans le champ : on attend
    // --- sans chemin jusqu'au joueur (enclos du zoo, issue Undead 8)
    Watch cut;
    cut.born = 1000, cut.lastNear = cut.lastSeen = cut.lastMove = 20000, cut.cutSince = 20000;
    CHECK(!shouldRecycle(cut, 21000, 18.f, false));   // encore sous nos yeux
    CHECK(shouldRecycle(cut, 23000, 18.f, false));    // plus regarde depuis 3 s : tout de suite, sans attendre 50 s
    cut.lastSeen = 33000;
    CHECK(shouldRecycle(cut, 33000, 18.f, false));    // plante devant nous depuis 13 s
    cut.lastHit = 30000;
    CHECK(!shouldRecycle(cut, 33000, 18.f, false));   // on lui tire dessus : non
    cut.lastHit = 0;
    CHECK(!shouldRecycle(cut, 33000, 3.f, false));    // au contact : non
    cut.cutSince = 0;
    CHECK(!shouldRecycle(cut, 36000, 18.f, false));   // un chemin existe : regles normales
    // --- resultat d'un calcul de chemin
    CHECK(walkResult(true, 0.5f, 1.f, 24.f, 20.f) == Walk::Yes);
    CHECK(walkResult(false, 0.f, 0.f, 0.f, 20.f) == Walk::No);
    CHECK(walkResult(true, 9.f, 0.f, 12.f, 20.f) == Walk::No);     // chemin partiel : s'arrete a la cloture
    CHECK(walkResult(true, 1.f, 7.f, 20.f, 20.f) == Walk::No);     // s'arrete un etage plus bas
    CHECK(walkResult(true, 1.f, 0.f, 80.f, 20.f) == Walk::Yes);    // contourne un batiment
    CHECK(walkResult(true, 1.f, 0.f, 200.f, 20.f) == Walk::No);    // fait le tour du zoo
    // --- points verifies
    Spots sp;
    const auto any = [](const Spot&) { return true; };
    CHECK(sp.known(20, 0, 0, 0, 0, 1000) == Walk::Unknown && !sp.pick(0, 0, 1000, 14, 22, 0, any));
    sp.add({20, 0, 0, 0, 0, 1000, false});
    CHECK(sp.known(21, 0, 0, 0, 0, 1000) == Walk::Unknown);         // aucun point ne mene au joueur : il est peut-etre perche
    sp.add({0, 18, 0, 0, 0, 1000, true});
    CHECK(sp.known(21, 0, 0, 0, 0, 1000) == Walk::No);              // maintenant ce refus compte
    CHECK(sp.known(21, 0, 5, 0, 0, 1000) == Walk::Unknown);         // autre etage
    CHECK(sp.known(26, 0, 0, 0, 0, 1000) == Walk::Unknown);         // trop loin du point refuse
    CHECK(sp.known(1, 18, 0, 0, 0, 1000) == Walk::Yes);
    sp.add({3, 18, 0, 0, 0, 1000, false});                         // l'autre cote de la cloture, 3 m plus loin
    CHECK(sp.known(1, 18, 0, 0, 0, 1000) == Walk::Yes && sp.known(2.5f, 18, 0, 0, 0, 1000) == Walk::No);  // le plus proche gagne
    Spot* got = sp.pick(0, 0, 2000, 14, 22, 7, any);
    CHECK(got && got->ok && got->y == 18.f);                       // jamais un point refuse
    got->used = 2000;
    CHECK(!sp.pick(0, 0, 3000, 14, 22, 7, any));                   // pas deux de suite au meme endroit
    CHECK(sp.pick(0, 0, 5000, 14, 22, 7, any) == got);
    CHECK(!sp.pick(0, 0, 5000, 20, 30, 7, any));                   // trop pres pour cette carte
    CHECK(!sp.pick(0, 0, 5000, 14, 22, 7, [](const Spot&) { return false; }));  // a l'ecran
    CHECK(!sp.pick(40, 18, 5000, 14, 60, 7, any));                 // le joueur est parti ailleurs
    CHECK(!sp.pick(0, 0, 200000, 14, 22, 7, any));                 // trop vieux
    for (int i = 0; i < 200; ++i) sp.add({float(i), 0, 0, 0, 0, 1000, true});
    CHECK(sp.v.size() == Spots::kMax && sp.v.back().x == 199.f);
    // --- un ennemi qui ne se rapproche plus
    Closing cl;
    CHECK(notCloser(cl, 1000, 30.f) == 0 && notCloser(cl, 2000, 29.f) == 1000);
    CHECK(notCloser(cl, 3000, 27.f) == 0);                         // il avance
    CHECK(notCloser(cl, 9000, 26.f) == 6000 && notCloser(cl, 9500, 38.f) == 0);  // le joueur s'enfuit : on repart de la
    // --- animal plante sur place : relance a 1,5 s, pousse a 3 s, et ainsi de suite
    Stall st;
    uint64_t at = 1000;
    int changes = 0;
    for (; at < 2500; at += 250) changes += stalled(st, at, 5.f, 5.f, 6.f, 2.2f);
    CHECK(changes == 0 && st.level == 0);
    CHECK(stalled(st, at, 5.f, 5.f, 6.f, 2.2f) && st.level == 1);
    for (at += 250; at < 4000; at += 250) CHECK(!stalled(st, at, 5.f, 5.f, 6.f, 2.2f));
    CHECK(stalled(st, at, 5.f, 5.f, 6.f, 2.2f) && st.level == 2);
    float x = 5.f;
    for (int i = 0; i < 40; ++i) { at += 250, x += 1.2f; CHECK(!stalled(st, at, x, 5.f, 20.f, 2.2f)); }  // il avance : rien ne change
    CHECK(st.level == 2);
    for (int i = 0; i < 40; ++i) { at += 250; CHECK(!stalled(st, at, x, 5.f, 1.5f, 2.2f)); }  // au contact : il mord, il n'est pas bloque
    Stall slow;  // un animal lent mais qui avance (0,7 m/s) n'est pas bloque
    for (int i = 0; i < 40; ++i) CHECK(!stalled(slow, 1000 + i * 250, 0.175f * i, 0.f, 15.f, 2.2f));
    CHECK(climb(true, 10.f, 10.f, 6.f) < 0.f && climb(true, 10.f, 10.5f, 6.f) > 2.f);  // plat, montee
    CHECK(climb(true, 10.f, 9.5f, 6.f) < -3.f);                                        // descente
    CHECK(climb(true, 10.f, 13.f, 6.f) == -1.5f && climb(false, 0.f, 0.f, 6.f) == -1.5f);  // mur, sol inconnu
    // --- difficulte des cartes : en moyen, plus pres, mais jamais colle au joueur
    const Range easy = spawnRange(0, false), medium = spawnRange(1, false), dogs = spawnRange(1, true);
    CHECK(easy.lo == 20.f && easy.hi == 30.f && spawnRange(0, true).lo == 22.f && spawnRange(0, true).hi == 32.f);  // comme avant
    CHECK(medium.lo < easy.lo && medium.hi < easy.hi && medium.lo >= 12.f && dogs.lo > medium.lo && dogs.hi < 25.f);
    // --- jamais dans l'eau : quai a 5 m, mer a 0
    CHECK(underWater(true, 0.f, -2.5f, 5.1f));    // fond du port
    CHECK(!underWater(true, 0.f, 4.9f, 5.1f));    // le quai
    CHECK(!underWater(true, 0.f, -0.2f, 1.f));    // 20 cm d'eau : on marche
    CHECK(!underWater(false, 0.f, -2.5f, 5.1f));  // pas d'eau ici
    CHECK(!underWater(true, 400.f, 4.f, 5.f));    // hauteur absurde : ignoree
    std::puts(g_bad ? "DES TESTS ONT ECHOUE" : "TOUT EST BON");
    return g_bad ? 1 : 0;
}
