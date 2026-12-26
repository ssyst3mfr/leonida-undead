// Boite mystere 3D : geometrie et animation (couvercle, arme en l'air). C++ pur, teste par tools\box3dgeomtest.cpp.
//
// Format des rotations, etabli en executant hors du jeu la fonction de calcul de SET_ENTITY_ROTATION (build 1.0.2.1,
// 0x1B3AEA0) : RADIANS, repere direct ; ordre 2 = Rz * Rx * Ry. SET_ENTITY_HEADING prend aussi des radians, bornes a
// [-pi, pi]. SET_ENTITY_ROTATION garde la position : poser les coordonnees avec SET_ENTITY_COORDS_NO_OFFSET.
#pragma once
#include <algorithm>
#include <cmath>

#include "box3d_api.h"

namespace box3d {

constexpr float kGeomPi = 3.14159265f;
constexpr int kRotOrder = 2;  // troisieme argument de SET_ENTITY_ROTATION

struct Pose {
    V3 pos;
    V3 rot;  // radians, ordre kRotOrder
};

constexpr float kLidClosedDeg = 0.6f, kLidOpenDeg = 100.f;
constexpr float kWeaponRestZ = 0.30f;     // au fond de la caisse, sous le couvercle ferme
constexpr float kRiseFromMs = 2530.f;     // le couvercle est grand ouvert
constexpr float kSinkMs = 4500.f;         // elle redescend sur la fin de l'offre : le couvercle retombe en 260 ms
constexpr float kWeaponSwayDeg = 18.f;    // simple balancement : un tour complet traverserait le couvercle ouvert

inline float gclamp(float v, float a, float b) { return std::min(std::max(v, a), b); }
inline float gsmooth(float x) { x = gclamp(x, 0, 1); return x * x * (3.f - 2.f * x); }
inline float wrapRad(float a) { return std::remainder(a, 2.f * kGeomPi); }
inline float headingRad(const Spot& s) { return wrapRad(s.heading * (kGeomPi / 180.f)); }
inline float sincePhase(const State& st, uint64_t now) { return now > st.phaseAt ? float(now - st.phaseAt) : 0.f; }

// Repere de la caisse -> monde.
inline V3 toWorld(const Spot& s, V3 l) {
    const float h = headingRad(s), c = std::cos(h), n = std::sin(h);
    return {s.pos.x + l.x * c - l.y * n, s.pos.y + l.x * n + l.y * c, s.pos.z + l.z};
}

inline Pose boxPose(const Spot& s) { return {s.pos, {0, 0, headingRad(s)}}; }

// Le couvercle tourne autour de sa charniere arriere ; un angle negatif autour de X leve l'avant (-Y).
inline Pose lidPose(const Spot& s, float openDeg) {
    const float a = -openDeg * (kGeomPi / 180.f), c = std::cos(a), n = std::sin(a);
    const V3 local{0, kHingeY - (kLidHingeY * c - kLidHingeZ * n), kHingeZ - (kLidHingeY * n + kLidHingeZ * c)};
    return {toWorld(s, local), {a, 0, headingRad(s)}};
}

// Meme courbe que lidAngle(e, c) de la boite a l'ecran, calee sur les sons ; e = ms depuis l'achat, c = depuis la
// fermeture (negatif sinon). Seul ecart : le tremblement entre deux a-coups entre et sort en fondu, sans saut.
inline float lidCurveDeg(float e, float c) {
    if (c >= 0) {
        const float k = gclamp(c / 260.f, 0, 1);
        return kLidClosedDeg + (kLidOpenDeg - kLidClosedDeg) * (1.f - k * k);
    }
    constexpr float rattles[] = {350.f, 700.f, 1050.f};
    constexpr float jerks[3][3] = {{1300.f, 170.f, 22.f}, {1700.f, 210.f, 48.f}, {2150.f, 380.f, 100.f}};
    float a = kLidClosedDeg;
    for (float r : rattles)
        if (e >= r && e < r + 170.f) a = std::max(a, kLidClosedDeg + 2.8f * std::sin(kGeomPi * (e - r) / 170.f));
    float from = kLidClosedDeg, cur = kLidClosedDeg;
    for (const auto& j : jerks) {
        if (e < j[0]) break;
        const float k = 1.f - gclamp((e - j[0]) / j[1], 0, 1);
        cur = from + (j[2] - from) * (1.f - k * k * k);
        from = j[2];
    }
    if (e > 1300.f && e < 2150.f)
        cur += 0.7f * std::sin(e * 0.09f) * gclamp(std::min(e - 1300.f, 2150.f - e) / 60.f, 0, 1);
    const float b = e - 2530.f;
    if (b > 0 && b < 340.f) cur -= 7.f * std::sin(kGeomPi * b / 340.f) * (1.f - b / 340.f);
    return gclamp(std::max(a, cur), kLidClosedDeg, kLidOpenDeg);
}

inline float lidOpenDeg(const State& st, uint64_t now) {
    const float e = sincePhase(st, now);
    switch (st.phase) {
        case Phase::Rolling: return lidCurveDeg(e, -1.f);
        case Phase::Offer: return kLidOpenDeg;
        case Phase::Closing: return lidCurveDeg(0, e);
        default: return kLidClosedDeg;
    }
}

// Hauteur de l'arme au-dessus du sol de la caisse. A cacher hors de Rolling / Offer (et des qu'elle est prise).
inline float weaponHeight(const State& st, uint64_t now) {
    const float e = sincePhase(st, now);
    float up = 0, t = 0;
    if (st.phase == Phase::Rolling) {
        up = gsmooth((e - kRiseFromMs) / (float(kSpinMs) - kRiseFromMs));
    } else if (st.phase == Phase::Offer) {
        up = 1.f - gsmooth((e - (float(kHoldMs) - kSinkMs)) / kSinkMs);
        t = e;
    }
    return kWeaponRestZ + (kWeaponZ - kWeaponRestZ) * up + 0.03f * std::sin(t * 0.0022f) * up;
}

inline V3 weaponPos(const Spot& s, const State& st, uint64_t now) { return toWorld(s, {0, 0, weaponHeight(st, now)}); }

// Cap de l'arme en radians, pret pour SET_ENTITY_HEADING ou rot.z. Le canon suit la longueur de la caisse (X) ;
// modelYaw (radians) corrige un modele dont le canon n'est pas sur X.
inline float weaponHeading(const Spot& s, const State& st, uint64_t now, float modelYaw = 0) {
    float sway = 0;
    if (st.phase == Phase::Offer) {  // le balancement s'eteint avec la descente
        const float e = sincePhase(st, now);
        sway = std::sin(e * 0.0011f) * (1.f - gsmooth((e - (float(kHoldMs) - kSinkMs)) / kSinkMs));
    }
    return wrapRad(headingRad(s) + modelYaw + kWeaponSwayDeg * (kGeomPi / 180.f) * sway);
}

}  // namespace box3d
