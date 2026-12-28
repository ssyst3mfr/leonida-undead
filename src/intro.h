// Trajectoire de la camera d'introduction, sans appel au jeu : testee par tools\introtest.cpp.
//   ciel    : haut au-dessus de la zone, elle tourne lentement en regardant l'horizon. Dure tant que la zone charge.
//   plongee : descente en spirale jusqu'au visage du joueur, puis un court arret en gros plan.
//   tour    : elle recule, fait le tour de la zone et revient exactement sur la camera du jeu.
// Repere du jeu : x est, y nord, z haut, angles en radians. Un angle `a` autour du joueur = direction (cos a, sin a).
#pragma once
#include <algorithm>
#include <cmath>

namespace intro {

constexpr float kPi = 3.14159265f;
constexpr float kSkyH = 90.f, kSkyR = 55.f, kSkySpin = 0.2f;    // m, m, rad/s
constexpr float kSkyLook = 220.f;                               // m : point regarde depuis le ciel, de l'autre cote de la zone
constexpr float kDive = 2.6f, kHold = 0.45f, kTour = 8.4f;      // secondes
constexpr float kPull = 1.5f, kBack = 1.7f;                     // debut et fin du tour : recul, retour au joueur
constexpr float kFaceD = 2.1f, kFaceH = 0.05f;                  // gros plan : distance au visage, hauteur au-dessus
constexpr int kSamples = 32;

struct V3 {
    float x = 0.f, y = 0.f, z = 0.f;
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float length(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline V3 unit(V3 a) {
    const float l = length(a);
    return l > 1e-5f ? a * (1.f / l) : V3{0.f, 1.f, 0.f};
}
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
// Depart et arrivee sans a-coup (vitesse et acceleration nulles aux deux bouts).
inline float smooth(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}
inline float wrap(float a) {  // dans [-pi, pi]
    return std::remainder(a, 2.f * kPi);
}

struct Pose {
    V3 pos, dir;  // dir : direction regardee, longueur 1
    float roll = 0.f, fov = 50.f;
};
// Angles pour le jeu (ordre 2) : tangage, roulis, cap.
inline V3 angles(const Pose& p) { return {std::asin(std::clamp(p.dir.z, -1.f, 1.f)), p.roll, std::atan2(-p.dir.x, p.dir.y)}; }
inline V3 direction(V3 rot) {
    const float c = std::cos(rot.x);
    return {-std::sin(rot.z) * c, std::cos(rot.z) * c, std::sin(rot.x)};
}

struct Path {
    V3 head;                     // tete du joueur
    float front = 0.f;           // angle de la direction que le joueur regarde
    float radius = 70.f;         // rayon du tour
    float height[kSamples] = {};  // hauteur du tour au-dessus de la tete, par angle
    float sweep = 2.f * kPi;     // angle total du tour (signe = sens)

    V3 around(float a, float r, float h) const { return {head.x + std::cos(a) * r, head.y + std::sin(a) * r, head.z + h}; }
    float heightAt(float a) const {
        float i = a / (2.f * kPi) * float(kSamples);
        i -= std::floor(i / float(kSamples)) * float(kSamples);
        const int lo = int(i) % kSamples;
        const float t = i - std::floor(i), u = 1.f - t;
        auto at = [&](int k) { return height[(lo + k + kSamples) % kSamples]; };
        // courbe B cubique : pas de cassure de vitesse en montant au-dessus d'un toit
        return (u * u * u * at(-1) + (3.f * t * t * t - 6.f * t * t + 4.f) * at(0) + (3.f * u * u * u - 6.f * u * u + 4.f) * at(1) + t * t * t * at(2)) / 6.f;
    }
};

// `heading` : cap du joueur. `zoneRadius` : rayon de la zone.
inline Path start(V3 head, float heading, float zoneRadius) {
    Path p;
    p.head = head;
    p.front = heading + kPi / 2.f;
    p.radius = std::clamp(zoneRadius * 0.35f, 45.f, 85.f);
    for (float& h : p.height) h = 16.f + 0.25f * p.radius;
    return p;
}

// Toits et grues : `top[i]` = plus haut obstacle vers l'angle i, au-dessus de la tete. La camera passe au-dessus, en
// montant et en redescendant en douceur.
inline void clear(Path& p, const float top[kSamples]) {
    float need[kSamples], wide[kSamples];
    for (int i = 0; i < kSamples; ++i) need[i] = std::clamp(top[i] + 9.f, 16.f + 0.25f * p.radius, 95.f);
    for (int i = 0; i < kSamples; ++i) {
        wide[i] = need[i];
        for (int d = -5; d <= 5; ++d) wide[i] = std::max(wide[i], need[(i + d + kSamples) % kSamples]);
    }
    for (int i = 0; i < kSamples; ++i) {
        float sum = 0.f;
        for (int d = -4; d <= 4; ++d) sum += wide[(i + d + kSamples) % kSamples];
        p.height[i] = sum / 9.f;
    }
}

// Un tour complet au moins, dans le sens qui ramene le plus vite la ou est la camera du jeu (`first`), puis suivi de
// cette camera si le joueur la tourne pendant le tour.
inline void aim(Path& p, V3 gamePos, bool first) {
    const float end = std::atan2(gamePos.y - p.head.y, gamePos.x - p.head.x);
    const float d = wrap(end - p.front);
    if (first) p.sweep = d >= 0.f ? d + 2.f * kPi : d - 2.f * kPi;
    else p.sweep += wrap(end - (p.front + p.sweep));
}

inline float skyAngle(const Path& p, float t) { return p.front - 1.9f * kPi + kSkySpin * t; }

inline Pose sky(const Path& p, float t) {
    const float a = skyAngle(p, t);
    Pose o;
    o.pos = p.around(a, kSkyR, kSkyH);
    o.dir = unit(p.around(a + kPi, kSkyLook, 0.f) - o.pos);
    o.fov = 58.f;
    return o;
}

// `skyT` : temps passe dans le ciel au debut de la plongee.
inline Pose dive(const Path& p, float skyT, float t) {
    const float u = std::clamp(t / kDive, 0.f, 1.f), s = smooth(u);
    float a0 = skyAngle(p, skyT);  // apres une longue attente dans le ciel : jamais plus d'un tour a rattraper
    while (a0 > p.front) a0 -= 2.f * kPi;
    // de moins en moins de rotation propre au ciel, pour ne pas changer de vitesse d'un coup
    const float a = mix(a0, p.front, s) + kSkySpin * std::min(t, kDive) * (1.f - u) * (1.f - u) * (1.f - u);
    const float h = mix(kSkyH, kFaceH, s), f = h / kSkyH;
    Pose o;
    o.pos = p.around(a, kFaceD + (kSkyR - kFaceD) * std::pow(f, 1.15f), h);
    const V3 look = mix(p.around(a + kPi, kSkyLook, 0.f), p.head, smooth(u / 0.5f));
    o.dir = unit(look - o.pos);
    const float wave = std::sin(kPi * u);
    o.roll = 0.24f * wave * wave * std::sin(2.f * kPi * u);
    o.fov = mix(58.f, 46.f, s) + 20.f * wave * wave;
    return o;
}

// `game` : la camera du jeu en ce moment ; a la fin du tour les deux sont confondues.
inline Pose tour(const Path& p, const Pose& game, float t) {
    const float u = std::clamp((t - kHold) / (kTour - kHold), 0.f, 1.f), s = u * u * (3.f - 2.f * u);
    const float out = smooth((t - kHold) / kPull), back = smooth((t - (kTour - kBack)) / kBack);
    const float a = p.front + p.sweep * s;
    const V3 g = game.pos - p.head;
    const float gr = std::sqrt(g.x * g.x + g.y * g.y);
    // monter avant de reculer, revenir avant de descendre : on passe au-dessus de ce qui entoure le joueur
    float r = mix(kFaceD, p.radius, std::pow(out, 1.15f));
    float h = mix(kFaceH, p.heightAt(a), std::pow(out, 0.92f));
    r = mix(r, gr, back);
    h = mix(h, g.z, back * back);
    const float away = out * (1.f - back);
    Pose o;
    o.pos = mix(p.around(a, r, h), game.pos, back);
    o.dir = unit(mix(unit(p.head - p.around(a, r, h)), game.dir, back));
    o.roll = (p.sweep > 0.f ? -0.1f : 0.1f) * away + game.roll * back;
    o.fov = mix(mix(46.f, 62.f, out) - 4.f * std::sin(kPi * std::clamp(t / kHold, 0.f, 1.f) * 0.5f) * (1.f - out), game.fov, back);
    return o;
}

}  // namespace intro
