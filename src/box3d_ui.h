// Boite mystere 3D : emplacements par zone, repere sur la carte, invite a l'ecran, ligne du menu F4.
// Inclus dans zombie.cpp, au niveau global, juste avant mainFiber() : se sert de ses aides (T, fmt, money, ui::, dmg::...).
#pragma once
#include "box3d_api.h"

namespace box3d {

// ---- emplacements ----
// at(x, y, z, cap) : les quatre nombres tels que les donne le menu F4 > PARAMETRES > COPIER MA POSITION (cap en radians).
// On se tient a la place de la boite, le regard vers la ou les « ? » doivent etre : l'avant du modele est -Y, d'ou le demi-tour.
inline Spot at(float x, float y, float z, float rad) {
    Spot s;
    s.pos = {x, y, z};
    s.heading = std::fmod(rad * 57.29578f + 180.f + 720.f, 360.f);
    s.set = true;
    return s;
}

inline Spot inRoom(int machine) {  // carte construite par le mod : places du plan
    const sky::Machine& m = sky::kMachines[machine];
    Spot s;
    s.pos = {m.x, m.y, sky::kFloor};
    s.heading = m.heading;
    s.set = true;
    return s;
}

inline Spot inTheatre(int machine) {  // carte perso en cours : places de son .dat
    const theatre::Spot6& m = theatre::g_plan.machines[size_t(machine)];
    Spot s;
    s.pos = {theatre::kX + m.x, theatre::kY + m.y, theatre::kZ + m.z};
    s.heading = m.heading;
    s.set = true;
    return s;
}

struct ZoneSpot {
    const char* zone;  // nom dans zones.txt ; seule la partie anglaise (avant « / ») compte
    Spot spot;
};
// Une par zone, relevees en jeu par Theo le 26/12/2026.
// `{}` = pas encore placee : la zone garde la boite du menu, a l'ecran.
const ZoneSpot kSpots[] = {
    {"Prison", at(-2768.28f, -2833.09f, 12.04f, 2.4f)},
    {"Junkyard", at(-8042.65f, 4265.52f, 28.67f, 0.3f)},
    {"Port Area", at(984.58f, -398.15f, 5.10f, 5.7f)},
    {"Zoo", at(296.15f, 499.89f, 4.29f, 2.2f)},
    {sky::kName, inRoom(sky::M_BOX)},
};

// Emplacement de la zone, ou nullptr si elle n'en a pas (zone ajoutee par le joueur, coordonnees pas encore donnees).
const Spot* spotFor(const std::string& zone) {
    static Spot custom;
    if (theatre::g_big) return custom = inTheatre(sky::M_BOX), &custom;
    const std::string n = zone.substr(0, zone.find(" / "));
    for (const ZoneSpot& z : kSpots)
        if (z.spot.set && _stricmp(n.c_str(), z.zone) == 0) return &z.spot;
    return nullptr;
}

float distTo(const Spot& s, Vector3 p) { return std::sqrt((p.x - s.pos.x) * (p.x - s.pos.x) + (p.y - s.pos.y) * (p.y - s.pos.y) + (p.z - s.pos.z) * (p.z - s.pos.z)); }

// ---- touche ----
// E au clavier. A la manette : croix droite (pas A : VODKA l'envoie aussi pour Entree et Maj).
bool isUseKey(DWORD k) { return k == 'E' || k == VK_GAMEPAD_DPAD_RIGHT; }

// ---- repere sur la carte ----
int g_blip = 0;

void removeBoxBlip() { removeBlip(g_blip); }

void addBlip(int& blip, const Spot& s, const char* what) {
    if (blip) return;
    // Le premier style que le jeu accepte ; le dernier est celui des zombies, deja vu en jeu.
    static const char* kStyle[] = {"blip_style_objective", "blip_style_contact", "blip_style_heat_vehicle"};
    const Vector3 at{s.pos.x, s.pos.y, s.pos.z};
    for (const char* name : kStyle) {
        const int b = vh::invoke<int>(id::BLIP_ADD_FOR_COORDS, joaat(name), at);
        if (b == 0 || b == -1 || !vh::invoke<bool>(id::DOES_BLIP_EXIST, b)) continue;
        blip = b;
        vh::invoke<uint64_t>(id::SET_BLIP_SCALE, b, 1.f);
        logf("%s : repere sur la carte, %s (blip %d)", what, name, b);
        return;
    }
    static bool told = false;
    if (!told) told = true, logf("%s : aucun repere accepte par le jeu", what);
}
void addBoxBlip(const Spot& s) { addBlip(g_blip, s, "boite 3D"); }

// ---- cadre d'invite, pose dans le monde (boite mystere, machine Pack a Punch) ----
struct Panel {
    V3 at;
    std::string title, what, info;  // what : action de la touche E ; sinon info, un simple texte
    uint32_t titleCol = kBone, infoCol = 0xA99F90FFu, bar = kBone;
    float left = -1.f;  // barre de temps, 0 a 1 ; negatif = pas de barre
};

void drawPanel(const Panel& n) {
    using namespace ui;
    // Ancre devant la machine, gardee dans l'image ; au centre bas si elle est derriere la camera.
    float x = 0.5f, y = 0.7f;
    if (!dmg::g_toScreen({n.at.x, n.at.y, n.at.z}, &x, &y)) x = 0.5f, y = 0.7f;
    x = std::clamp(x, 0.2f, 0.8f), y = std::clamp(y, 0.3f, 0.8f);
    const float size = 0.017f, keyW = width("E", size, F_SBCOND, 0.08f) + 0.012f;
    const float line = n.what.empty() ? width(n.info, 0.019f, F_RCOND, 0.04f) : keyW + 0.008f + width(n.what, 0.019f, F_RCOND, 0.04f);
    const float w = std::max(line, width(n.title, 0.026f, F_SBCOND, 0.1f)) + 0.03f;
    drawRect(x - w * 0.5f, y - 0.008f, w, 0.084f, 0x0A0708B0u);
    text(n.title, x, y, 0.026f, n.titleCol, 1, F_SBCOND, 0.1f, true);
    if (n.what.empty()) text(n.info, x, y + 0.038f, 0.019f, n.infoCol, 1, F_RCOND, 0.04f, true);
    else keycap(x - line * 0.5f, y + 0.034f, "E", n.what);
    if (n.left >= 0.f) {
        hline(x - w * 0.5f, y + 0.0735f, w, 0xE9E2D022u, 0.0025f);
        hline(x - w * 0.5f, y + 0.0735f, w * n.left, n.bar, 0.0025f);
    }
}

// ---- invite pres de la boite ----
struct PromptIn {
    const State* state;
    const Spot* spot;
    Vector3 me;
    int slot = 0;              // ma place (coop::mySlot())
    int round = 0, cash = 0;   // manche en cours, mon argent
    const char* weapon = "";   // nom de l'arme tiree (phase Offer)
    uint32_t color = kBone;    // sa couleur de rarete (kTierText)
    uint64_t t = 0;            // now()
};

void drawPrompt(const PromptIn& in) {
    using namespace ui;
    using BoxPhase = Phase;
    if (!in.state || !in.spot || g_menuOpen || distTo(*in.spot, in.me) > kUseDist + 0.6f) return;
    const State& s = *in.state;
    const bool mine = int(s.buyer) == in.slot;
    std::string title = T("BO\xC3\x8ETE MYST\xC3\x88RE", "MYSTERY BOX"), what, info;
    uint32_t titleCol = kBone, infoCol = 0xA99F90FFu;
    float left = -1.f;
    if (s.phase == BoxPhase::Closed) {
        if (in.round < s.nextRound) info = fmt(T("De retour \xC3\xA0 la manche %d", "Back at round %d"), s.nextRound);
        else if (in.cash < kPrice) info = fmt(T("%s  \xE2\x80\xA2  il te manque %s", "%s  \xE2\x80\xA2  you are %s short"), money(kPrice).c_str(), money(kPrice - in.cash).c_str()), infoCol = 0xE04A4AFFu;
        else what = fmt(T("Ouvrir pour %s", "Open for %s"), money(kPrice).c_str());
    } else if (s.phase == BoxPhase::Rolling) {
        info = mine ? std::string(T("Tirage en cours\xE2\x80\xA6", "Rolling\xE2\x80\xA6"))
                    : fmt(T("%s tente sa chance\xE2\x80\xA6", "%s is trying their luck\xE2\x80\xA6"), coop::nameOf(s.buyer).c_str());
    } else if (s.phase == BoxPhase::Offer) {
        title = upper(in.weapon), titleCol = in.color;
        const uint64_t age = in.t > s.phaseAt ? in.t - s.phaseAt : 0;
        left = 1.f - std::min(1.f, float(age) / float(kHoldMs));
        if (mine) what = T("Prendre l'arme", "Take the weapon");
        else info = fmt(T("Pour %s", "For %s"), coop::nameOf(s.buyer).c_str());
    } else {
        return;  // le couvercle se referme
    }
    drawPanel({{in.spot->pos.x, in.spot->pos.y, in.spot->pos.z + 0.35f}, title, what, info, titleCol, infoCol, in.color, left});
}

// ---- ligne du menu F4 quand la boite est dans le monde (elle n'ouvre rien : enabled = false) ----
std::string menuValue(const State& s, const Spot& spot, Vector3 me, int round) {
    if (round < s.nextRound) return fmt(T("manche %d", "round %d"), s.nextRound);
    return fmt(T("\xC3\xA0 %.0f m", "%.0f m away"), distTo(spot, me));
}
std::string menuHelp() {
    return fmt(T("Elle est sur la carte. Va la voir et appuie sur E : %s, une fois toutes les %d manches.",
                 "It is on the map. Walk up to it and press E: %s, once every %d rounds."), money(kPrice).c_str(), kEveryRounds);
}

}  // namespace box3d
