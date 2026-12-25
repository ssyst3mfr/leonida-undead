// Test hors du jeu de la synchro de la coop (src\sync.h). build.bat le compile en build\synctest.exe.
// Un parcours (marche, course, virages, arrets) passe par une ligne simulee (retard, irregularite, pertes, rafales), puis :
//   1. ce que le tampon montre est compare au vrai parcours : ne depend d'aucune hypothese sur le jeu ;
//   2. un corps simule le suit. Hypothese prise des essais en jeu de LuzLink (T33, T34) : un corps cree par un mod
//      reste debout tant qu'il n'a pas d'ordre de marche, la vitesse imposee seule ne le fait pas avancer.
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

#include "../src/sync.h"

using namespace sync;
static int g_fail = 0;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; printf("ECHEC ligne %d  ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Line { const char* name; float ping, jitter, loss; int burstEvery, burstMs; };
static const Line kLines[] = {{"reseau local", 1, 1, 0, 0, 0}, {"Radmin VPN", 25, 6, 0.01f, 0, 0}, {"Wi-Fi moyen", 45, 25, 0.03f, 4000, 120},
                              {"mauvaise ligne", 90, 45, 0.10f, 3000, 200}};

// Parcours : 60 s. Segments de vitesse et de direction, avec acceleration limitee.
static std::vector<Pose> route(float top, unsigned seed) {
    std::mt19937 g(seed);
    std::uniform_real_distribution<float> u(0, 1);
    std::vector<Pose> out;
    V3 p{1000, -2000, 30};
    float dir = 0, sp = 0, wantDir = 0, wantSp = top;
    for (uint32_t t = 0; t < 60000; ++t) {
        if (t % 1700 == 0) wantDir += (u(g) - 0.5f) * 4.f, wantSp = u(g) < 0.25f ? 0.f : top * (0.4f + 0.6f * u(g));
        dir += std::clamp(wrap(wantDir - dir), -0.005f, 0.005f);
        sp += std::clamp(wantSp - sp, -0.012f, 0.008f);
        const V3 v{-std::sin(dir) * sp, std::cos(dir) * sp, 0};
        p = p + v * 0.001f;
        out.push_back({t, p, v, wrap(dir)});
    }
    return out;
}

struct Packet { uint32_t arrive; Pose pose; };
static std::vector<Packet> send(const std::vector<Pose>& r, const Line& l, float every, uint32_t frame, unsigned seed) {
    std::mt19937 g(seed);
    std::uniform_real_distribution<float> u(0, 1);
    std::vector<Packet> out;
    double next = 0;
    Pose last;
    for (uint32_t t = 0; t < r.size(); t += frame) {
        if (t < next) continue;
        next = std::max(next + every, double(t) - every);
        Pose s = r[t];
        s.vel = t ? (s.pos - last.pos) * (1000.f / float(t - last.ms)) : V3{};
        last = s;
        if (u(g) < l.loss) continue;
        uint32_t a = t + uint32_t(l.ping + l.jitter * -std::log(1.f - 0.95f * u(g)));
        if (l.burstEvery && int(t % l.burstEvery) < l.burstMs) a = t - t % l.burstEvery + l.burstMs + uint32_t(l.ping);
        out.push_back({a, s});
    }
    std::stable_sort(out.begin(), out.end(), [](const Packet& a, const Packet& b) { return a.arrive < b.arrive; });
    return out;
}

struct Body {  // corps simule
    V3 pos;
    float heading = 0, sp = 0, pace = 0;
    bool task = false;
    V3 goal, push;
    bool pushed = false;
    void tick(float dt, float rate) {
        const V3 d = goal - pos;
        const float n = lenXY(d);
        float want = 0;
        if (task && n > 0.3f) {
            want = (pace <= 1 ? 1.5f * pace : pace <= 2 ? 1.5f + 2.7f * (pace - 1) : 4.2f + 2.6f * (pace - 2)) * rate;
            const float off = wrap(std::atan2(-d.x, d.y) - heading);
            heading = wrap(heading + std::clamp(off, -6.f * dt, 6.f * dt));
        }
        sp += std::clamp(want - sp, -10.f * dt, 7.f * dt);
        const V3 walk{-std::sin(heading) * sp, std::cos(heading) * sp, 0};
        if (pushed && task) pos = pos + push * dt;
        else pos = pos + walk * dt;
        pushed = false;
    }
};

struct Result { float mean = 0, worst = 0, jump = 0; int snaps = 0; float still = 0; };

// Tampon seul : ecart au vrai parcours (au moment montre) et plus grand saut anormal entre deux images.
static Result buffer(const std::vector<Pose>& r, const Line& l, bool old, uint32_t frame) {
    const auto net = send(r, l, old ? 66.f : 33.333f, 16, 7);
    Clock clock;
    Track track;
    Result o;
    size_t k = 0;
    Pose raw;
    uint32_t rawAt = 0;
    V3 last;
    bool has = false;
    int n = 0;
    for (uint32_t t = 0; t < 58000; t += frame) {
        for (; k < net.size() && net[k].arrive <= t; ++k) {
            if (old) { raw = net[k].pose; rawAt = t; continue; }
            Pose s = net[k].pose;
            s.ms = clock.receive(s.ms + 777777u, t);
            track.push(s);
        }
        V3 shown;
        if (old) {
            if (!rawAt) continue;
            shown = raw.pos + raw.vel * std::min(0.35f, float(t - rawAt) / 1000.f);
        } else {
            Pose q;
            if (!track.sample(t, clock.delay(), &q)) continue;
            shown = q.pos;
        }
        if (t > 3000) {
            const float real = lenXY(r[t].vel);
            const float jump = std::max(0.f, len(shown - last) - std::max(real, 1.f) * float(frame) / 1000.f * 1.6f);
            float best = 1e9f;  // ecart a la trajectoire, sans compter le retard
            for (int back = 0; back <= 500; back += 5) best = std::min(best, len(r[size_t(std::max(0, int(t) - back))].pos - shown));
            if (has) o.jump = std::max(o.jump, jump);
            o.mean += best, o.worst = std::max(o.worst, best), ++n;
        }
        last = shown;
        has = true;
    }
    o.mean /= float(n);
    return o;
}

static Result body(const std::vector<Pose>& r, const Line& l, bool old, uint32_t frame) {
    const auto net = send(r, l, old ? 66.f : 33.333f, 16, 11);
    Clock clock;
    Track track;
    Follow follow;
    Body b;
    b.pos = r[0].pos;
    Result o;
    size_t k = 0;
    Pose raw = r[0];
    uint32_t rawAt = 0;
    int n = 0, still = 0, movingFrames = 0;
    for (uint32_t t = 0; t < 58000; t += frame) {
        const float dt = float(frame) / 1000.f;
        for (; k < net.size() && net[k].arrive <= t; ++k) {
            raw = net[k].pose, rawAt = t;
            Pose s = net[k].pose;
            s.ms = clock.receive(s.ms + 777777u, t);
            track.push(s);
        }
        const V3 before = b.pos;
        float rate = 1;
        if (old) {
            const V3 want = raw.pos + raw.vel * std::min(0.35f, float(t - rawAt) / 1000.f), miss = want - b.pos;
            if (lenXY(miss) > 6.f) b.pos = want, ++o.snaps;  // vitesse seule : sans ordre de marche, elle n'agit pas
        } else {
            Pose q;
            if (track.sample(t, clock.delay(), &q)) {
                const Order a = follow.step(q, b.pos, b.heading, t);
                rate = a.rate;
                if (a.snap) b.pos = a.pos, b.heading = a.heading, b.task = false, ++o.snaps;
                if (a.slide) b.pos = a.pos;
                if (a.push && !a.snap) b.push = a.vel, b.pushed = true;
                if (a.go) b.task = true, b.goal = a.goal, b.pace = a.pace;
                if (a.stand) b.task = false;
                if (a.turn) b.heading = a.heading;
            }
        }
        b.tick(dt, rate);
        if (t <= 3000) continue;
        const V3 real = r[size_t(std::max(0, int(t) - int(l.ping) - 100))].pos;
        const float d = len(b.pos - real);
        o.mean += d, o.worst = std::max(o.worst, d), ++n;
        o.jump = std::max(o.jump, len(b.pos - before));
        if (lenXY(r[t].vel) > 1.f) ++movingFrames, still += len(b.pos - before) < 0.05f * dt;
    }
    o.mean /= float(n);
    o.still = 100.f * float(still) / float(std::max(1, movingFrames));
    return o;
}

int main() {
    // --- cas simples
    {
        Track t;
        Pose q;
        CHECK(!t.sample(0, 100, &q), "tampon vide");
        for (uint32_t k : {0u, 66u, 33u, 99u, 66u}) t.push({k, {float(k) * 0.005f, 0, 0}, {5, 0, 0}, 0});  // desordre et doublon
        CHECK(t.sample(150, 100, &q) && std::fabs(q.pos.x - 0.25f) < 0.01f, "au milieu : %.3f", q.pos.x);
        CHECK(t.sample(150, 180, &q) && std::fabs(q.pos.x - 0.25f) < 0.01f, "le retard augmente : ne recule pas, %.3f", q.pos.x);
        t.push({200, {NAN, 0, 0}, {}, 0});
        CHECK(std::isfinite(t.newest().pos.x), "position invalide gardee");
        for (uint32_t h = 160; h < 2000; h += 16) t.sample(h, 60, &q);
        CHECK(len(q.vel) == 0.f && q.pos.x < 1.8f, "plus de nouvelles : doit s'arreter (%.2f)", q.pos.x);
        Track w;  // l'heure fait le tour (49 jours)
        for (uint32_t k = 0; k < 6; ++k) w.push({0xFFFFFFC0u + k * 33u, {float(k), 0, 0}, {30, 0, 0}, 0});
        CHECK(w.sample(0xFFFFFFC0u + 82u + 60u, 60, &q) && std::fabs(q.pos.x - 2.48f) < 0.1f, "debordement de l'heure : %.2f", q.pos.x);
        Track a;
        a.push({0, {}, {}, 3.1f}), a.push({100, {}, {}, -3.1f});
        a.sample(110, 60, &q);
        CHECK(std::fabs(q.heading) > 3.1f, "angle par le plus court : %.2f", q.heading);
        CHECK(reconcile({20, 0, 0}, {}, 0.016f).snap && !reconcile({5, 0, 0}, {}, 0.016f).snap, "paliers");
        for (float v = -600; v < 600; v += 7.3f) CHECK(std::fabs(unpackPos(packPos(1234.5f + v, 1234.5f), 1234.5f) - 1234.5f - v) < 0.011f, "position serree");
        for (float h = -3.14f; h < 3.14f; h += 0.1f) CHECK(std::fabs(wrap(unpackAngle(packAngle(h)) - h)) < 0.001f, "angle serre");
        Follow f;  // immobile et en place : aucun ordre, aucune poussee
        for (uint32_t h = 0; h < 2000; h += 16) {
            const Order o = f.step({h, {1, 2, 3}, {}, 1.f}, {1.1f, 2, 3}, 1.f, h);
            CHECK(!o.go && !o.push && !o.slide && !o.snap && !o.turn, "bouge a l'arret");
        }
    }
    printf("1. Position montree (ecart a la trajectoire, plus grand saut en une image)\n");
    printf("%-16s %-7s | ancien : moyen  max   saut  | nouveau : moyen  max   saut\n", "ligne", "allure");
    const float tops[] = {1.5f, 4.5f, 7.f};
    const char* names[] = {"marche", "course", "sprint"};
    for (const Line& l : kLines)
        for (int i = 0; i < 3; ++i) {
            const auto r = route(tops[i], 3);
            const Result a = buffer(r, l, true, 16), b = buffer(r, l, false, 16);
            printf("%-16s %-7s |         %5.2f %5.2f %5.2f  |          %5.2f %5.2f %5.2f m\n", l.name, names[i], a.mean, a.worst, a.jump, b.mean, b.worst, b.jump);
            CHECK(b.mean <= a.mean + 0.02f && b.jump <= a.jump + 0.02f, "le tampon fait moins bien");
        }
    printf("\n2. Corps simule (fige : part du temps immobile alors que l'original bouge)\n");
    printf("%-16s %-7s fps | ancien : ecart  saut  telep. fige | nouveau : ecart  max  saut  telep. fige\n", "ligne", "allure");
    for (const Line& l : kLines)
        for (int i = 0; i < 3; ++i)
            for (uint32_t frame : {33u, 16u, 7u}) {
                const auto r = route(tops[i], 5);
                const Result a = body(r, l, true, frame), b = body(r, l, false, frame);
                printf("%-16s %-7s %3u |         %5.2f  %5.2f  %4d  %3.0f %% |          %5.2f %5.2f %5.2f  %4d  %3.0f %%\n", l.name, names[i], 1000 / frame,
                       a.mean, a.jump, a.snaps, a.still, b.mean, b.worst, b.jump, b.snaps, b.still);
                CHECK(b.snaps == 0, "%d teleportations", b.snaps);
                CHECK(b.mean < 0.8f && b.still < 10.f, "suit mal : %.2f m, %.0f %%", b.mean, b.still);
            }
    printf(g_fail ? "\n%d ECHEC(S)\n" : "\nTout est bon.\n", g_fail);
    return g_fail != 0;
}
