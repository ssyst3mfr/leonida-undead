// Cartes construites par le mod : le plan, ses morceaux et les chemins des zombies. Aucun appel au jeu : teste hors du jeu
// (skyTest dans tools\box3dgametest.cpp). La mise en place est dans skymap.h.
//
// Une carte = un dessin. '#' : plein ; tout le reste est ouvert. 'P' : depart des joueurs ; 'Z' : apparition des zombies.
// Le mod en tire les murs, le sol, le plafond, les lampes et la grille des chemins : pour une autre carte, changer le dessin.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <string>
#include <vector>

namespace sky {

struct P2 { float x = 0, y = 0; };
inline float gap(P2 a, P2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

constexpr const char* kName = "Test Room";                       // nom anglais, comme les autres zones
constexpr const char* kZoneName = "Test Room / Salle de test";
constexpr float kX = 2500.f, kY = -400.f, kFloor = 1500.f;       // dans le ciel, au large : rien a charger autour
constexpr float kCell = 4.f, kHigh = 3.6f, kRadius = 44.f;
constexpr float kSlabX = 22.f, kSlabY = 18.f, kSlabT = 0.3f;     // tools\carte3d\1_pieces.py
constexpr const char* kPlan[] = {
    "Z.....###.....Z",
    "##.##.###.##.##",
    "##.##.###.##.##",
    "...#.......#...",
    "...#.......#...",
    ".......P.......",
    "...#.......#...",
    "##.#.......#.##",
    "##.####.####.##",
    "##.####.####.##",
    "Z.............Z",
};
constexpr int kRows = int(sizeof(kPlan) / sizeof(*kPlan)), kCols = 15;
constexpr int kPR = 5, kPC = 7;                                  // case 'P' : l'origine (kX, kY)

inline bool open(int r, int c) { return r >= 0 && c >= 0 && r < kRows && c < kCols && kPlan[r][c] != '#'; }
inline P2 center(int r, int c) { return {kX + float(c - kPC) * kCell, kY + float(kPR - r) * kCell}; }
constexpr float kLeft = kX - (kPC + 0.5f) * kCell, kTop = kY + (kPR + 0.5f) * kCell;  // coin nord-ouest
inline bool inside(P2 p, float more = 0.f) {
    return p.x > kLeft - more && p.x < kLeft + kCols * kCell + more && p.y < kTop + more && p.y > kTop - kRows * kCell - more;
}
inline std::vector<P2> cells(char what) {
    std::vector<P2> v;
    for (int r = 0; r < kRows; ++r)
        for (int c = 0; c < kCols; ++c)
            if (kPlan[r][c] == what) v.push_back(center(r, c));
    return v;
}

// Machines contre les murs de la salle : place, cap en degres (l'avant est -Y), demi-tailles vues de face.
enum { M_BOX, M_PUNCH, M_JUGG, M_SPEED, M_TAP, M_REVIVE, M_COUNT };
struct Machine { float x, y, heading, hx, hy; };
constexpr Machine kMachines[M_COUNT] = {
    {kX + 0.f, kY + 9.40f, 0.f, 0.90f, 0.45f},     // boite mystere : mur du fond, entre les deux couloirs
    {kX - 8.f, kY - 9.20f, 180.f, 0.90f, 0.65f},   // Pack a Punch
    {kX - 13.45f, kY + 6.f, 90.f, 0.40f, 0.40f},
    {kX - 13.32f, kY - 6.f, 90.f, 0.60f, 0.52f},
    {kX + 13.47f, kY + 6.f, 270.f, 0.60f, 0.38f},
    {kX + 13.36f, kY - 6.f, 270.f, 0.57f, 0.47f},
};

// ---- morceaux ----
// Les trois premiers font le batiment ; les autres sont du decor : s'il en manque un, la partie se joue quand meme.
enum Kind { SLAB, WALL4, WALL12, PIPE, FRAME, PILLAR, CRATES, LAMP, BENCH, KINDS };
struct Piece { Kind kind; float x, y, z, heading; };  // cap en degres
struct Decor { Kind kind; float x, y, heading; };
constexpr Decor kDecor[] = {
    // encadrements des passages
    {FRAME, kX - 8.f, kY + 10.f, 0.f}, {FRAME, kX + 8.f, kY + 10.f, 0.f}, {FRAME, kX, kY - 10.f, 0.f},
    {FRAME, kX - 14.f, kY, 90.f}, {FRAME, kX + 14.f, kY, 90.f},
    {FRAME, kX - 20.f, kY + 10.f, 0.f}, {FRAME, kX + 20.f, kY + 10.f, 0.f},
    {FRAME, kX - 20.f, kY - 6.f, 0.f}, {FRAME, kX + 20.f, kY - 6.f, 0.f},
    // piliers de la grande salle
    {PILLAR, kX - 5.f, kY + 4.5f, 0.f}, {PILLAR, kX + 5.f, kY + 4.5f, 0.f},
    {PILLAR, kX - 5.f, kY - 4.5f, 0.f}, {PILLAR, kX + 5.f, kY - 4.5f, 0.f},
    // reserves de l'ouest et de l'est
    {CRATES, kX - 28.4f, kY + 9.2f, 0.f}, {CRATES, kX - 28.4f, kY - 5.2f, 180.f}, {CRATES, kX - 24.f, kY + 2.f, 90.f},
    {CRATES, kX + 28.4f, kY + 9.2f, 180.f}, {CRATES, kX + 29.2f, kY - 4.6f, 90.f},
    {BENCH, kX + 8.f, kY - 9.6f, 180.f}, {BENCH, kX + 25.f, kY - 5.6f, 180.f},
    {BENCH, kX - 12.f, kY - 21.6f, 180.f}, {BENCH, kX + 12.f, kY - 21.6f, 180.f},
    // tuyaux en haut des murs : l'avant (-Y) du morceau touche le mur
    {PIPE, kX - 18.f, kY - 21.88f, 0.f}, {PIPE, kX - 6.f, kY - 21.88f, 0.f}, {PIPE, kX + 6.f, kY - 21.88f, 0.f}, {PIPE, kX + 18.f, kY - 21.88f, 0.f},
    {PIPE, kX - 20.f, kY + 21.88f, 180.f}, {PIPE, kX + 20.f, kY + 21.88f, 180.f},
    {PIPE, kX - 29.88f, kY + 2.f, 270.f}, {PIPE, kX + 29.88f, kY + 2.f, 90.f},
};
struct Block { float x, y, hx, hy; };  // ce qui barre le passage, dans les axes du monde
inline Block turned(float x, float y, float heading, float hx, float hy) {
    return std::fabs(std::fmod(heading, 180.f)) > 45.f ? Block{x, y, hy, hx} : Block{x, y, hx, hy};
}
inline const std::vector<Block>& blocks() {
    static const std::vector<Block> all = [] {
        std::vector<Block> v;
        for (const Machine& m : kMachines) v.push_back(turned(m.x, m.y, m.heading, m.hx, m.hy));
        for (const Decor& d : kDecor) {
            const bool side = std::fabs(std::fmod(d.heading, 180.f)) > 45.f;
            if (d.kind == PILLAR) v.push_back({d.x, d.y, 0.3f, 0.3f});
            if (d.kind == CRATES) v.push_back(turned(d.x, d.y, d.heading, 1.f, 0.5f));
            if (d.kind == BENCH) v.push_back(turned(d.x, d.y, d.heading, 0.9f, 0.22f));
            if (d.kind == FRAME)
                for (const float s : {-1.85f, 1.85f}) v.push_back(turned(d.x + (side ? 0.f : s), d.y + (side ? s : 0.f), d.heading, 0.15f, 0.19f));
        }
        return v;
    }();
    return all;
}
inline std::vector<P2> lamps() {  // une case sur deux, en quinconce
    std::vector<P2> v;
    for (int r = 0; r < kRows; ++r)
        for (int c = 0; c < kCols; ++c)
            if (open(r, c) && (r + c) % 2 == 0) v.push_back(center(r, c));
    return v;
}
inline std::vector<Piece> pieces() {
    std::vector<Piece> v;
    const int nx = int(std::ceil(kCols * kCell / kSlabX - 0.001f)), ny = int(std::ceil(kRows * kCell / kSlabY - 0.001f));
    const float mx = kLeft + kCols * kCell / 2, my = kTop - kRows * kCell / 2;
    for (int i = 0; i < nx; ++i)
        for (int j = 0; j < ny; ++j)
            for (const float z : {kFloor, kFloor + kHigh + kSlabT})  // le sol, puis le plafond : la meme dalle
                v.push_back({SLAB, mx + (float(i) - float(nx - 1) / 2) * kSlabX, my + (float(j) - float(ny - 1) / 2) * kSlabY, z, 0.f});
    const auto run = [&](float x, float y, bool along, int n) {  // n cases de mur a partir de (x, y)
        while (n > 0) {
            const int k = n >= 3 ? 3 : 1;
            const float mid = float(k) * kCell / 2;
            v.push_back({k == 3 ? WALL12 : WALL4, along ? x + mid : x, along ? y : y - mid, kFloor, along ? 0.f : 90.f});
            (along ? x : y) += along ? float(k) * kCell : -float(k) * kCell;
            n -= k;
        }
    };
    for (int r = 0; r <= kRows; ++r)  // murs est-ouest : entre une case ouverte et une case pleine
        for (int c = 0, n = 0; c <= kCols; ++c) {
            if (c < kCols && open(r - 1, c) != open(r, c)) { ++n; continue; }
            run(kLeft + float(c - n) * kCell, kTop - float(r) * kCell, true, n);
            n = 0;
        }
    for (int c = 0; c <= kCols; ++c)
        for (int r = 0, n = 0; r <= kRows; ++r) {
            if (r < kRows && open(r, c - 1) != open(r, c)) { ++n; continue; }
            run(kLeft + float(c) * kCell, kTop - float(r - n) * kCell, false, n);
            n = 0;
        }
    for (const Decor& d : kDecor) v.push_back({d.kind, d.x, d.y, kFloor, d.heading});
    for (const P2& l : lamps()) v.push_back({LAMP, l.x, l.y, kFloor + kHigh, 0.f});
    return v;
}

// ---- chemins ----
// Le jeu ne connait pas ce batiment : une grille de 50 cm dit ou l'on passe. Pour une proie, la distance A PIED de chaque
// case jusqu'a elle est calculee une fois (gardee tant qu'elle ne change pas de case) ; un zombie descend cette distance et
// vise le point le plus loin qu'il peut rejoindre en ligne droite.
class Grid {
public:
    static constexpr int kPer = 8;  // cases par carre du plan
    static constexpr float kStep = kCell / kPer, kBody = 0.75f;  // place d'un corps
    static constexpr int kW = kCols * kPer, kH = kRows * kPer;

    Grid() : solid_(size_t(kW * kH)), tight_(size_t(kW * kH)) {
        for (int j = 0; j < kH; ++j)
            for (int i = 0; i < kW; ++i) {
                const P2 p = mid(i, j);
                solid_[at(i, j)] = full(p, 0.f);
                bool t = false;
                for (int k = 0; k < 48 && !t; ++k) {  // 16 directions, 3 distances : un angle ne passe pas entre deux
                    const float a = float(k % 16) * 0.3927f, l = kBody * float(k / 16 + 1) / 3.f;
                    t = full({p.x + l * std::cos(a), p.y + l * std::sin(a)}, 0.f);
                }
                tight_[at(i, j)] = t || full(p, kBody - 0.1f);
            }
    }
    // Rien de plein entre les deux : ils se voient, ils peuvent se battre.
    bool sees(P2 a, P2 b) const { return line(solid_, a, b, 0.f); }

    // Prochain point a viser pour aller de `from` a `to`. Faux : aucun chemin.
    bool next(P2 from, P2 to, P2* out) {
        const int start = freeNear(from), goal = freeNear(to);
        if (start < 0 || goal < 0) return false;
        const std::vector<float>& f = field(goal);
        if (f[size_t(start)] >= kFar) return false;
        if (line(tight_, from, to, 0.8f)) { *out = to; return true; }
        int c = start;
        P2 best = mid(c % kW, c / kW);
        bool any = false;
        for (int n = 0; n < 400 && c != goal; ++n) {
            c = down(f, c);
            const P2 p = mid(c % kW, c / kW);
            if (!line(tight_, from, p, 0.8f)) {
                if (any) break;
                continue;
            }
            best = p, any = true;
        }
        // Proie collee a un mur : la derniere case libre est a cote d'elle, le corps finit tout droit s'il passe.
        *out = c == goal && (passes(from, to) || gap(from, best) < 0.3f) ? to : best;
        return true;
    }
    float walk(P2 from, P2 to) {  // longueur du chemin ; kFar s'il n'y en a pas
        const int a = freeNear(from), b = freeNear(to);
        return a < 0 || b < 0 ? kFar : field(b)[size_t(a)];
    }
    static bool full(P2 p, float grow) {  // dans un mur, une machine ou un meuble (elargis de grow)
        const int c = int(std::floor((p.x - kLeft) / kCell)), r = int(std::floor((kTop - p.y) / kCell));
        if (!open(r, c)) return true;
        for (const Block& b : blocks())
            if (std::fabs(p.x - b.x) < b.hx + grow && std::fabs(p.y - b.y) < b.hy + grow) return true;
        return false;
    }
    static constexpr float kFar = 1e9f;

private:
    std::vector<uint8_t> solid_, tight_;
    struct Field { int goal = -1; uint64_t used = 0; std::vector<float> d; };
    Field cache_[6];
    uint64_t clock_ = 0;

    static size_t at(int i, int j) { return size_t(j * kW + i); }
    static P2 mid(int i, int j) { return {kLeft + (float(i) + 0.5f) * kStep, kTop - (float(j) + 0.5f) * kStep}; }
    static bool cell(P2 p, int* i, int* j) {
        *i = int(std::floor((p.x - kLeft) / kStep)), *j = int(std::floor((kTop - p.y) / kStep));
        return *i >= 0 && *j >= 0 && *i < kW && *j < kH;
    }
    static constexpr float kHalf = 0.3f;  // demi-largeur d'un corps
    static bool touches(P2 p, float half = kHalf + 0.06f) {  // un peu large : la ligne n'est lue que tous les 10 cm
        for (int k = 0; k < 8; ++k)
            if (full({p.x + half * std::cos(float(k) * 0.7854f), p.y + half * std::sin(float(k) * 0.7854f)}, 0.f)) return true;
        return full(p, 0.f);
    }
    static bool passes(P2 a, P2 b) {
        const int n = int(gap(a, b) / 0.1f) + 1;
        for (int k = 1; k <= n; ++k)
            if (touches({a.x + (b.x - a.x) * float(k) / float(n), a.y + (b.y - a.y) * float(k) / float(n)})) return false;
        return true;
    }
    // `skip` : debut de la ligne verifie au plus juste, sans la marge (un corps colle au mur est dedans).
    static bool line(const std::vector<uint8_t>& g, P2 a, P2 b, float skip) {
        const float d = gap(a, b);
        const int n = int(d / 0.1f) + 1;
        // Deja contre un mur : il doit pouvoir en sortir, donc pas plus de marge qu'il n'en a.
        const float half = skip <= 0.f ? 0.f : !touches(a) ? kHalf + 0.06f : !touches(a, kHalf) ? kHalf : 0.f;
        for (int k = 0; k <= n; ++k) {
            const float s = float(k) / float(n);
            if (skip > 0.f && s * d < skip) {
                const P2 p{a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s};
                if (half > 0.f ? touches(p, half) : full(p, 0.f)) return false;
                continue;
            }
            int i, j;
            if (!cell({a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s}, &i, &j) || g[at(i, j)]) return false;
        }
        return true;
    }
    int freeNear(P2 p) const {  // case libre la plus proche, a 2 m au plus
        int i, j, best = -1;
        cell(p, &i, &j);
        float bd = 2.f;
        for (int y = j - 4; y <= j + 4; ++y)
            for (int x = i - 4; x <= i + 4; ++x) {
                if (x < 0 || y < 0 || x >= kW || y >= kH || tight_[at(x, y)]) continue;
                const float d = gap(mid(x, y), p);
                if (d < bd) bd = d, best = int(at(x, y));
            }
        return best;
    }
    template <class F>
    void around(int c, F f) const {  // 8 voisins libres, sans couper les coins
        const int i = c % kW, j = c / kW;
        const auto ok = [&](int x, int y) { return x >= 0 && y >= 0 && x < kW && y < kH && !tight_[at(x, y)]; };
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
                if ((x || y) && ok(i + x, j + y) && ok(i + x, j) && ok(i, j + y)) f(int(at(i + x, j + y)), x && y ? kStep * 1.41421f : kStep);
    }
    int down(const std::vector<float>& f, int c) const {
        int best = c;
        around(c, [&](int n, float) { if (f[size_t(n)] < f[size_t(best)]) best = n; });
        return best;
    }
    const std::vector<float>& field(int goal) {
        ++clock_;
        Field* o = cache_;
        for (Field& f : cache_) {
            if (f.goal == goal) return f.used = clock_, f.d;
            if (f.used < o->used) o = &f;
        }
        o->goal = goal, o->used = clock_;
        o->d.assign(size_t(kW * kH), kFar);
        using Item = std::pair<float, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;
        q.push({0.f, goal});
        o->d[size_t(goal)] = 0.f;
        while (!q.empty()) {
            const Item it = q.top();
            q.pop();
            if (it.first > o->d[size_t(it.second)]) continue;
            around(it.second, [&](int n, float w) {
                const float d = it.first + w;
                if (d < o->d[size_t(n)]) o->d[size_t(n)] = d, q.push({d, n});
            });
        }
        return o->d;
    }
};

}  // namespace sky
