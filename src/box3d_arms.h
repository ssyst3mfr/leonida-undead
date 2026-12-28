// Boite mystere 3D : les vraies armes en 3D au-dessus de la caisse. Inclus dans zombie.cpp apres box3d_load.h.
//
// Les fichiers (ZombieMode\boite3d\undead_arme_v1_<nom>.zdr) sont faits chez le joueur a partir de SON jeu par
// tools\box-render\arme3d.js. Chacun prend la place d'un accessoire du jeu, comme la caisse (box3d_load.h). Une arme
// sans fichier, ou refusee par le jeu, garde son image.
#pragma once

namespace box3d {

// Mobilier du jeu pose seulement dans des interieurs (les 11 premiers) ou a plus de 1 100 m de nos quatre zones, releve
// dans les placements du jeu. 20 pour 12 armes : un meuble deja charge est saute.
constexpr uint64_t kArmHosts[] = {
    0x2D5CE44439F3EA15ull,  // mint_bed_love_hotel_01a
    0x59F1C6CD787B07ACull,  // mint_lobby_desk_sb01_clb_1_01a
    0xFB011B48F2873710ull,  // mint_seating_pollo_04a
    0x25549F7A8278335Dull,  // mint_counter_conv_02a
    0x66B0674C2BF8906Full,  // mint_ballistic_screen_01a
    0x789C1EB3EE65BBB9ull,  // mint_desk_boarding_gate_01a
    0xD2E05080D5DAD03Bull,  // mint_counter_sauce_pollo_01a
    0x934E23436B8FA038ull,  // mint_shop_inner_01a
    0x4B0BC22EB35E870Eull,  // mint_artwork_exhibition_condom_01
    0xE40350831A28C9A6ull,  // mint_art_storage_01a
    0xFFF66C0A75848E71ull,  // mint_airport_checkin_desk_01a
    0x3BA8C826FF8D3895ull,  // mint_ffl_tables_03a
    0x58A8A5571E823ABDull,  // mint_counter_pawn_01a
    0xC4A036B0EF8BEF62ull,  // mint_seating_peewees_02a
    0x030469F89AA21674ull,  // mint_table_display_01a
    0x92F2E2EAE643AD80ull,  // mint_counter_cafe_01b
    0x556A8BB7ECC5B9C4ull,  // mint_reception_desk_03a
    0xA7009BCCE6EC5093ull,  // mint_reception_desk_01a
    0x00F6BF0C904434C7ull,  // mint_table_marble_01a
    0x0BC082B3AECF5182ull,  // mint_table_marble_02a
};

struct Arm {
    load::Swap swap;
    Object obj;
    bool ready = false;  // objet pose, cache
    bool shown = false;
};
Arm g_arms[kBoxModels];
int g_busyArm = -1;  // arme que montre la machine Pack a Punch : la boite n'y touche pas

std::wstring armPath(const std::wstring& dir, int i) {
    const char* n = kBoxModel[i];
    return dir + L"\\undead_arme_v1_" + std::wstring(n, n + strlen(n)) + L".zdr";
}
int armFiles(const std::wstring& dir) {  // fichiers presents et entiers
    int n = 0;
    std::string why;
    for (int i = 0; i < kBoxModels; ++i) n += load::checkFile(armPath(dir, i), &why);
    return n;
}

// Case de streaming d'une arme. Fibre du travail (worker).
bool prepareArm(const std::wstring& dir, int i, std::string* why) {
    using namespace load;
    uint64_t raw = 0;
    uint32_t file = 0;
    if (!verify(&raw, why) || !openFile(raw, armPath(dir, i), &file, why)) return false;
    Arm& a = g_arms[i];
    if (stillOurs(a.swap) && a.swap.raw == file) return true;
    a.swap = Swap{};
    return swapIn(kArmHosts, std::size(kArmHosts), file, &a.swap, why);  // une case deja prise par une autre arme est sautee
}

bool createArm(int i, Vector3 at, std::string* why) {  // worker ; la case est prete
    Arm& a = g_arms[i];
    if (!loadModel(a.swap.model, 5000)) { *why = "modele pas charge"; return false; }
    if (!vspawn::object(a.swap.model, at, &a.obj, why) || !exists(a.obj)) return false;
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, a.obj, FALSE);
    vh::invoke<void>(id::SET_ENTITY_COLLISION, a.obj, FALSE, FALSE, FALSE);
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, a.obj, TRUE, TRUE);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, a.obj, TRUE);
    vh::invoke<void>(id::SET_ENTITY_LOD_DIST, a.obj, 150);
    a.shown = false;
    return true;
}

void hideArms(int but = -1) {
    for (int i = 0; i < kBoxModels; ++i)
        if (i != but && i != g_busyArm && g_arms[i].shown) {
            g_arms[i].shown = false;
            if (exists(g_arms[i].obj)) vh::invoke<void>(id::SET_ENTITY_VISIBLE, g_arms[i].obj, FALSE);
        }
}

void removeArms() {
    for (Arm& a : g_arms) {
        a.ready = a.shown = false;
        if (a.obj.valid() && exists(a.obj)) deleteEntity(a.obj);
        a.obj = Object{};
    }
}

void restoreArms() {  // apres removeArms ; attend comme restore()
    using namespace load;
    int left = 0;
    for (const Arm& a : g_arms)
        if (a.swap.model) ++left, vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, a.swap.model);
    if (!left) return;
    for (const uint64_t end = now() + kUnloadMs;; WAIT(100)) {
        left = 0;
        for (Arm& a : g_arms) left += !swapOut(a.swap);
        if (!left || now() >= end) break;
    }
    logf("boite 3D : armes rendues%s", left ? fmt(", %d encore en memoire, rendues plus tard", left).c_str() : "");
}

}  // namespace box3d
