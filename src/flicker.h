// Neons malades des cartes perso : force d'une lampe a un instant donne. Aucun appel au jeu, teste hors du jeu (box3dgametest.cpp).
// Le mode vient du nom de la lampe dans Blender (FLICKER, DYING, PULSE, SURGE), ecrit a la fin du .dat par le convertisseur.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace flicker {

enum Mode : uint8_t { STEADY, FLICKER, DYING, PULSE, SURGE, MODES };

inline float roll(uint32_t a, uint32_t b) {  // 0..1, toujours le meme pour les memes nombres
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
    return float(h >> 8) / 16777216.f;
}
constexpr uint32_t kCycle = 42000, kBlack = 9000;  // SURGE : une panne par cycle, tout le groupe a la fois

inline float level(uint8_t mode, uint32_t lamp, uint64_t now) {
    const uint32_t t = uint32_t(now % 86400000u);
    const float hum = 0.94f + 0.06f * roll(lamp, t / 90);  // un neon n'est jamais tout a fait stable
    if (mode == FLICKER) {  // allume, avec une crise de 0,4 a 1,3 s toutes les 4 s environ
        const uint32_t w = 3100 + lamp * 377 % 2300, k = t / w, in = t % w, from = uint32_t(roll(lamp, k) * float(w - 1300)), len = 400 + uint32_t(roll(lamp + 500, k) * 900);
        if (in < from || in >= from + len) return hum;
        const float r = roll(lamp + 900, t / 70);
        return r < 0.45f ? 0.04f : r < 0.7f ? 0.35f : 1.f;
    }
    if (mode == DYING) {  // presque eteint, quelques eclats, et de temps en temps il tient une seconde
        const uint32_t w = 2300 + lamp * 211 % 1700, k = t / w, in = t % w;
        const float what = roll(lamp, k);
        if (what > 0.82f && in > 250 && in < 1350) return 0.75f * hum;
        if (what < 0.3f || in > 700) return 0.03f;
        return roll(lamp + 900, t / 70) > 0.62f ? 0.85f : 0.03f;
    }
    if (mode == PULSE) return 0.6f + 0.4f * std::sin(float((t + lamp * 911) % 3800) * 6.2831853f / 3800.f);
    if (mode == SURGE) {  // le secteur saute : begaiement, noir complet, puis les neons repartent un par un
        const uint32_t k = t / kCycle, from = 12000 + uint32_t(roll(77, k) * float(kCycle - 12000 - kBlack)), dark = 1100, back = dark + 2600 + uint32_t(roll(78, k) * 1400) + uint32_t(roll(lamp, 79) * 1500);
        if (t % kCycle < from) return hum;
        const uint32_t in = t % kCycle - from;
        if (in < dark) return roll(80, t / 80) < 0.5f ? 0.08f : 0.9f;
        if (in < back) return 0.f;
        return in < back + 420 ? (roll(lamp + 900, t / 70) < 0.5f ? 0.05f : 0.8f) : hum;
    }
    return 1.f;
}

}  // namespace flicker
