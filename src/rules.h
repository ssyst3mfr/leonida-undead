// Regles d'apparition et de remplacement des ennemis (issue #8, difficulte des cartes), sans appel au jeu : testees par tools\rulestest.cpp.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace rules {

// Point peut-etre a l'ecran : cone de 55 degres autour de l'axe de la camera (large, les murs ne comptent pas).
// Sans camera connue, on repond oui : on prefere garder un ennemi que le retirer sous les yeux du joueur.
inline bool inView(bool camOk, const float cam[3], const float fwd[3], const float at[3]) {
    if (!camOk) return true;
    const float dx = at[0] - cam[0], dy = at[1] - cam[1], dz = at[2] - cam[2];
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 0.5f) return true;
    return (dx * fwd[0] + dy * fwd[1] + dz * fwd[2]) / len > 0.5736f;  // cos 55
}

// Sol ou faire apparaitre un ennemi. `high` : premier sol en descendant de 15 m au-dessus du joueur ; `low` : en
// descendant de 2 m au-dessus de lui. S'ils different, il y a un toit entre les deux : jamais dessus.
// strict : terrain degage a la hauteur du joueur ; sinon le sol bas, jusqu'a 8 m d'ecart (terrain en pente).
inline bool pickGround(bool hasHigh, float high, bool hasLow, float low, float playerZ, bool strict, float* z) {
    if (strict) {
        if (!hasHigh || std::fabs(high - playerZ) > 3.5f) return false;
        if (hasLow && high - low > 1.5f) return false;       // sous un toit
        if (!hasLow && high > playerZ + 2.f) return false;   // pente ou toit : on ne sait pas
        *z = high;
        return true;
    }
    if (hasLow && std::fabs(low - playerZ) < 8.f) return *z = low, true;
    return false;
}

// Distance d'apparition (m) autour du joueur selon la difficulte de la carte : 0 facile, 1 moyen (plus pres).
struct Range {
    float lo, hi;
};
inline Range spawnRange(int difficulty, bool animal) {
    const Range r = difficulty > 0 ? Range{14.f, 22.f} : Range{20.f, 30.f};
    return animal ? Range{r.lo + 2.f, r.hi + 2.f} : r;
}

// Fond de l'eau (port, bassins) : de l'eau a l'air libre plus de 40 cm au-dessus de ce sol. Une hauteur d'eau
// invraisemblable (bien au-dessus du joueur) est ignoree.
inline bool underWater(bool hasWater, float water, float ground, float playerZ) {
    return hasWater && water > ground + 0.4f && water < playerZ + 3.f;
}

struct Watch {
    uint64_t born = 0;
    uint64_t lastNear = 0;  // derniere fois a moins de 25 m du joueur vise
    uint64_t lastSeen = 0;  // derniere fois dans le champ de la camera
    uint64_t lastHit = 0;   // derniere balle recue
    uint64_t lastMove = 0;  // derniere fois qu'il a avance de plus de 1,5 m
    uint64_t cutSince = 0;  // aucun chemin a pied jusqu'a sa proie, verifie deux fois (0 : il y en a un, ou on ne sait pas)
};

// Refaire cet ennemi ailleurs ? Jamais quand on lui tire dessus, ni quand on le voit ou vient de le voir (sauf s'il
// est immobile depuis 45 s : il est sans doute coince derriere un mur, et la manche ne finirait pas).
// `hurry` : animal, ou derniers ennemis de la manche ; on n'attend pas 35 s qu'il se debloque.
// Sans chemin jusqu'au joueur (enclos du zoo), il ne viendra jamais : des qu'on ne le voit plus, ou au bout de 12 s.
inline bool shouldRecycle(const Watch& w, uint64_t t, float d, bool hurry) {
    if (w.lastHit && t - w.lastHit < 8000) return false;
    const uint64_t away = t - w.lastNear, still = d > 6.f ? t - w.lastMove : 0;
    const bool cut = w.cutSince && d > 6.f;
    if (still <= 45000 && !(cut && t - w.cutSince > 12000) && w.lastSeen && t - w.lastSeen < 2500) return false;
    if (d > 120.f || cut) return true;
    if (t - w.born <= (hurry ? 15000u : 50000u)) return false;
    return away > (hurry ? 12000u : 35000u) || still > 12000;
}

// Resultat d'un calcul de chemin a pied du jeu. `endGap` / `endRise` : ecart entre la fin du chemin et le joueur (le jeu
// peut rendre un chemin partiel, qui s'arrete a la cloture). Un detour enorme compte comme « pas de chemin ».
enum class Walk { Unknown, Yes, No };
inline Walk walkResult(bool found, float endGap, float endRise, float length, float straight) {
    if (!found || endGap > 3.f || std::fabs(endRise) > 4.f) return Walk::No;
    return length > straight * 3.f + 25.f ? Walk::No : Walk::Yes;
}

// Points d'apparition deja verifies. Le jeu n'accepte qu'un calcul de chemin par seconde : le mod en verifie un en
// continu autour du joueur, et les ennemis apparaissent de preference sur ceux qui menent a lui.
struct Spot {
    float x, y, z;     // le point
    float px, py;      // ou etait le joueur a ce moment
    uint64_t at;       // quand
    bool ok;           // un chemin mene au joueur
    uint64_t used = 0; // derniere apparition ici
};
struct Spots {
    static constexpr size_t kMax = 64;
    std::vector<Spot> v;

    static bool valid(const Spot& s, float px, float py, uint64_t t) {  // le joueur n'a pas trop bouge depuis
        const float dx = s.px - px, dy = s.py - py;
        return dx * dx + dy * dy < 30.f * 30.f && t - s.at < 120000;
    }
    void add(const Spot& s) {
        if (v.size() >= kMax) v.erase(v.begin());
        v.push_back(s);
    }
    int count(float px, float py, uint64_t t) const {  // points valables qui menent au joueur
        int n = 0;
        for (const Spot& s : v) n += s.ok && valid(s, px, py, t);
        return n;
    }
    // Ce que l'on sait d'un point : l'avis du point verifie le plus proche, a moins de 4 m. Si rien ne mene au joueur
    // (il est sur un toit, une voiture...), les refus ne disent rien : on ne sait pas.
    Walk known(float x, float y, float z, float px, float py, uint64_t t) const {
        const Spot* best = nullptr;
        float bd = 16.f;
        for (const Spot& s : v) {
            const float dx = s.x - x, dy = s.y - y, d = dx * dx + dy * dy;
            if (d < bd && std::fabs(s.z - z) < 3.f && valid(s, px, py, t)) best = &s, bd = d;
        }
        if (!best) return Walk::Unknown;
        if (best->ok) return Walk::Yes;
        return count(px, py, t) ? Walk::No : Walk::Unknown;
    }
    // Un point verifie a la bonne distance du joueur, pas utilise depuis 2,5 s, au hasard (`dice`) parmi ceux que
    // `fits` accepte (hors de l'ecran, dans la zone). nullptr s'il n'y en a pas.
    template <class F>
    Spot* pick(float px, float py, uint64_t t, float lo, float hi, unsigned dice, F fits) {
        std::vector<Spot*> ok;
        for (Spot& s : v) {
            const float dx = s.x - px, dy = s.y - py, d = std::sqrt(dx * dx + dy * dy);
            if (s.ok && d >= lo && d <= hi && valid(s, px, py, t) && (!s.used || t - s.used > 2500) && fits(s)) ok.push_back(&s);
        }
        return ok.empty() ? nullptr : ok[dice % ok.size()];
    }
};

// Un ennemi se rapproche-t-il ? Sinon le mod verifie qu'un chemin mene a sa proie. Le joueur qui s'enfuit ne compte pas.
struct Closing {
    float best = 0.f;
    uint64_t at = 0;
};
inline uint64_t notCloser(Closing& c, uint64_t t, float d) {  // depuis combien de temps (ms)
    if (!c.at || d < c.best - 2.f || d > c.best + 10.f) c.best = d, c.at = t;
    return t - c.at;
}

// Animal qui n'avance pas : moins de 0,8 m en 1,5 s alors que sa proie est hors de portee (`reach`).
// level 0 : normal ; 1 : tache relancee, plus jamais le combat du jeu ; 2 : pousse par le mod. Puis 1, 2, 1...
struct Stall {
    float x = 0.f, y = 0.f;
    uint64_t since = 0;
    int level = 0;
};
inline bool stalled(Stall& s, uint64_t t, float x, float y, float d, float reach) {
    const float dx = x - s.x, dy = y - s.y;
    if (!s.since || d < reach || dx * dx + dy * dy > 0.64f) {
        s.x = x, s.y = y, s.since = t;
        return false;
    }
    if (t - s.since < 1500) return false;
    s.since = t;
    s.level = s.level == 1 ? 2 : 1;
    return true;
}

// Vitesse verticale d'un animal pousse : il suit la pente entre le sol sous lui et le sol 1 m devant. Marche trop haute
// ou sol inconnu : il retombe, le mur l'arrete.
inline float climb(bool ok, float here, float ahead, float speed) {
    const float slope = ahead - here;
    return ok && std::fabs(slope) < 1.2f ? slope * speed - 0.5f : -1.5f;
}

}  // namespace rules
