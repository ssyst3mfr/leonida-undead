// Trajectoire de la camera d'introduction (src\intro.h), hors du jeu : continuite, sol, toits, retour exact.
#include <cstdio>

#include "../src/intro.h"

using namespace intro;

int g_bad = 0;
#define CHECK(x) do { if (!(x)) ++g_bad, std::printf("ECHEC ligne %d : %s\n", __LINE__, #x); } while (0)

float between(V3 a, V3 b) { return std::acos(std::clamp(a.x * b.x + a.y * b.y + a.z * b.z, -1.f, 1.f)); }

// Pire valeur, et le moment ou elle arrive (s apres le debut de la plongee).
struct Worst {
    float v = 0.f, at = 0.f;
    void see(float x, float t) {
        if (x > v) v = x, at = t;
    }
};

int main() {
    const float dt = 1.f / 240.f;
    const V3 head{995.26f, -397.96f, 5.75f};
    Worst fast, turn, jerk;
    float low = 1e9f;
    for (int h = 0; h < 12; ++h) {              // cap du joueur
        for (int g = 0; g < 12; ++g) {          // ou est la camera du jeu autour de lui
            for (const float radius : {150.f, 200.f, 275.f}) {
                for (const float skyT : {2.2f, 9.f, 29.f, 33.f, 70.f}) {  // chargement court, long, tres long
                    Path p = start(head, float(h) * kPi / 6.f - kPi, radius);
                    float top[kSamples] = {};
                    top[5] = 48.f, top[6] = 30.f, top[20] = 12.f;  // une grue, un immeuble
                    clear(p, top);
                    Pose game;
                    game.pos = p.around(float(g) * kPi / 6.f, 3.4f, 0.5f);
                    game.dir = unit(head - game.pos);
                    game.fov = 50.f;
                    bool first = true;
                    auto pose = [&](float t) {
                        if (t < skyT) return sky(p, t);
                        t -= skyT;
                        if (t < kDive) return dive(p, skyT, t);
                        aim(p, game.pos, first);
                        first = false;
                        return tour(p, game, t - kDive);
                    };
                    const float end = skyT + kDive + kTour;
                    Pose a = pose(0.f);
                    V3 speed{};
                    for (float t = dt; t <= end + dt; t += dt) {
                        const Pose b = pose(std::min(t, end));
                        CHECK(std::isfinite(length(b.pos)) && std::fabs(length(b.dir) - 1.f) < 1e-3f && b.fov > 30.f && b.fov < 90.f);
                        const V3 v = (b.pos - a.pos) * (1.f / dt);
                        fast.see(length(v), t - skyT);
                        turn.see(between(a.dir, b.dir) / dt * 180.f / kPi, t - skyT);
                        if (t > 2.f * dt) jerk.see(length(v - speed) / dt, t - skyT);  // cassure de vitesse
                        speed = v;
                        low = std::min(low, b.pos.z - head.z);
                        // les angles donnes au jeu redonnent bien la direction
                        CHECK(between(direction(angles(b)), b.dir) < 2e-3f);
                        // au-dessus des toits quand elle est au large
                        const V3 d = b.pos - head;
                        const float flat = std::sqrt(d.x * d.x + d.y * d.y);
                        if (t > skyT + kDive && flat > p.radius * 0.9f) {
                            const int i = int(std::floor(std::atan2(d.y, d.x) / (2.f * kPi) * kSamples + 0.5f) + kSamples) % kSamples;
                            CHECK(d.z > top[i] + 2.f);
                        }
                        a = b;
                    }
                    CHECK(length(a.pos - game.pos) < 0.01f && between(a.dir, game.dir) < 0.01f);
                    CHECK(std::fabs(a.fov - game.fov) < 0.01f && std::fabs(a.roll) < 1e-3f);
                    CHECK(std::fabs(p.sweep) >= 2.f * kPi - 1e-3f && std::fabs(p.sweep) <= 3.f * kPi + 1e-3f);
                    // gros plan : devant le visage, qu'elle regarde
                    const Pose face = dive(p, skyT, kDive);
                    CHECK(std::fabs(length(face.pos - head) - kFaceD) < 0.05f && between(face.dir, unit(head - face.pos)) < 0.01f);
                }
            }
        }
    }
    std::printf("vitesse max %.0f m/s (a %.2f s), rotation max %.0f deg/s (a %.2f s), acceleration max %.0f m/s2 (a %.2f s), "
                "point le plus bas %.2f m par rapport a la tete\n", fast.v, fast.at, turn.v, turn.at, jerk.v, jerk.at, low);
    CHECK(fast.v < 320.f);
    CHECK(turn.v < 260.f);
    CHECK(jerk.v < 1500.f);  // une cassure de vitesse donnerait des dizaines de milliers
    CHECK(low > -0.6f);  // jamais sous le sol (la tete est a environ 1,6 m)
    std::puts(g_bad ? "intro : DES TESTS ONT ECHOUE" : "intro : TOUT EST BON");
    return g_bad != 0;
}
