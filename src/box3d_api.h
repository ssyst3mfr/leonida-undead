// Boite mystere 3D : contrat commun. Aucune dependance au jeu ici (inclus aussi par les tests hors jeu).
#pragma once
#include <cstdint>

namespace box3d {

struct V3 { float x = 0, y = 0, z = 0; };

// Emplacement pose au sol. heading en degres ; l'avant de la boite (les "?") regarde vers -Y local.
struct Spot { V3 pos; float heading = 0; bool set = false; };

// Une seule boite par zone, un seul tirage a la fois.
enum class Phase : uint8_t { Closed = 0, Rolling = 1, Offer = 2, Closing = 3 };

// Etat complet, identique chez tous les joueurs (l'hote fait foi).
struct State {
    Phase phase = Phase::Closed;
    uint8_t buyer = 0;       // place du joueur qui a paye
    uint8_t pick = 0;        // index dans kBox
    uint8_t taken = 0;       // 1 = arme prise (Closing sans arme en l'air)
    uint32_t seed = 0;       // graine du defilement des armes (meme suite partout)
    uint32_t serial = 0;     // numero du tirage, +1 a chaque achat
    int nextRound = 0;       // premiere manche ou la boite peut resservir
    uint64_t phaseAt = 0;    // horloge locale (ms) du debut de phase
};

constexpr int kPrice = 1500;
constexpr uint32_t kSpinMs = 6200, kHoldMs = 12000, kCloseMs = 950;
constexpr int kEveryRounds = 5;
constexpr float kUseDist = 2.2f;

// Geometrie du modele, en metres, repere local de la caisse.
constexpr float kHingeY = 0.418f, kHingeZ = 0.612f;       // charniere dans la caisse
constexpr float kLidHingeY = 0.418f, kLidHingeZ = 0.07f;  // la meme, dans le couvercle
constexpr float kWeaponZ = 1.15f;                         // hauteur finale de l'arme

}  // namespace box3d
