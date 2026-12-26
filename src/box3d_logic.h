// Boite mystere 3D : regles et deroulement, sans aucun appel au jeu (teste par tools\box3dlogictest.cpp).
#pragma once
#include <cstdint>
#include <vector>

#include "box3d_api.h"

namespace box3d {

// Pourquoi l'achat est refuse (dans l'ordre ou c'est verifie).
enum class Deny : uint8_t { None = 0, NoSpot, TooFar, Busy, Round, Money };

inline bool canBuy(const State& s, int round, int money, float dist, const Spot& spot, Deny* why = nullptr) {
    Deny d = Deny::None;
    if (!spot.set) d = Deny::NoSpot;
    else if (!(dist <= kUseDist)) d = Deny::TooFar;  // ecrit ainsi pour refuser aussi un NaN
    else if (s.phase != Phase::Closed) d = Deny::Busy;
    else if (round < s.nextRound) d = Deny::Round;
    else if (money < kPrice) d = Deny::Money;
    if (why) *why = d;
    return d == Deny::None;
}

// Sans effet si un tirage est deja en cours. L'argent est retire par l'appelant.
inline void buy(State& s, uint8_t buyer, uint8_t pick, uint32_t seed, int round, uint64_t now) {
    if (s.phase != Phase::Closed) return;
    s.phase = Phase::Rolling;
    s.buyer = buyer;
    s.pick = pick;
    s.taken = 0;
    s.seed = seed;
    ++s.serial;
    s.nextRound = round + kEveryRounds;
    s.phaseAt = now;
}

inline bool canTake(const State& s, uint8_t who, float dist) {
    return s.phase == Phase::Offer && !s.taken && who == s.buyer && dist <= kUseDist;
}

// L'appelant a verifie canTake.
inline void take(State& s, uint64_t now) {
    if (s.phase != Phase::Offer) return;
    s.taken = 1;
    s.phase = Phase::Closing;
    s.phaseAt = now;
}

inline uint32_t phaseMs(Phase p) {
    switch (p) {
        case Phase::Rolling: return kSpinMs;
        case Phase::Offer: return kHoldMs;
        case Phase::Closing: return kCloseMs;
        default: return 0;
    }
}

// Temps passe dans la phase ; 0 si l'horloge a recule.
inline uint64_t elapsedMs(const State& s, uint64_t now) { return now > s.phaseAt ? now - s.phaseAt : 0; }

// A appeler a chaque image. Une seule transition par appel, pour que l'appelant joue chaque son et chaque effet ;
// apres un gros saut d'horloge, le retard se rattrape aux appels suivants.
inline bool tick(State& s, uint64_t now) {
    if (s.phase == Phase::Closed) return false;
    const uint32_t len = phaseMs(s.phase);
    if (elapsedMs(s, now) < len) return false;
    s.phaseAt += len;
    if (s.phase == Phase::Rolling) s.phase = Phase::Offer;
    else if (s.phase == Phase::Offer) s.phase = Phase::Closing;
    else {
        s.phase = Phase::Closed;
        s.taken = 0;
    }
    return true;
}

// L'acheteur est parti : la boite se referme, l'arme est perdue.
inline void abortBuyer(State& s, uint8_t slot, uint64_t now) {
    if (s.buyer != slot || (s.phase != Phase::Rolling && s.phase != Phase::Offer)) return;
    s.phase = Phase::Closing;
    s.taken = 0;
    s.phaseAt = now;
}

namespace detail {

// k^2.4 = racine cinquieme de k^12. Seulement + * / : le resultat est le meme sur tous les processeurs, alors que
// std::pow peut differer d'un PC a l'autre et decaler le defilement entre joueurs.
inline double pow24(double k) {
    if (k <= 0) return 0;
    const double k2 = k * k, k4 = k2 * k2, a = k4 * k4 * k4;
    double x = 1;
    for (int i = 0; i < 80; ++i) x -= (x - a / (x * x * x * x)) / 5;
    return x;
}

// Instants (ms) ou l'arme montree change ; le dernier est celui de l'arme gagnee.
inline const std::vector<uint32_t>& swapTimes() {
    static const std::vector<uint32_t> times = [] {
        std::vector<uint32_t> v;
        uint32_t t = 0;
        for (;;) {
            v.push_back(t);
            const uint32_t gap = uint32_t(70.0 + 470.0 * pow24(double(t) / kSpinMs));
            if (t + gap >= kSpinMs) return v;
            t += gap;
        }
    }();
    return times;
}

inline uint32_t mix(uint32_t x) {  // finaliseur murmur3
    x ^= x >> 16; x *= 0x85EBCA6Bu;
    x ^= x >> 13; x *= 0xC2B2AE35u;
    return x ^ (x >> 16);
}

}  // namespace detail

// Numero du changement d'arme en cours : un "tic" sonore chaque fois qu'il augmente.
inline int swapIndex(uint32_t elapsed) {
    const auto& t = detail::swapTimes();
    int i = 0;
    while (i + 1 < int(t.size()) && t[size_t(i) + 1] <= elapsed) ++i;
    return i;
}

// Modele montre `elapsed` ms apres l'achat. Meme graine = meme suite chez tous les joueurs ; hors de Rolling,
// c'est l'arme gagnee. Jamais deux fois le meme d'affilee, y compris juste avant l'arme gagnee.
inline int shownModel(const State& s, uint32_t elapsed, int models, int pickModel) {
    if (s.phase != Phase::Rolling || models < 2) return pickModel;
    const int last = int(detail::swapTimes().size()) - 1, at = swapIndex(elapsed);
    if (at >= last) return pickModel;
    if (models == 2) return (last - at) % 2 ? 1 - pickModel : pickModel;
    int cur = -1;
    for (int i = 0; i <= at; ++i) {
        const int ban = i == last - 1 ? pickModel : -1;
        uint32_t h = detail::mix(s.seed + uint32_t(i) * 0x9E3779B9u);
        int m = int(h % uint32_t(models));
        while (m == cur || m == ban) m = (m + 1) % models;
        cur = m;
    }
    return cur;
}

// Tirage pondere : r est un nombre au hasard sur 32 bits. Un poids nul ou negatif n'est jamais tire.
inline uint8_t drawPick(uint32_t r, const float* weights, int n) {
    double total = 0;
    for (int i = 0; i < n; ++i) if (weights[i] > 0) total += weights[i];
    double x = double(r) / 4294967296.0 * total;
    int lastOk = 0;
    for (int i = 0; i < n; ++i) {
        if (!(weights[i] > 0)) continue;
        lastOk = i;
        if (x < weights[i]) return uint8_t(i);
        x -= weights[i];
    }
    return uint8_t(lastOk);
}

}  // namespace box3d
