// Boite mystere 3D : sons a l'endroit de la boite et lumiere dans la caisse.
// A inclure dans zombie.cpp (meme espace anonyme) apres boxFlicker : utilise startVoice, g_sfx, g_voices, lidAngle,
// boxBeats, kRattles, kTierLight. Fil principal seulement, une fois par image.
#pragma once
#include "box3d_logic.h"

namespace box3d {

// GRAPHICS::DRAW_LIGHT_WITH_RANGE (vector3, int r, g, b 0..255, float portee en m, float intensite), a redonner a chaque image.
constexpr uint64_t kDrawLightWithRange = 0xF206D80B2D261FB3ull;
constexpr float kLightInZ = 0.5f;       // dans la caisse, juste sous le bord
constexpr float kLightInRange = 4.5f;
constexpr float kLightInPower = 40.f;   // jamais vu en jeu : a regler ici si trop fort ou trop faible
constexpr float kLightGunRange = 3.5f;  // halo de rarete autour de l'arme revelee
constexpr float kLightGunPower = 25.f;
constexpr uint64_t kSoundLate = 700;    // evenement vu plus tard que ca (arrivee en cours de tirage) : pas de son decale

struct Fx {
    bool known = false;
    uint32_t serial = 0;
    bool opened = false, revealed = false, closed = false;
    int ticks = 0;  // a-coups du defilement deja entendus
    V3 at;          // position des sons de la boite
};
inline Fx g_fx;

inline Vector3 fxPos(float x, float y, float z) {
    Vector3 p{};
    p.x = x, p.y = y, p.z = z;
    return p;
}

inline void fxSound(Sfx id, float vol) {
    startVoice(g_sfx[id], vol, true, Entity{}, fxPos(g_fx.at.x, g_fx.at.y, g_fx.at.z));
}

inline void fxLight(const Spot& s, float z, const float* tint, float range, float power) {
    if (power < 0.05f) return;
    auto c = [](float v) { return int(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    vh::invoke<void>(kDrawLightWithRange, fxPos(s.pos.x, s.pos.y, s.pos.z + z), c(tint[0]), c(tint[1]), c(tint[2]), range, power);
}

// Eclaire de face l'arme en 3D : devant la caisse (-Y) et un peu au-dessus. tint nul : blanc froid.
constexpr float kLightFrontRange = 3.f, kLightFrontPower = 18.f;  // jamais vu en jeu : a regler ici
inline void fxGunLight(const Spot& s, float height, const float* tint) {
    const V3 p = toWorld(s, {0, -1.1f, height + 0.5f});
    const auto c = [&](int i) { return int((tint ? 0.55f + 0.45f * tint[i] : i == 0 ? 0.86f : i == 1 ? 0.93f : 1.f) * 255.f); };
    vh::invoke<void>(kDrawLightWithRange, fxPos(p.x, p.y, p.z), c(0), c(1), c(2), kLightFrontRange, kLightFrontPower);
}

// Coupe les sons de la boite encore en cours. Reconnus a leur position : aucun autre son sans entite n'est joue la.
inline void fxStopSounds() {
    for (size_t i = 0; i < g_voices.size();) {
        const Voice& vc = g_voices[i];
        if (g_fx.known && !vc.src.valid() && vc.pos.x == g_fx.at.x && vc.pos.y == g_fx.at.y && vc.pos.z == g_fx.at.z) {
            vc.v->DestroyVoice();
            g_voices.erase(g_voices.begin() + i);
        } else ++i;
    }
}

// Fin de partie, ou boite retiree.
inline void fxReset() {
    fxStopSounds();
    g_fx = Fx{};
}

// `now` : meme horloge que State::phaseAt. `tier` (0..3) n'est lu qu'a partir de la revelation.
inline void fxFrame(const Spot& spot, const State& st, uint64_t now, int tier) {
    if (!spot.set || st.phase == Phase::Closed) return;
    const uint64_t age = now > st.phaseAt ? now - st.phaseAt : 0;
    if (!g_fx.known || g_fx.serial != st.serial) {
        fxReset();
        g_fx.known = true;
        g_fx.serial = st.serial;
        g_fx.at = {spot.pos.x, spot.pos.y, spot.pos.z + kLightInZ};
    }

    // Sons : chaque evenement est marque fait avant d'etre joue, donc jamais deux fois.
    // L'ouverture (paiement) couvre tout le tirage : la musique du joueur, sinon boite_ouverture.wav et ses battements de coeur.
    if (st.phase == Phase::Rolling) {
        if (!g_fx.opened) {
            g_fx.opened = true;
            if (age < kSoundLate) fxSound(S_BOX_OPEN, 1.f);
        }
        // Un a-coup a chaque arme qui change (swapIndex : la suite affichee), des que le couvercle est ouvert.
        const int at = swapIndex(uint32_t(age));
        if (!g_boxMusic && age >= 2350 && at > g_fx.ticks) {  // images sautees : un seul tic
            g_fx.ticks = at;
            fxSound(S_BOX_TICK, 0.25f + 0.45f * float(age) / float(kSpinMs));
        }
    } else if (st.phase == Phase::Offer) {
        g_fx.opened = true;
        if (!g_fx.revealed) {
            g_fx.revealed = true;
            if (age < kSoundLate) fxSound(S_BOX_WEAPON, 1.f);
        }
    } else {
        g_fx.opened = g_fx.revealed = true;
        if (!g_fx.closed) {
            g_fx.closed = true;
            if (age < kSoundLate) fxSound(S_BOX_CLOSE, 1.f);
        }
    }

    // Lumiere : (filet qui vacille, secousses, ouverture, coeur, revelation).
    const bool shown = st.phase != Phase::Rolling;
    const float sp = float(kSpinMs), c = st.phase == Phase::Closing ? float(age) : -1.f;
    const float r = st.phase == Phase::Offer ? float(age) : 5000.f;  // temps depuis la revelation
    const float e = shown ? sp + r + std::max(c, 0.f) : std::min(float(age), sp - 1.f);
    float tint[3] = {0.8f, 0.9f, 1.f};
    float I;
    if (shown) {
        const float k = easeInOut(bclamp(r / 800.f, 0, 1));
        const float* t = kTierLight[std::clamp(tier, 0, 3)];
        I = (1.f + 0.55f * std::exp(-r / 450.f) + 0.05f * std::sin(e * 0.003f)) * boxFlicker(e, 0.015f);
        for (int i = 0; i < 3; ++i) tint[i] += (t[i] - tint[i]) * k;
        // halo autour de l'arme : seulement tant qu'elle est la
        if (c < 0) fxLight(spot, kWeaponZ, tint, kLightGunRange, kLightGunPower * k * I);
    } else if (e < 1300.f) {
        I = (0.32f + 0.1f * std::sin(e * 0.013f)) * boxFlicker(e, 0.25f);
        for (float q : kRattles)
            if (e >= q) I += 0.55f * std::exp(-(e - q) / 160.f);
    } else {
        I = (0.5f + 0.45f * bclamp((lidAngle(e, -1.f) - 0.6f) / 99.4f, 0, 1)) * boxFlicker(e, 0.05f);
        for (float b : boxBeats())
            if (e >= b) I += 0.22f * std::exp(-(e - b) / 150.f);
        I += 0.04f * std::sin(e * 0.0021f);
    }
    if (c >= 0) I *= bclamp(1.f - c / 300.f, 0, 1);  // couvercle retombe : plus de lumiere au sol
    fxLight(spot, kLightInZ, tint, kLightInRange, kLightInPower * I);
}

}  // namespace box3d
