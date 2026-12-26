// Test hors du jeu de src\box3d_geom.h : charniere, alignement, arme et couvercle, continuite.
#include <cstdio>

#include "../src/box3d_geom.h"
using namespace box3d;

static int g_bad = 0;
#define CHECK(c, ...) do { if (!(c)) { if (++g_bad <= 20) { printf("ECHEC l.%d : ", __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)

static float gap(V3 a, V3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

// La matrice du jeu pour l'ordre 2 : Rz * Rx * Ry, appliquee a un point du modele.
static V3 apply(const Pose& p, V3 v) {
    const float cx = std::cos(p.rot.x), sx = std::sin(p.rot.x), cy = std::cos(p.rot.y), sy = std::sin(p.rot.y);
    const float cz = std::cos(p.rot.z), sz = std::sin(p.rot.z);
    const V3 a{v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy};
    const V3 b{a.x, a.y * cx - a.z * sx, a.y * sx + a.z * cx};
    return {p.pos.x + b.x * cz - b.y * sz, p.pos.y + b.x * sz + b.y * cz, p.pos.z + b.z};
}

int main() {
    // Matrice sortie du vrai code du jeu pour (0.5, 0, 0), ordre 2 : axe Y = (0, 0.8776, 0.4794).
    const V3 y = apply({{}, {0.5f, 0, 0}}, {0, 1, 0});
    CHECK(gap(y, {0, 0.8776f, 0.4794f}) < 1e-3f, "modele de rotation different du jeu");

    float worst = 0;
    for (int h = -360; h <= 360; h += 5)
        for (float a = 0; a <= 100.f; a += 0.5f) {
            const Spot s{{-279.6f, 283.9f, 12.11f}, float(h), true};
            const Pose p = lidPose(s, a);
            for (float x : {-0.85f, 0.f, 0.85f})
                worst = std::max(worst, gap(apply(p, {x, kLidHingeY, kLidHingeZ}), toWorld(s, {x, kHingeY, kHingeZ})));
            CHECK(std::fabs(p.rot.z) <= kGeomPi + 1e-4f, "cap hors bornes");
            const V3 front = apply(p, {0, -0.42f, 0});
            CHECK(front.z >= s.pos.z + 0.542f - 1e-3f, "l'avant s'enfonce, angle %.1f", a);
        }
    CHECK(worst < 1e-3f, "charniere bouge de %.5f m", worst);

    const Spot o{{0, 0, 0}, 0, true};
    CHECK(gap(lidPose(o, 0).pos, {0, 0, 0.542f}) < 1e-4f, "couvercle ferme mal pose");
    CHECK(gap(toWorld({{1, 2, 3}, 90, true}, {0, -1, 0}), {2, 2, 3}) < 1e-5f, "toWorld");
    CHECK(gap(apply(boxPose({{1, 2, 3}, 37, true}), {.3f, -.4f, .5f}), toWorld({{1, 2, 3}, 37, true}, {.3f, -.4f, .5f})) < 1e-5f, "boxPose");

    // Deroulement complet, ms par ms, contre la boite englobante du couvercle.
    State st;
    float lastA = kLidClosedDeg, lastZ = kWeaponRestZ, lastH = 0, maxA = 0, maxZ = 0, clear = 9;
    uint64_t now = 1000;
    for (int ph = 1; ph <= 3; ++ph) {
        st.phase = Phase(ph), st.phaseAt = now;
        const uint32_t len = ph == 1 ? kSpinMs : ph == 2 ? kHoldMs : kCloseMs;
        for (uint32_t i = 0; i <= len; ++i, now += i <= len) {
            const float a = lidOpenDeg(st, now), z = weaponPos(o, st, now).z, h = weaponHeading(o, st, now);
            CHECK(std::fabs(a - lastA) < 0.8f, "saut du couvercle phase %d t=%u : %.2f", ph, i, a - lastA);
            CHECK(std::fabs(z - lastZ) < 0.002f, "saut de l'arme phase %d t=%u : %.4f", ph, i, z - lastZ);
            CHECK(std::fabs(h - lastH) < 0.002f, "saut du cap phase %d t=%u", ph, i);
            lastA = a, lastZ = z, lastH = h, maxA = std::max(maxA, a), maxZ = std::max(maxZ, z);
            if (i % 10) continue;
            // arme : 1.4 m de long, 12 cm d'epaisseur, 24 cm de haut, passee dans le repere du couvercle
            const Pose p = lidPose(o, a);
            const float cx = std::cos(-p.rot.x), sx = std::sin(-p.rot.x);
            for (float u = -0.7f; u <= 0.701f; u += 0.1f)
                for (float v : {-0.06f, 0.06f})
                    for (float w = -0.12f; w <= 0.121f; w += 0.04f) {
                        const float wx = u * std::cos(h) - v * std::sin(h), wy = u * std::sin(h) + v * std::cos(h);
                        const float dy = wy - p.pos.y, dz = z + w - p.pos.z, ly = dy * cx - dz * sx, lz = dy * sx + dz * cx;
                        const float d = std::max({std::fabs(wx) - 0.859f, -0.427f - ly, ly - 0.4345f, -lz, lz - 0.281f});
                        clear = std::min(clear, d);
                        CHECK(d > 0, "arme dans le couvercle phase %d t=%u", ph, i);
                    }
        }
    }
    CHECK(maxA == kLidOpenDeg && std::fabs(lastA - kLidClosedDeg) < 1e-3f, "course du couvercle");
    CHECK(maxZ > kWeaponZ && maxZ < kWeaponZ + 0.04f && std::fabs(lastZ - kWeaponRestZ) < 1e-3f, "course de l'arme");
    st.phase = Phase::Rolling, st.phaseAt = 5000;
    CHECK(lidOpenDeg(st, 100) == kLidClosedDeg, "horloge en retard");
    printf("charniere : ecart max %.3f mm ; marge arme/couvercle %.1f cm ; %s\n", worst * 1000, clear * 100, g_bad ? "ECHEC" : "OK");
    return g_bad != 0;
}
