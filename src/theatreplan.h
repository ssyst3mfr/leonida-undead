// Carte perso (dossier « custom map ») : grande carte a plusieurs etages, convertie depuis Blender. Aucun appel au jeu : teste hors du jeu
// (theatreTest dans tools\box3dgametest.cpp). La mise en place est dans theatre.h.
// Tout vient du .dat de la carte : morceaux, portes, lampes, apparitions, et les cases de 25 cm ou un corps tient debout,
// chacune avec ses 8 voisines : un escalier relie donc deux etages sans rien de special.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "flicker.h"

namespace theatre {

constexpr float kX = 2500.f, kY = 700.f, kZ = 1500.f;  // origine de la scene Blender dans le monde
constexpr float kRadius = 115.f, kStep = 0.25f, kEdge = -60.f;
constexpr int kW = 480, kH = 500;
constexpr float kFar = 1e9f;

struct V { float x = 0, y = 0, z = 0; };
inline float flat(V a, V b) { return std::hypot(a.x - b.x, a.y - b.y); }

struct Part { V at, lo, hi; };
struct Leaf { int id, gate; V hinge, lo, hi; };  // gate : porte achetee d'un coup (un ou plusieurs battants)
struct Lamp { float x, y, z, r, g, b, range; };
struct Glow { uint8_t mode, level; };  // facultatif, a la fin du .dat : clignotement (flicker.h) et force (100 = normale)
struct Spot6 { float x, y, z, heading, hx, hy; };
struct Node { int16_t i, j; float z; int32_t ok; float d; int32_t n[8]; int16_t room, gate; };  // d : cases jusqu'au bord ; room : -1 sous un battant, gate : lequel
struct Gun { int kind; V at; float floor, nx, ny; };  // arme accrochee au mur, et de quel cote on l'achete
static_assert(sizeof(Part) == 36 && sizeof(Leaf) == 44 && sizeof(Lamp) == 28 && sizeof(Node) == 52 && sizeof(Gun) == 28);

constexpr int kGunKinds = 11;    // armes murales connues (kWall, theatre_shop.h)
constexpr size_t kMachineCount = 6;

class Plan {
public:
    std::vector<Part> parts;
    std::vector<Leaf> leaves;
    std::vector<Lamp> lamps;
    std::vector<Glow> glows;  // un par lampe, ou aucun (cartes d'avant)
    std::vector<int32_t> exits;
    std::vector<Spot6> machines;  // boite, Pack a Punch, puis les quatre atouts
    std::vector<Node> nodes;
    std::vector<int32_t> prices;  // une par porte
    std::vector<Gun> guns;
    V start;

    bool ready() const { return !nodes.empty(); }
    bool load(const wchar_t* path) {
        FILE* f = nullptr;
        if (_wfopen_s(&f, path, L"rb") != 0 || !f) return false;
        char magic[4] = {};
        int32_t n[8] = {};
        float s[4] = {};
        bool ok = fread(magic, 1, 4, f) == 4 && !memcmp(magic, "UKN2", 4) && fread(n, 4, 8, f) == 8 && fread(s, 4, 4, f) == 4;
        for (int k = 0; k < 8; ++k) ok = ok && n[k] >= 0 && n[k] < 1000000;  // portes, lampes et armes : facultatives
        ok = ok && n[0] > 0 && n[3] > 0 && n[4] >= int(kMachineCount) && n[5] > 0;
        ok = ok && read(f, parts, n[0]) && read(f, leaves, n[1]) && read(f, lamps, n[2]) && read(f, exits, n[3]) && read(f, machines, n[4]) && read(f, nodes, n[5]) && read(f, prices, n[6]) && read(f, guns, n[7]) && n[6] <= 16;
        if (!ok || fread(magic, 1, 4, f) != 4 || memcmp(magic, "GLOW", 4) || !read(f, glows, n[2])) glows.clear();
        for (Glow& g : glows) if (g.mode >= flicker::MODES) g.mode = flicker::STEADY;
        fclose(f);
        for (size_t k = 0; ok && k < nodes.size(); ++k) {
            const Node& a = nodes[k];
            ok = a.i >= 0 && a.j >= 0 && a.i < kW && a.j < kH && std::isfinite(a.z);
            for (const int32_t m : a.n) ok = ok && m >= -1 && m < n[5];
            ok = ok && a.gate >= -1 && a.gate < n[6];
        }
        // Ces fichiers viennent d'autres joueurs : rien n'est cru sur parole.
        const auto sane = [](V v) { return std::fabs(v.x) < 200.f && std::fabs(v.y) < 200.f && std::fabs(v.z) < 200.f; };  // faux aussi pour nan
        for (const Part& a : parts) ok = ok && sane(a.at) && sane(a.lo) && sane(a.hi);
        for (const Leaf& l : leaves) ok = ok && l.gate >= 0 && l.gate < n[6] && l.id >= 0 && l.id < 100 && sane(l.hinge) && sane(l.lo) && sane(l.hi);
        for (const Lamp& l : lamps) ok = ok && sane({l.x, l.y, l.z}) && l.range > 0.f && l.range < 200.f && sane({l.r - 100.f, l.g - 100.f, l.b - 100.f});
        for (const Spot6& m : machines) ok = ok && sane({m.x, m.y, m.z}) && std::fabs(m.heading) < 1000.f;
        for (const Gun& g : guns) ok = ok && g.kind >= 0 && g.kind < kGunKinds && sane(g.at) && std::fabs(g.floor) < 200.f && std::fabs(g.nx) < 2.f && std::fabs(g.ny) < 2.f;
        for (const int32_t c : prices) ok = ok && c >= 0 && c < 10000000;
        ok = ok && sane({s[0], s[1], s[2]});
        for (const int32_t e : exits) ok = ok && e >= 0 && e < n[5];
        if (!ok) { *this = Plan{}; return false; }
        start = {s[0], s[1], s[2]};
        lockAll();
        first_.assign(size_t(kW * kH) + 1, 0);
        for (const Node& a : nodes) ++first_[cell(a.i, a.j) + 1];
        for (size_t k = 1; k < first_.size(); ++k) first_[k] += first_[k - 1];
        order_.resize(nodes.size());
        std::vector<int32_t> at(first_.begin(), first_.end() - 1);
        for (size_t k = 0; k < nodes.size(); ++k) order_[size_t(at[cell(nodes[k].i, nodes[k].j)]++)] = int32_t(k);
        if (find(start, true, 3.f, 2.f) < 0) { *this = Plan{}; return false; }  // le depart n'est pas sur un sol
        return true;
    }
    // ---- portes verrouillees : on ne passe pas dessous, et rien n'apparait derriere ----
    uint32_t opened() const { return open_; }
    bool isOpen(int gate) const { return open_ >> gate & 1u; }
    void lockAll() { open_ = 0, shut_.assign(nodes.size(), 0), forget(); }
    // `side` : +1 si celui qui ouvre est du cote des x ou y croissants. Les battants s'ouvrent en s'eloignant de lui et restent
    // la : les cases qu'ils occupent alors ne servent plus.
    void unlock(int gate, int side);
    int room(V p) const { const int k = find(p, true); return k < 0 ? -1 : nodes[size_t(k)].room; }
    bool pass(int k) const { const Node& a = nodes[size_t(k)]; return a.ok && (a.gate < 0 || isOpen(a.gate)) && !shut_[size_t(k)]; }
    V at(int k) const { const Node& a = nodes[size_t(k)]; return {kEdge + (a.i + 0.5f) * kStep, kEdge + (a.j + 0.5f) * kStep, a.z}; }

    // Case la plus proche des pieds `p` ; -1 s'il n'y en a pas. `free` : seulement celles ou un corps passe.
    int find(V p, bool free, float reach = 1.6f, float high = 1.3f) const {
        const int i = int(std::floor((p.x - kEdge) / kStep)), j = int(std::floor((p.y - kEdge) / kStep)), r = int(reach / kStep) + 1;
        int best = -1;
        float bd = reach;
        for (int y = std::max(0, j - r); y <= std::min(kH - 1, j + r); ++y)
            for (int x = std::max(0, i - r); x <= std::min(kW - 1, i + r); ++x)
                for (int32_t k = first_[cell(x, y)]; k < first_[cell(x, y) + 1]; ++k) {
                    const Node& a = nodes[size_t(order_[size_t(k)])];
                    const float dz = std::fabs(a.z - p.z);
                    if ((free && !pass(order_[size_t(k)])) || dz > high) continue;
                    const float d = flat(at(order_[size_t(k)]), p) + dz * 0.6f;
                    if (d < bd) bd = d, best = order_[size_t(k)];
                }
        return best;
    }
    // Sol juste sous `z` (un peu au-dessus compte aussi : une marche).
    bool ground(float x, float y, float z, float* out) const {
        const int i = int(std::floor((x - kEdge) / kStep)), j = int(std::floor((y - kEdge) / kStep));
        if (i < 0 || j < 0 || i >= kW || j >= kH || !ready()) return false;
        bool any = false;
        for (int32_t k = first_[cell(i, j)]; k < first_[cell(i, j) + 1]; ++k) {
            const float h = nodes[size_t(order_[size_t(k)])].z;
            if (h > z || z - h > 6.f || (any && h < *out)) continue;
            *out = h, any = true;
        }
        return any;
    }
    // On va tout droit de l'un a l'autre sans quitter le sol. `room` : place gardee de chaque cote, en cases.
    bool line(V a, V b, float room) const {
        int k = find(a, false, 0.6f);
        const int end = find(b, false, 0.6f);
        if (k < 0 || end < 0) return false;
        const V from = at(k), to = at(end);
        const float d = flat(from, to);
        const int n = int(d / 0.1f) + 1;
        for (int s = 1; s <= n && k != end; ++s) {
            const float u = float(s) / float(n);
            const int i = int(std::floor((from.x + (to.x - from.x) * u - kEdge) / kStep)), j = int(std::floor((from.y + (to.y - from.y) * u - kEdge) / kStep));
            const int dx = i - nodes[size_t(k)].i, dy = j - nodes[size_t(k)].j;
            if (!dx && !dy) continue;
            const int w = way(dx, dy);
            if (w < 0 || (k = nodes[size_t(k)].n[w]) < 0 || shut_[size_t(k)] || (nodes[size_t(k)].gate >= 0 && !isOpen(nodes[size_t(k)].gate))) return false;
            if (room > 0.f && k != end && (!nodes[size_t(k)].ok || nodes[size_t(k)].d < room)) return false;
        }
        return k == end;
    }
    bool sees(V a, V b) const { return line(a, b, 0.f); }
    float walk(V from, V to) {
        const int a = find(from, true), b = find(to, true, 3.f, 2.2f);
        if (a < 0 || b < 0) return kFar;
        const uint32_t d = field(b)[size_t(a)];
        return d == kNone ? kFar : float(d) * kStep / 10.f;
    }
    // Prochain point a viser. Faux : aucun chemin.
    bool next(V from, V to, V* out) {
        const int start_ = find(from, true, 2.2f, 1.6f), goal = find(to, true, 3.f, 2.2f);
        if (start_ < 0 || goal < 0) return false;
        const std::vector<uint32_t>& f = field(goal);
        if (f[size_t(start_)] == kNone) return false;
        if (flat(from, to) < 14.f && line(from, to, kRoom)) { *out = to; return true; }
        const V a = at(start_);
        if (flat(from, a) > 0.45f) { *out = a; return true; }  // sorti des cases libres : y revenir d'abord
        int c = start_, best = start_;
        for (int s = 0; s < 48 && c != goal; ++s) {
            c = down(f, c);
            if (s < 4) { best = c; continue; }            // toujours au moins un metre devant
            if (line(a, at(c), kRoom)) best = c;
            else if (s > 12 && best != c && flat(at(best), at(c)) > 1.5f) break;
        }
        *out = best == goal && flat(at(goal), to) < 0.6f ? to : at(best);
        return true;
    }

private:
    static constexpr uint32_t kNone = 0xFFFFFFFFu;
    static constexpr float kRoom = 1.9f;  // couper un angle demande plus de place que suivre le chemin
    std::vector<int32_t> first_, order_;
    struct Field { int goal = -1; uint64_t used = 0; std::vector<uint32_t> d; };
    Field cache_[6];
    uint64_t clock_ = 0;
    uint32_t open_ = 0;
    std::vector<uint8_t> shut_;
    void forget() { for (Field& f : cache_) f.goal = -1; }

    static size_t cell(int i, int j) { return size_t(j * kW + i); }
    static int way(int dx, int dy) {
        static constexpr int8_t k[3][3] = {{6, 3, 7}, {2, -1, 0}, {5, 1, 4}};  // [dy + 1][dx + 1], ordre de nav.cpp
        return dx < -1 || dx > 1 || dy < -1 || dy > 1 ? -1 : k[dy + 1][dx + 1];
    }
    template <class T>
    static bool read(FILE* f, std::vector<T>& v, int32_t n) { v.resize(size_t(n)); return fread(v.data(), sizeof(T), size_t(n), f) == size_t(n); }
    int down(const std::vector<uint32_t>& f, int c) const {
        int best = c;
        for (const int32_t m : nodes[size_t(c)].n) if (m >= 0 && f[size_t(m)] < f[size_t(best)]) best = m;
        return best;
    }
    // Distance a pied de chaque case jusqu'a `goal`, en dixiemes de case ; raser un mur coute un peu plus.
    const std::vector<uint32_t>& field(int goal) {
        ++clock_;
        Field* o = cache_;
        for (Field& f : cache_) {
            if (f.goal == goal) return f.used = clock_, f.d;
            if (f.used < o->used) o = &f;
        }
        o->goal = goal, o->used = clock_;
        o->d.assign(nodes.size(), kNone);
        static std::vector<int32_t> ring[32];
        for (auto& r : ring) r.clear();
        ring[0].push_back(goal), o->d[size_t(goal)] = 0;
        size_t left = 1;
        for (uint32_t t = 0; left; ++t) {
            auto& r = ring[t & 31];
            for (size_t q = 0; q < r.size(); ++q) {
                --left;
                const int c = r[q];
                if (o->d[size_t(c)] != t) continue;
                const Node& a = nodes[size_t(c)];
                for (int e = 0; e < 8; ++e) {
                    const int32_t m = a.n[e];
                    if (m < 0 || !pass(m)) continue;
                    const float room = nodes[size_t(m)].d;
                    const uint32_t w = t + (e < 4 ? 10u : 14u) + (room < 1.9f ? 9u : room < 2.9f ? 3u : 0u);
                    if (w < o->d[size_t(m)]) o->d[size_t(m)] = w, ring[w & 31].push_back(m), ++left;
                }
            }
            r.clear();
        }
        return o->d;
    }
};

// ---- battants ----
// Verrouille, un battant est un mur. Achete, il tourne autour de son axe en s'eloignant de l'acheteur, puis reste ouvert.
struct Door {
    static constexpr float kOpen = 1.5f, kSpeed = 2.6f;  // radians, radians/s
    float angle = 0, goal = 0;

    static bool alongX(const Leaf& l) { return l.hi.x - l.lo.x > l.hi.y - l.lo.y; }
    static float end(const Leaf& l) { const float lo = alongX(l) ? l.lo.x : l.lo.y, hi = alongX(l) ? l.hi.x : l.hi.y; return hi > -lo ? hi : lo; }  // bout libre
    static float turn(const Leaf& l, int side) { return (alongX(l) == (end(l) > 0) ? -1.f : 1.f) * float(side) * kOpen; }
    static V middle(const Leaf& l) { return {l.hinge.x + (l.lo.x + l.hi.x) / 2, l.hinge.y + (l.lo.y + l.hi.y) / 2, l.hinge.z + l.lo.z}; }
    // Distance a plat de `p` au battant ferme ; `side` : son cote (voir Plan::unlock).
    static float gap(const Leaf& l, V p, int* side) {
        const bool x = alongX(l);
        const float a = x ? p.x - l.hinge.x : p.y - l.hinge.y, b = x ? p.y - l.hinge.y : p.x - l.hinge.x;
        const float lo = x ? l.lo.x : l.lo.y, hi = x ? l.hi.x : l.hi.y;
        *side = b >= 0.f ? 1 : -1;
        if (p.z < l.hinge.z + l.lo.z - 1.2f || p.z > l.hinge.z + l.hi.z - 0.5f) return kFar;  // autre etage
        return std::hypot(a < lo ? lo - a : a > hi ? a - hi : 0.f, b);
    }
    // Distance a plat de `p` au battant, la ou il est maintenant.
    static float away(const Leaf& l, float angle_, V p) {
        const float e = end(l), a = (alongX(l) ? 0.f : 1.5707963f) + angle_, dx = std::cos(a) * e, dy = std::sin(a) * e;
        const float u = std::clamp(((p.x - l.hinge.x) * dx + (p.y - l.hinge.y) * dy) / (e * e), 0.f, 1.f);
        return std::hypot(p.x - l.hinge.x - dx * u, p.y - l.hinge.y - dy * u);
    }
    bool step(float dt) {  // vrai si elle a bouge
        const float left = goal - angle;
        if (left == 0.f) return false;
        const float most = kSpeed * std::min(dt, 0.1f) * std::min(1.f, 0.25f + std::fabs(left) * 1.6f);
        angle = std::fabs(left) <= most ? goal : angle + (left > 0 ? most : -most);
        return true;
    }
};

inline void Plan::unlock(int gate, int side) {
    if (gate < 0 || gate >= int(prices.size()) || isOpen(gate)) return;
    open_ |= 1u << gate;
    for (const Leaf& l : leaves) {
        if (l.gate != gate) continue;
        const float turn = Door::turn(l, side);
        for (size_t k = 0; k < nodes.size(); ++k) {
            const V p = at(int(k));
            if (std::fabs(p.z - l.hinge.z - l.lo.z) < 0.9f && std::fabs(p.x - l.hinge.x) < 3.f && std::fabs(p.y - l.hinge.y) < 3.f && Door::away(l, turn, p) < 0.3f) shut_[k] = 1;
        }
    }
    forget();
}

// ---- qui paie une porte, a plusieurs ----
// L'hote decide : la premiere demande gagne, les autres sont remboursees. Un invite paie d'avance, comme a la boite.
constexpr uint8_t kMsgBuy = 16, kMsgDoors = 17;
struct DoorsMsg { uint16_t open = 0, sides = 0; int gate = -1, buyer = -1; };  // sides : bit a 1 = side +1

inline Plan g_plan;
inline bool g_big = false;  // la partie en cours se joue sur une carte perso

}  // namespace theatre
