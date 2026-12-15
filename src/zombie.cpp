// ZombieMode.asi - mode survie zombie par vagues pour GTA VI (hors ligne), sur ViceHook.
//
// Menu (F4 par defaut) : lancer / arreter le mode, boutique. Pendant le mode :
//  - plus de PNJ ni de vehicules dans un grand rayon autour du joueur (trafic coupe, densites a 0, nettoyage) ;
//  - aucune police, aucun indice de recherche ;
//  - vagues de zombies qui marchent ou courent vers le joueur et l'attaquent au corps a corps, point rouge sur la
//    minimap et la carte ;
//  - armes retirees au depart, batte de baseball donnee, armes rendues a la fin ;
//  - argent par zombie tue et par manche terminee, boutique d'armes et d'equipement ;
//  - bandeau en haut au centre : manche, argent, zombies restants.
//
// Repris (licence MIT) : la creation d'entites, le don d'objets et les blips de Kerosene (ACDevkit/Kerosene,
// spawn.cpp, weapons.cpp, engine_vicehook.cpp), qui suivent eux-memes ViceHook (0x000NULL/vicehook). Ids des
// natives : NativeDB de ScriptHook VI (CC BY 4.0) via ViceHook ; recherche d'entites par item set : doc VISE.
// Voir THIRD-PARTY.txt.
#include <windows.h>
#include <share.h>
#include <intrin.h>
#include <mmsystem.h>
#include <xaudio2.h>
#include <x3daudio.h>
#undef small  // rpcndr.h (tire par xaudio2.h) definit small comme char

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <random>
#include <string>
#include <vector>

#include "main.h"
#include "nativecaller.h"

#include "weapons_table.inc"

namespace {

// ---------------------------------------------------------------------------------------------------------------
// Natives (ids de la build 1.0.2.1)
// ---------------------------------------------------------------------------------------------------------------
namespace id {
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ull;
constexpr uint64_t DOES_ENTITY_EXIST = 0xD1F0E9882BD42914ull;
constexpr uint64_t IS_ENTITY_DEAD = 0x18AFB44582A4E077ull;
constexpr uint64_t IS_ENTITY_A_PED = 0xD225B15A307E896Eull;
constexpr uint64_t IS_ENTITY_A_VEHICLE = 0xA03313B33C26950Bull;
constexpr uint64_t IS_PED_A_PLAYER = 0x73934974EDACB3CBull;
constexpr uint64_t GET_ENTITY_COORDS = 0x6C660BB25792A0F9ull;
constexpr uint64_t GET_ENTITY_POPULATION_TYPE = 0x492847A4521D779Dull;
constexpr uint64_t GET_VEHICLE_PED_IS_USING = 0xE5D157829F6B52FEull;
constexpr uint64_t GET_PED_IN_VEHICLE_SEAT = 0x8F49AC9944BF22DDull;
constexpr uint64_t GET_PED_NEARBY_PEDS = 0x8173B594DC070A03ull;
constexpr uint64_t GET_PED_NEARBY_VEHICLES = 0x05DEF27D30079634ull;
constexpr uint64_t SET_ENTITY_VISIBLE = 0x37B27ED0E86B4B03ull;
constexpr uint64_t SET_ENTITY_AS_MISSION_ENTITY = 0xF7D1A79123E63D77ull;
constexpr uint64_t DELETE_PED = 0x066C9A3A33F10EBFull;
constexpr uint64_t DELETE_VEHICLE = 0x73B58F071DF56F62ull;
constexpr uint64_t DELETE_ENTITY = 0x42E65B68B32C7387ull;
constexpr uint64_t REQUEST_MODEL = 0x9DB903CF05D701C5ull;
constexpr uint64_t HAS_MODEL_LOADED = 0x622A2E49ED7C4747ull;
constexpr uint64_t SET_MODEL_AS_NO_LONGER_NEEDED = 0xD742B065B5269106ull;
constexpr uint64_t GET_GROUND_Z_AND_NORMAL = 0x9CE61954D5D63565ull;
constexpr uint64_t GET_FINAL_RENDERED_CAM_COORD = 0x13D4BE90ACAD1FDAull;
constexpr uint64_t GET_FINAL_RENDERED_CAM_ROT = 0x7A22D9359FD97A42ull;  // (ordre de rotation 2)
constexpr uint64_t SET_ENTITY_COORDS = 0xF9F5FD94F97BC258ull;
constexpr uint64_t SET_ENTITY_HEADING = 0xBA3B9AE430D463F9ull;
constexpr uint64_t GET_ENTITY_HEADING = 0x91D0AAF83DCF226Aull;
constexpr uint64_t FREEZE_ENTITY_POSITION = 0x294E68AB82610485ull;
constexpr uint64_t CLEAR_PED_TASKS_IMMEDIATELY = 0x834CDF67555CB075ull;
constexpr uint64_t REQUEST_COLLISION_AT_COORD = 0x9D5FCC36F5C8DF0Eull;
constexpr uint64_t HAS_COLLISION_LOADED_AROUND_ENTITY = 0xAD4630A3414E9FF6ull;
constexpr uint64_t NEW_LOAD_SCENE_START_SPHERE = 0x40D0E830AEC0755Aull;
constexpr uint64_t NEW_LOAD_SCENE_STOP = 0x63C1863CA574FEE6ull;
constexpr uint64_t SET_CLOCK_TIME = 0x04D21127C5AD3A60ull;
constexpr uint64_t PAUSE_CLOCK = 0x6D40C881B2E5A6F3ull;
constexpr uint64_t GET_CLOCK_HOURS = 0x3D4E6E6637D30DF7ull;
constexpr uint64_t GET_CLOCK_MINUTES = 0x47DC2440B1E9DDCEull;
constexpr uint64_t TASK_COMBAT_PED = 0xF8453B7B0E991B7Bull;
constexpr uint64_t TASK_GO_TO_ENTITY = 0x14F2E77D95F8EDBAull;
constexpr uint64_t IS_PED_IN_COMBAT = 0x9959D871B7A60E03ull;
constexpr uint64_t SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = 0x9268240B607556B2ull;
constexpr uint64_t SET_PED_KEEP_TASK = 0xF043FD1068E2C789ull;
constexpr uint64_t SET_PED_COMBAT_ATTRIBUTES = 0xF86A1FE660886B8Cull;
constexpr uint64_t SET_PED_FLEE_ATTRIBUTES = 0x837128368F5D2EECull;
constexpr uint64_t SET_ENTITY_HEALTH = 0x742054EA53D89812ull;
constexpr uint64_t GET_ENTITY_HEALTH = 0x158C3F087DC97878ull;
constexpr uint64_t GET_ENTITY_MAX_HEALTH = 0x92E8F3C3EA28A89Full;
constexpr uint64_t SET_ENTITY_MAX_HEALTH = 0x7A68274AE9918309ull;
constexpr uint64_t SET_PED_MOVE_RATE_OVERRIDE = 0x5AF5C62EF7A407F0ull;
constexpr uint64_t IS_PED_RAGDOLL = 0xA7E3A4AAB81B1688ull;
constexpr uint64_t SET_PED_CAN_RAGDOLL = 0xA95AB1D54ED7C88Full;
constexpr uint64_t SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT = 0x16F545DA2066C11Aull;
constexpr uint64_t SET_RAGDOLL_BLOCKING_FLAGS = 0x988D727BD996A138ull;
constexpr uint64_t CLEAR_RAGDOLL_BLOCKING_FLAGS = 0x302FF5B42792EFE0ull;
constexpr uint64_t DISABLE_PED_INJURED_ON_GROUND_BEHAVIOUR = 0x31DD415D8CC3782Bull;
constexpr uint64_t GET_PED_LAST_DAMAGE_BONE = 0x42615B6328A69F09ull;  // (ped, int*) -> bool ; os = joaat du nom
constexpr uint64_t GET_PED_BONE_INDEX = 0x41A551CEC0BD72F7ull;
constexpr uint64_t GET_WORLD_POSITION_OF_ENTITY_BONE = 0xCB97E35A7D305AF1ull;
constexpr uint64_t APPLY_DAMAGE_TO_PED = 0x29C0E72B968EA831ull;  // (ped, degats, 0, auteur, FALSE, arme)
constexpr uint64_t IS_PED_CARRYING_WEAPON = 0x2BD74AAD0D65E791ull;
constexpr uint64_t SET_CURRENT_PED_WEAPON = 0xAB6883F352096D4Dull;
constexpr uint64_t GET_PED_AMMO_TYPE_FROM_WEAPON = 0xCD94608B80152C74ull;
constexpr uint64_t GET_MAX_AMMO = 0x85DF36CC23E9EDD3ull;
constexpr uint64_t SET_PED_AMMO_BY_TYPE = 0xEE189281A02E1E0Full;
constexpr uint64_t GET_PED_AMMO_BY_TYPE = 0xAA86B93EC62DDFCEull;
constexpr uint64_t IS_WEAPON_VALID = 0xA30CCB4C6C838EE9ull;
constexpr uint64_t GET_WEAPONTYPE_GROUP = 0xAE6600DA1235EB35ull;
constexpr uint64_t REMOVE_PED_WEAPONS_OF_TYPE = 0xEA2BB98924C11E6Cull;  // (ped, carry class)
constexpr uint64_t GIVE_ITEM_TO_PED_ASYNC = 0xF6B90B9A3B4F8493ull;
constexpr uint64_t CREATE_PED_ASYNC = 0x84FAC91ED5FE7B56ull;
constexpr uint64_t SET_MAX_WANTED_LEVEL = 0x11DC91E6D75B42D3ull;
constexpr uint64_t GET_MAX_WANTED_LEVEL = 0x1D4867B52FB3052Eull;
constexpr uint64_t CLEAR_PLAYER_WANTED_LEVEL = 0x6D738559B1B46693ull;
constexpr uint64_t SET_DISABLE_PLAYER_WANTED_LEVEL = 0xC6E004E4798B2EC7ull;
constexpr uint64_t SET_POLICE_IGNORE_PLAYER = 0x3CDC5451252F7504ull;
constexpr uint64_t SET_CREATE_RANDOM_COPS = 0xFDB2AC92EFD1974Dull;
constexpr uint64_t SET_RANDOM_TRAINS = 0x817D5675EEA93911ull;
constexpr uint64_t SET_RANDOM_BOATS = 0xB1C924780BB2BB92ull;
constexpr uint64_t PED_DENSITY = 0x20E10293D13ADD21ull;
constexpr uint64_t AMBIENT_PED_DENSITY = 0x1DF591DA54F2AAC0ull;
constexpr uint64_t SCENARIO_PED_DENSITY = 0x5E3FC76785AA9EBCull;
constexpr uint64_t VEHICLE_DENSITY = 0x03D84ECC9F9C8B14ull;
constexpr uint64_t RANDOM_VEHICLE_DENSITY = 0x6F1E15F3E06E2BBBull;
constexpr uint64_t PARKED_VEHICLE_DENSITY = 0xC729E2B501205689ull;
constexpr uint64_t DISABLE_AMBIENT_ROAD_POPULATION = 0x577DA37A39233D5Cull;  // (bool, bool)
constexpr uint64_t ENABLE_AMBIENT_ROAD_POPULATION = 0x1ADD715E436F420Bull;
constexpr uint64_t SET_ALL_VEHICLE_GENERATORS_ACTIVE_IN_AREA = 0x62AF3F33444ECB04ull;  // (v3 min, v3 max, bool, bool)
constexpr uint64_t SET_ALL_VEHICLE_GENERATORS_ACTIVE = 0x775FD3DBC2A69191ull;
// Recherche large : _GET_ENTITIES_NEAR_POINT(pos, rayon, item set, type 1 PNJ / 2 vehicules) (doc VISE).
constexpr uint64_t CREATE_ITEMSET = 0xCCDFF9A55E50E9F7ull;
constexpr uint64_t DESTROY_ITEMSET = 0xEFAB646D8ED43960ull;
constexpr uint64_t GET_ITEMSET_SIZE = 0x539FE756AA0D1C8Aull;
constexpr uint64_t GET_INDEXED_ITEM_IN_ITEMSET = 0xF05489EDD8A5D1D3ull;
constexpr uint64_t GET_ENTITIES_NEAR_POINT = 0xF9ACE1E1A64A83B4ull;
constexpr uint64_t GET_PED_FROM_INDEXED_ITEM = 0xBF98232BC004EAACull;
constexpr uint64_t GET_VEHICLE_FROM_INDEXED_ITEM = 0xE8C8E64C1A873751ull;
// Blips (style RDR2 ; arguments tels que Kerosene les a testes en jeu)
constexpr uint64_t BLIP_ADD_FOR_COORDS = 0x09692FFDAAB262ACull;  // (style, v3) -> blip
constexpr uint64_t BLIP_SET_ATTACHED = 0x62918CED7CBC0752ull;    // (blip, entite, 0x48C76438, 0, true) -> blip
constexpr uint64_t SET_BLIP_SPRITE = 0xF812ADA38B08B2CDull;
constexpr uint64_t SET_BLIP_SCALE = 0x84D05DA82C78BBE9ull;
constexpr uint64_t BLIP_ADD_FOR_RADIUS = 0x15C345EFBC2ED6F4ull;  // (style, v3, rayon, bool) -> blip
constexpr uint64_t REMOVE_BLIP = 0xB8555AB50D3C3625ull;
constexpr uint64_t DOES_BLIP_EXIST = 0xBF7F4C4E327D05E8ull;
constexpr uint64_t START_ENTITY_FIRE = 0x5BB297DD3B238BE7ull;
constexpr uint64_t STOP_ENTITY_FIRE = 0x3BF3E1677C6F8AE2ull;
constexpr uint64_t STOP_FIRE_IN_RANGE = 0x42BDE8F724C70DB8ull;
constexpr uint64_t GET_CURRENT_PED_WEAPON = 0x465FE2ABC5781BB4ull;
}  // namespace id

// ---------------------------------------------------------------------------------------------------------------
// Journal, reglages
// ---------------------------------------------------------------------------------------------------------------
HMODULE g_module = nullptr;
std::wstring g_dir;
FILE* g_log = nullptr;

// Fonctions de ViceHook que tous les ViceHook.dll n'ont pas (le pont ViceHook de VISE n'a ni polices, ni ajout de
// lumiere, ni prechargement) : cherchees a l'execution, sinon un equivalent. Le meme .asi marche ainsi sous le
// ViceHook livre avec le mod et sous VISE.
namespace vhopt {
using DrawTextFontFn = void (*)(const char*, float, float, float, uint32_t, int, int);
using DrawImageAddFn = void (*)(int, float, float, float, float, uint32_t);
using PreloadFn = void (*)(const int*, int);
using ReleaseFn = void (*)(int);
DrawTextFontFn textFont = nullptr;
DrawImageAddFn imageAdd = nullptr;
PreloadFn preload = nullptr;
ReleaseFn release = nullptr;
void bind() {
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    if (!vh) return;
    textFont = reinterpret_cast<DrawTextFontFn>(GetProcAddress(vh, "drawTextFont"));
    imageAdd = reinterpret_cast<DrawImageAddFn>(GetProcAddress(vh, "drawImageAdd"));
    preload = reinterpret_cast<PreloadFn>(GetProcAddress(vh, "preloadTextures"));
    release = reinterpret_cast<ReleaseFn>(GetProcAddress(vh, "releaseTexture"));
}
}  // namespace vhopt

void drawTextF(const char* s, float x, float y, float size, uint32_t c, int align, int font) {
    if (vhopt::textFont) vhopt::textFont(s, x, y, size, c, align, font);
    else drawText(s, x, y, size, c, align);
}
// sans ajout de lumiere : l'image posee par-dessus, d'autant plus opaque que la teinte est forte (128 = telle quelle)
void drawImageGlow(int tex, float x, float y, float w, float h, uint32_t tint) {
    if (vhopt::imageAdd) vhopt::imageAdd(tex, x, y, w, h, tint);
    else drawImage(tex, x, y, w, h, std::min(1.f, float(tint & 0xFF) / 128.f));
}
void preloadTex(const int* ids, int n) {
    if (vhopt::preload) vhopt::preload(ids, n);
}
void releaseTex(int id) {
    if (vhopt::release) vhopt::release(id);
}

void logf(const char* f, ...) {
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap;
    va_start(ap, f);
    vfprintf(g_log, f, ap);
    va_end(ap);
    fputc('\n', g_log);
    fflush(g_log);
}

std::string fmt(const char* f, ...) {
    char b[512];
    va_list ap;
    va_start(ap, f);
    vsnprintf(b, sizeof(b), f, ap);
    va_end(ap);
    return b;
}

uint64_t now() { return GetTickCount64(); }

// Message du mod, en bas au centre (remplace les notifications de ViceHook).
std::string g_msg;
uint64_t g_msgAt = 0;
void notify(const std::string& s) {
    g_msg = s;
    g_msgAt = now();
    logf("message: %s", s.c_str());
}

struct Config {
    int openKey = VK_F4;
    float clearRadius = 300.f;
    float vehicleRadius = 1500.f;
    int startMoney = 500;
    int volume = 80;
    int zombieVolume = 100;
    int nightHour = 0;  // heure imposee pendant le mode, -1 = ne pas toucher
    int bonusChance = 4;  // % de chances qu'un zombie tue laisse un bonus
    int realModels = 1;  // 1 : rendre les vraies armes de la boite depuis le jeu du joueur (outils\vrais-modeles)
} C;

// Langue des textes a l'ecran : anglais par defaut, francais avec [game] language=fr (ou depuis le menu F4).
bool g_en = true;
const char* T(const char* fr, const char* en) { return g_en ? en : fr; }

// Effets d'interface declenches par le jeu
struct Popup {
    std::string text;
    uint32_t color;
    uint64_t at;
    float dx;
};
std::vector<Popup> g_popups;
uint64_t g_hitAt = 0, g_roundFxAt = 0, g_endFxAt = 0, g_overAt = 0;
int g_hitKind = 0, g_endBonus = 0;  // 0 touche, 1 tue, 2 tue a la tete
void popup(const std::string& s, uint32_t color) {
    if (g_popups.size() > 8) g_popups.erase(g_popups.begin());
    g_popups.push_back({s, color, now(), float(int(GetTickCount() % 7) - 3) * 0.004f});
}

const char* const kDefaultIni =
    "; Leonida Undead - settings (restart the game after a change)\n"
    "[keys]\n"
    "; key that opens the menu, Windows virtual-key code in decimal: 115 = F4, 114 = F3, 122 = F11, 45 = Insert\n"
    "menu=115\n"
    "[world]\n"
    "; radius in metres around you where NPCs are removed\n"
    "clear_radius=300\n"
    "; radius in metres where every vehicle is removed (except yours)\n"
    "vehicle_radius=1500\n"
    "[game]\n"
    "; language of the texts: en = English, fr = Francais (also in the F4 menu)\n"
    "language=en\n"
    "start_money=500\n"
    "; in-game hour during the mode (0 = midnight, -1 = keep the game's time)\n"
    "hour=0\n"
    "; chance in percent that a killed zombie drops a power-up\n"
    "bonus_chance=4\n"
    "; 1 = the mystery box shows the real weapon models, rendered once in the background from your own game\n"
    "; (ZombieMode\\outils\\vrais-modeles), 0 = keep the block weapons\n"
    "real_models=1\n"
    "[sound]\n"
    "; 0 = muted, 100 = full volume\n"
    "volume=80\n"
    "; zombie voices, in percent of the main volume (0 = muted)\n"
    "zombie_volume=100\n";

// Cle anglaise, sinon l'ancienne cle francaise (fichiers d'avant la traduction), sinon la valeur par defaut.
int iniInt(const std::wstring& ini, const wchar_t* sec, const wchar_t* key, const wchar_t* oldSec, const wchar_t* oldKey, int def) {
    const int old = int(GetPrivateProfileIntW(oldSec, oldKey, def, ini.c_str()));
    return int(GetPrivateProfileIntW(sec, key, old, ini.c_str()));
}

void saveLanguage() {
    WritePrivateProfileStringW(L"game", L"language", g_en ? L"en" : L"fr", (g_dir + L"\\ZombieMode.ini").c_str());
}

void loadConfig() {
    const std::wstring ini = g_dir + L"\\ZombieMode.ini";
    if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES) {
        FILE* f = nullptr;
        if (_wfopen_s(&f, ini.c_str(), L"w") == 0 && f) {
            fputs(kDefaultIni, f);
            fclose(f);
        }
    }
    C.openKey = iniInt(ini, L"keys", L"menu", L"touches", L"menu", VK_F4);
    C.volume = std::clamp(iniInt(ini, L"sound", L"volume", L"sons", L"volume", 80), 0, 100);
    C.zombieVolume = std::clamp(iniInt(ini, L"sound", L"zombie_volume", L"sons", L"volume_zombies", 100), 0, 200);
    C.clearRadius = float(std::clamp(iniInt(ini, L"world", L"clear_radius", L"monde", L"rayon_vide", 300), 40, 1000));
    C.vehicleRadius = float(std::clamp(iniInt(ini, L"world", L"vehicle_radius", L"monde", L"rayon_vehicules", 1500), 100, 5000));
    C.startMoney = std::max(0, iniInt(ini, L"game", L"start_money", L"jeu", L"argent_depart", 500));
    C.nightHour = std::clamp(iniInt(ini, L"game", L"hour", L"jeu", L"heure", 0), -1, 23);
    C.bonusChance = std::clamp(iniInt(ini, L"game", L"bonus_chance", L"jeu", L"bonus_chance", 4), 0, 100);
    C.realModels = iniInt(ini, L"game", L"real_models", L"jeu", L"vrais_modeles", 1) != 0;
    wchar_t lang[16] = {};
    GetPrivateProfileStringW(L"game", L"language", L"en", lang, 16, ini.c_str());
    g_en = towlower(lang[0]) != L'f';
    logf("reglages: touche menu %d, rayon PNJ %.0f m, rayon vehicules %.0f m, argent de depart %d", C.openKey,
         C.clearRadius, C.vehicleRadius, C.startMoney);
}

// ---------------------------------------------------------------------------------------------------------------
// Entites
// ---------------------------------------------------------------------------------------------------------------
std::mt19937 g_rng{GetTickCount()};
float frand(float a, float b) { return std::uniform_real_distribution<float>(a, b)(g_rng); }

Ped me() { return vh::invoke<Entity>(id::PLAYER_PED_ID); }
bool exists(const Entity& e) { return e.valid() && vh::invoke<bool>(id::DOES_ENTITY_EXIST, e); }
bool isPed(const Entity& e) { return vh::invoke<bool>(id::IS_ENTITY_A_PED, e); }
bool isVehicle(const Entity& e) { return vh::invoke<bool>(id::IS_ENTITY_A_VEHICLE, e); }
bool isPlayerPed(const Entity& e) { return vh::invoke<bool>(id::IS_PED_A_PLAYER, e); }
bool isDead(const Entity& e) { return vh::invoke<bool>(id::IS_ENTITY_DEAD, e); }
Vector3 coords(const Entity& e) { return vh::invoke<Vector3>(id::GET_ENTITY_COORDS, e, FALSE); }
int health(const Entity& e) { return vh::invoke<int>(id::GET_ENTITY_HEALTH, e); }
int maxHealth(const Entity& e) { return vh::invoke<int>(id::GET_ENTITY_MAX_HEALTH, e, FALSE); }
void setHealth(const Entity& e, int hp) { vh::invoke<void>(id::SET_ENTITY_HEALTH, e, hp, Entity{}, FALSE, FALSE); }
Vehicle vehicleOf(const Ped& p) { return vh::invoke<Entity>(id::GET_VEHICLE_PED_IS_USING, p, FALSE); }
Ped seat(const Vehicle& v, int s) { return vh::invoke<Entity>(id::GET_PED_IN_VEHICLE_SEAT, v, s); }

float dist(Vector3 a, Vector3 b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool groundZ(float x, float y, float fromZ, float* z) {
    Vector3 at;
    at.x = x, at.y = y, at.z = fromZ;
    alignas(16) float found[4] = {};
    alignas(16) float normal[4] = {};
    if (!vh::invoke<bool>(id::GET_GROUND_Z_AND_NORMAL, at, reinterpret_cast<uint64_t>(found), reinterpret_cast<uint64_t>(normal)))
        return false;
    *z = found[0];
    return std::isfinite(*z);
}

// Les natives DELETE_* prennent l'adresse d'une reference qu'elles effacent (Kerosene, game.cpp).
bool deleteEntity(const Entity& e) {
    if (!exists(e)) return true;
    if (e == me()) return false;
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, e, TRUE, TRUE);
    alignas(16) Entity ref = e;
    if (isPed(ref)) vh::invoke<void>(id::DELETE_PED, reinterpret_cast<uint64_t>(&ref));
    else if (isVehicle(ref)) vh::invoke<void>(id::DELETE_VEHICLE, reinterpret_cast<uint64_t>(&ref));
    else vh::invoke<void>(id::DELETE_ENTITY, reinterpret_cast<uint64_t>(&ref));
    if (exists(e)) {
        ref = e;
        vh::invoke<void>(id::DELETE_ENTITY, reinterpret_cast<uint64_t>(&ref));
    }
    return !exists(e);
}

bool readable(uint64_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000)
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    return true;
}
uint64_t rd64(uint64_t p) { return readable(p, 8) ? *reinterpret_cast<uint64_t*>(p) : 0; }
uint32_t rd32(uint64_t p) { return readable(p, 4) ? *reinterpret_cast<uint32_t*>(p) : 0; }

// GET_PED_NEARBY_PEDS / _VEHICLES ecrivent dans la 1re case un pointeur vers le tableau du jeu :
// {type, ?, count, ?, type d'element, puis des references de 16 octets a partir du mot 5} (Kerosene, game.cpp).
template <typename Fill, typename Accept>
bool scanManaged(Fill fill, Accept accept) {
    alignas(16) uint64_t buf[8] = {};
    fill(reinterpret_cast<uint64_t>(buf));
    const uint64_t arr = buf[0];
    if (!readable(arr, 0x30)) return false;
    const uint64_t* q = reinterpret_cast<const uint64_t*>(arr);
    const uint64_t count = q[2];
    if (count > 512) return false;
    if (count == 0) return true;
    if (!readable(arr + 0x28, size_t(count) * 16)) return false;
    for (uint64_t i = 0; i < count; ++i) {
        Entity e;
        e.a = q[5 + i * 2];
        e.b = q[6 + i * 2];
        if (e.valid()) accept(e);
    }
    return true;
}

uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
        h += uint8_t(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

// ---------------------------------------------------------------------------------------------------------------
// Camera du jeu : position et axes (oreilles des sons 3D).
// ---------------------------------------------------------------------------------------------------------------
struct Cam {
    Vector3 pos;
    float f[3], r[3], u[3];  // avant, droite, haut (repere du jeu : x est, y nord, z haut)
    bool ok = false;
};
Cam g_cam;
int g_rotDeg = -1;  // angles de la camera : -1 inconnu, 0 radians, 1 degres

float angleGap(float a, float b) {
    float d = std::fmod(std::fabs(a - b), 6.2831853f);
    return d > 3.14159265f ? 6.2831853f - d : d;
}

void updateCamera() {
    const Vector3 cp = vh::invoke<Vector3>(id::GET_FINAL_RENDERED_CAM_COORD);
    const Vector3 cr = vh::invoke<Vector3>(id::GET_FINAL_RENDERED_CAM_ROT, 2);
    // Unite des angles : on la deduit une fois en comparant a la direction camera -> joueur (3e personne).
    float camToMe = 0.f;
    bool haveRef = false;
    const Ped p = me();
    if (exists(p)) {
        const Vector3 pc = coords(p);
        const float dx = pc.x - cp.x, dy = pc.y - cp.y;
        if (dx * dx + dy * dy > 1.f) camToMe = std::atan2(-dx, dy), haveRef = true;
    }
    if (g_rotDeg < 0) {
        if (std::fabs(cr.x) > 3.3f || std::fabs(cr.z) > 3.3f) {
            g_rotDeg = 1;
        } else if (haveRef) {
            const float eRad = angleGap(cr.z, camToMe), eDeg = angleGap(cr.z * 0.01745329f, camToMe);
            if (eRad < 0.6f && eDeg > 1.2f) g_rotDeg = 0;
            else if (eDeg < 0.6f && eRad > 1.2f) g_rotDeg = 1;
        }
        if (g_rotDeg >= 0) logf("camera : angles en %s", g_rotDeg ? "degres" : "radians");
    }
    float yaw = camToMe, pitch = 0.f;
    if (g_rotDeg >= 0) {
        const float k = g_rotDeg ? 0.01745329f : 1.f;
        yaw = cr.z * k;
        pitch = cr.x * k;
    } else if (!haveRef) {
        g_cam.ok = false;
        return;
    }
    Cam& c = g_cam;
    c.pos = cp;
    c.f[0] = -std::sin(yaw) * std::cos(pitch), c.f[1] = std::cos(yaw) * std::cos(pitch), c.f[2] = std::sin(pitch);
    c.r[0] = std::cos(yaw), c.r[1] = std::sin(yaw), c.r[2] = 0.f;
    c.u[0] = c.r[1] * c.f[2], c.u[1] = -c.r[0] * c.f[2], c.u[2] = c.r[0] * c.f[1] - c.r[1] * c.f[0];
    c.ok = true;
}


// ---------------------------------------------------------------------------------------------------------------
// Sons : XAudio2 (plusieurs sons en meme temps) + X3DAudio (position, distance, gauche / droite, etouffe derriere).
// Fichiers WAV PCM 16 bits du dossier ZombieMode\sons : sons de l'interface, sons\zombies\*.wav = voix des zombies,
// sons\zombies\cri\*.wav = cris de pres, sons\premiere_manche.wav = debut de la 1re manche.
// ---------------------------------------------------------------------------------------------------------------
enum Sfx { S_ROUND, S_ROUND_END, S_SPECIAL, S_BUY, S_DENY, S_HIT, S_KILL, S_HEAD, S_GAMEOVER, S_MOVE, S_SELECT, S_FIRST,
           S_BOX_OPEN, S_BOX_TICK, S_BOX_WEAPON, S_BOX_CLOSE,
           S_BONUS_GET, S_B_INSTA, S_B_DOUBLE, S_B_AMMO, S_B_NUKE, S_COUNT };
const wchar_t* const kSfxFile[S_COUNT] = {L"manche_debut", L"manche_fin", L"manche_speciale", L"achat", L"refus", L"touche",
                                          L"tue", L"tete", L"fin_partie", L"menu_deplace", L"menu_valide", L"premiere_manche",
                                          L"boite_ouverture", L"boite_tick", L"boite_arme", L"boite_fermeture",
                                          L"bonus_obtenu", L"bonus_mort_instantanee", L"bonus_points_doubles",
                                          L"bonus_munitions_max", L"bonus_nuke"};

struct Clip {
    std::vector<char> data;  // fichier entier ; le son commence a `off`
    WAVEFORMATEX wfx{};
    size_t off = 0;
    UINT32 bytes = 0;
    uint64_t ms = 0;
    bool ok() const { return bytes > 0; }
};
Clip g_sfx[S_COUNT];
std::vector<Clip> g_zVoices, g_zYells;

bool loadWav(const std::wstring& path, Clip& c) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    c.data.resize(size_t(std::max(0L, n)));
    if (n > 0) fread(c.data.data(), 1, size_t(n), f);
    fclose(f);
    if (c.data.size() < 44 || memcmp(c.data.data(), "RIFF", 4) || memcmp(c.data.data() + 8, "WAVE", 4)) return false;
    bool fmtSeen = false;
    for (size_t p = 12; p + 8 <= c.data.size();) {
        uint32_t len;
        memcpy(&len, &c.data[p + 4], 4);
        if (!memcmp(&c.data[p], "fmt ", 4) && len >= 16) {
            memcpy(&c.wfx, &c.data[p + 8], 16);
            c.wfx.cbSize = 0;
            fmtSeen = true;
        } else if (!memcmp(&c.data[p], "data", 4)) {
            c.off = p + 8;
            c.bytes = UINT32(std::min<size_t>(len, c.data.size() - c.off));
        }
        p += 8 + size_t(len) + (len & 1);
    }
    if (!fmtSeen || c.wfx.wFormatTag != WAVE_FORMAT_PCM || c.wfx.wBitsPerSample != 16 || !c.wfx.nAvgBytesPerSec) {
        c.bytes = 0;
        return false;
    }
    c.bytes -= c.bytes % c.wfx.nBlockAlign;
    c.ms = uint64_t(c.bytes) * 1000 / c.wfx.nAvgBytesPerSec;
    return c.ok();
}

void loadFolder(const std::wstring& dir, std::vector<Clip>& out) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*.wav").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        Clip c;
        if (loadWav(dir + L"\\" + fd.cFileName, c)) out.push_back(std::move(c));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

void loadSounds() {
    const std::wstring dir = g_dir + L"\\ZombieMode\\sons";
    int ok = 0;
    for (int i = 0; i < S_COUNT; ++i) ok += loadWav(dir + L"\\" + kSfxFile[i] + L".wav", g_sfx[i]) ? 1 : 0;
    loadFolder(dir + L"\\zombies", g_zVoices);
    loadFolder(dir + L"\\zombies\\cri", g_zYells);
    logf("sons : %d / %d sons d'interface, %zu voix de zombies, %zu cris", ok, int(S_COUNT), g_zVoices.size(), g_zYells.size());
}

IXAudio2* g_xa = nullptr;
IXAudio2MasteringVoice* g_master = nullptr;
X3DAUDIO_HANDLE g_x3d{};
UINT32 g_outCh = 2;
bool g_audioTried = false;
X3DAUDIO_LISTENER g_listener{};
X3DAUDIO_CONE g_cone{};
// Volume selon la distance (en part de kHear metres) et etouffement (1 = clair).
constexpr float kHear = 45.f;
X3DAUDIO_DISTANCE_CURVE_POINT g_volPts[] = {{0.f, 1.f}, {0.03f, 1.f}, {0.12f, 0.55f}, {0.3f, 0.22f}, {0.6f, 0.07f}, {1.f, 0.f}};
X3DAUDIO_DISTANCE_CURVE_POINT g_lpfPts[] = {{0.f, 1.f}, {0.25f, 0.8f}, {1.f, 0.45f}};
X3DAUDIO_DISTANCE_CURVE g_volCurve{g_volPts, UINT32(std::size(g_volPts))};
X3DAUDIO_DISTANCE_CURVE g_lpfCurve{g_lpfPts, UINT32(std::size(g_lpfPts))};

bool audioReady() {
    if (g_master) return true;
    if (g_audioTried) return false;
    g_audioTried = true;
    if (FAILED(XAudio2Create(&g_xa, 0, XAUDIO2_USE_DEFAULT_PROCESSOR)) || FAILED(g_xa->CreateMasteringVoice(&g_master))) {
        logf("son : XAudio2 indisponible");
        g_master = nullptr;
        return false;
    }
    DWORD mask = 0;
    g_master->GetChannelMask(&mask);
    XAUDIO2_VOICE_DETAILS d{};
    g_master->GetVoiceDetails(&d);
    g_outCh = std::clamp<UINT32>(d.InputChannels, 1, 8);
    X3DAudioInitialize(mask, X3DAUDIO_SPEED_OF_SOUND, g_x3d);
    g_master->SetVolume(float(C.volume) / 100.f);
    // Derriere soi : un peu moins fort et etouffe, pour sentir l'avant et l'arriere au casque.
    g_cone.InnerAngle = X3DAUDIO_PI * 0.9f;
    g_cone.OuterAngle = X3DAUDIO_2PI;
    g_cone.InnerVolume = 1.f;
    g_cone.OuterVolume = 0.7f;
    g_cone.InnerLPF = 1.f;
    g_cone.OuterLPF = 0.45f;
    g_cone.InnerReverb = g_cone.OuterReverb = 1.f;
    g_listener.pCone = &g_cone;
    g_listener.OrientFront = {0, 0, 1};
    g_listener.OrientTop = {0, 1, 0};
    logf("son : XAudio2 pret, sortie %u canaux (masque %08lX)", g_outCh, mask);
    return true;
}

struct Voice {
    IXAudio2SourceVoice* v;
    bool spatial;
    Entity src;
    Vector3 pos;
};
std::vector<Voice> g_voices;

// Position du son dans le casque : jeu (x est, y nord, z haut) -> X3DAudio (x droite, y haut, z avant).
void spatialize(Voice& vc) {
    if (vc.src.valid() && exists(vc.src)) {
        vc.pos = coords(vc.src);
        vc.pos.z += 0.55f;  // a hauteur de bouche
    }
    X3DAUDIO_EMITTER e{};
    e.OrientFront = {0, 0, 1};
    e.OrientTop = {0, 1, 0};
    e.Position = {vc.pos.x, vc.pos.z, vc.pos.y};
    e.ChannelCount = 1;
    e.CurveDistanceScaler = kHear;
    e.pVolumeCurve = &g_volCurve;
    e.pLPFDirectCurve = &g_lpfCurve;
    e.InnerRadius = 0.6f;
    e.InnerRadiusAngle = X3DAUDIO_PI / 4.f;
    float m[8] = {};
    X3DAUDIO_DSP_SETTINGS dsp{};
    dsp.SrcChannelCount = 1;
    dsp.DstChannelCount = g_outCh;
    dsp.pMatrixCoefficients = m;
    X3DAudioCalculate(g_x3d, &g_listener, &e, X3DAUDIO_CALCULATE_MATRIX | X3DAUDIO_CALCULATE_LPF_DIRECT, &dsp);
    vc.v->SetOutputMatrix(g_master, 1, g_outCh, m);
    XAUDIO2_FILTER_PARAMETERS fp{LowPassFilter, std::min(1.f, 2.f * std::sin(X3DAUDIO_PI / 6.f * dsp.LPFDirectCoefficient)), 1.f};
    vc.v->SetFilterParameters(&fp);
}

bool startVoice(const Clip& c, float vol, bool spatial, const Entity& src, Vector3 pos) {
    if (!c.ok() || !audioReady() || g_voices.size() >= 48) return false;
    if (spatial && c.wfx.nChannels != 1) spatial = false;  // les voix 3D sont mono (tools\mp3towav)
    IXAudio2SourceVoice* v = nullptr;
    if (FAILED(g_xa->CreateSourceVoice(&v, &c.wfx, spatial ? XAUDIO2_VOICE_USEFILTER : 0))) return false;
    XAUDIO2_BUFFER b{};
    b.Flags = XAUDIO2_END_OF_STREAM;
    b.AudioBytes = c.bytes;
    b.pAudioData = reinterpret_cast<const BYTE*>(c.data.data() + c.off);
    v->SubmitSourceBuffer(&b);
    v->SetVolume(vol);
    Voice vc{v, spatial, src, pos};
    if (spatial) spatialize(vc);  // place avant de jouer : pas de « clic » au centre
    v->Start();
    g_voices.push_back(vc);
    return true;
}

void play(Sfx id) { startVoice(g_sfx[id], 1.f, false, Entity{}, Vector3{}); }
void playVol(Sfx id, float v) { startVoice(g_sfx[id], v, false, Entity{}, Vector3{}); }

int spatialVoices() {
    int n = 0;
    for (const Voice& v : g_voices) n += v.spatial ? 1 : 0;
    return n;
}

// Chaque image : oreilles = camera du jeu, puis mise a jour des sons 3D et menage des sons finis.
void updateAudio() {
    if ((!g_master && g_voices.empty()) || !audioReady()) return;  // oreilles suivies des le 1er son joue
    if (g_cam.ok) {
        const Cam& c = g_cam;
        g_listener.Position = {c.pos.x, c.pos.z, c.pos.y};
        g_listener.OrientFront = {c.f[0], c.f[2], c.f[1]};
        g_listener.OrientTop = {c.u[0], c.u[2], c.u[1]};
    }
    for (size_t i = 0; i < g_voices.size();) {
        Voice& vc = g_voices[i];
        XAUDIO2_VOICE_STATE st{};
        vc.v->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (st.BuffersQueued == 0) {
            vc.v->DestroyVoice();
            g_voices.erase(g_voices.begin() + i);
            continue;
        }
        if (vc.spatial) spatialize(vc);
        ++i;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Creation de PNJ et don d'objets (Kerosene spawn.cpp, MIT ; la sequence vient de ViceHook spawn.cpp)
// ---------------------------------------------------------------------------------------------------------------
namespace vspawn {
constexpr uint32_t kBuild = 1794606036u;
constexpr uint64_t kPinRva = 0x381A110, kUnpinRva = 0x205D410;
constexpr uint64_t kVehicleTask = 0xB160382E3F59FF92ull, kPedTask = 0x50C400F33D4A0D55ull;
constexpr int kMaxFrames = 300;
constexpr int kGiveFrames = 90;

uint64_t g_imgLo = 0, g_imgHi = 0;
int g_slot = -1;

bool imageRange() {
    if (g_imgHi) return true;
    const uint64_t base = reinterpret_cast<uint64_t>(getGameBase());
    if (!readable(base, 0x400)) return false;
    const uint32_t pe = rd32(base + 0x3C);
    const uint32_t size = rd32(base + pe + 0x18 + 0x38);
    if (!size) return false;
    g_imgLo = base;
    g_imgHi = base + size;
    return true;
}
bool inImage(uint64_t p) { return p >= g_imgLo && p < g_imgHi; }
uint64_t blockAt(int slot) { return rd64(__readgsqword(0x58) + uint64_t(slot) * 8); }

uint64_t programVia(int slot) {
    const uint64_t blk = blockAt(slot);
    const uint64_t ctx = blk ? rd64(blk + 0x1478) : 0;
    const uint64_t vt = ctx && readable(ctx, 8) ? rd64(ctx) : 0;
    const uint64_t f4 = vt && inImage(vt) ? rd64(vt + 0x20) : 0;
    if (!f4 || !inImage(f4)) return 0;
    const uint64_t prog = reinterpret_cast<uint64_t (*)(uint64_t)>(f4)(ctx);
    const uint32_t count = prog ? rd32(prog + 0x144) : 0;
    return (count > 0 && count <= 64 && readable(rd64(prog + 0x148), 24)) ? prog : 0;
}

uint64_t currentProgram() {
    if (!imageRange()) return 0;
    if (g_slot >= 0)
        if (uint64_t p = programVia(g_slot)) return p;
    for (int k = 0; k < 128; ++k)
        if (uint64_t p = programVia(k)) {
            if (k != g_slot) logf("spawn: emplacement TLS du jeu = %d", k);
            g_slot = k;
            return p;
        }
    return 0;
}

uint32_t tokenFor(uint64_t prog, uint64_t typeHash) {
    static uint64_t cProg = 0, cHash = 0;
    static uint32_t cTok = 0;
    if (prog == cProg && typeHash == cHash) return cTok;
    const uint64_t tab = rd64(prog + 0x148);
    const uint32_t count = rd32(prog + 0x144);
    for (uint32_t i = 0; i < count && i < 64; ++i) {
        const uint64_t e = tab + i * 24ull;
        if (!readable(e, 24)) break;
        const uint64_t recs = rd64(rd64(e) + 0x30);
        const uint32_t base = rd32(e + 0x10), end = rd32(e + 0x14);
        if (!recs || end <= base || end - base > 200000) continue;
        for (uint32_t first = base; first < end; first += 1024) {
            const uint32_t n = std::min<uint32_t>(1024, end - first);
            const uint64_t blk = recs + uint64_t(first - base) * 136;
            if (!readable(blk, size_t(n) * 136)) break;
            for (uint32_t t = 0; t < n; ++t)
                if (*reinterpret_cast<uint64_t*>(blk + uint64_t(t) * 136 + 0x10) == typeHash) {
                    cProg = prog, cHash = typeHash, cTok = first + t;
                    return cTok;
                }
        }
    }
    return 0;
}

uint64_t resolveStrong(uint32_t handle) {
    const uint64_t blk = blockAt(g_slot);
    const uint64_t heap = blk ? rd64(blk + 0x1470) : 0;
    if (!heap) return 0;
    const uint64_t slots = rd64(heap + 0x1610);
    const uint32_t stride = rd32(heap + 0x161C);
    if (!slots || !stride) return 0;
    return rd64(slots + uint64_t((handle >> 4) & 0xFFFFFF) * stride) & 0x00FFFFFFFFFFFFFFull;
}

using PinFn = void (*)(void*, void*);

bool ready(std::string* why) {
    if (getGameVersion() != kBuild) { *why = "build du jeu inconnue (seule la 1.0.2.1 est geree)"; return false; }
    if (!imageRange()) { *why = "image du jeu introuvable"; return false; }
    return true;
}

bool ped(uint64_t key, Vector3 pos, float heading, Ped* out, std::string* why) {
    *out = Entity{};
    if (!ready(why)) return false;
    const uint64_t prog = currentProgram();
    if (!prog) { *why = "aucun programme de script trouve"; return false; }
    const uint32_t token = tokenFor(prog, kPedTask);
    if (!token) { *why = "pas de type de tache ped"; return false; }
    uint64_t cells[14] = {key, 0, 0, 0, 1, 0, 1, 0, 0, static_cast<uint32_t>(-15793149), 1, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    memcpy(&cells[3], &heading, 4);
    nativeInit(id::CREATE_PED_ASYNC);
    for (uint64_t c : cells) nativePush64(c);
    const uint64_t task = nativeCall()[0];
    if (!readable(task, 0x40)) { *why = "la native n'a rendu aucune tache"; return false; }
    uint64_t holder[4] = {};
    reinterpret_cast<PinFn>(g_imgLo + kPinRva)(holder, reinterpret_cast<void*>(task));
    const uint32_t handle = uint32_t(holder[0]);
    if (!handle) { *why = "tache non epinglee"; return false; }
    for (int frame = 0; frame < kMaxFrames; ++frame) {
        const uint64_t at = resolveStrong(handle);
        if (at && readable(at, 0x40)) {
            const uint64_t* q = reinterpret_cast<const uint64_t*>(at);
            if (((q[2] >> 16) & 0xFF) == 5) {
                const uint64_t err = q[4], a = q[5], b = q[6];
                reinterpret_cast<PinFn>(g_imgLo + kUnpinRva)(holder, nullptr);
                if (err) { *why = "le jeu a refuse"; return false; }
                out->a = a;
                out->b = b;
                if (!out->valid()) { *why = "tache finie sans entite"; return false; }
                return true;
            }
        }
        WAIT(0);
    }
    *why = "pas fini a temps (laissee epinglee)";
    return false;
}

// VI_GIVE_ITEM_TO_PED_ASYNC (ped, bloc de 48 octets {guid 16, objet, nombre, raison, arrivee}, annulation, type).
bool giveItemRaw(const Ped& p, uint32_t item, uint64_t c3, uint64_t c4, uint64_t c5, std::string* why) {
    if (!ready(why)) return false;
    const uint64_t prog = currentProgram();
    if (!prog) { *why = "aucun programme de script trouve"; return false; }
    const uint32_t token = tokenFor(prog, kVehicleTask);
    if (!token) { *why = "pas de type de tache"; return false; }
    const uint64_t b[6] = {0, 0, item, c3, c4, c5};
    nativeInit(id::GIVE_ITEM_TO_PED_ASYNC);
    nativePush64(p.a);
    nativePush64(p.b);
    for (uint64_t c : b) nativePush64(c);
    nativePush64(0);
    nativePush64(token);
    const uint64_t task = nativeCall()[0];
    if (!readable(task, 0x40)) { *why = "aucune tache rendue"; return false; }
    uint64_t holder[4] = {};
    reinterpret_cast<PinFn>(g_imgLo + kPinRva)(holder, reinterpret_cast<void*>(task));
    if (!uint32_t(holder[0])) return true;
    for (int frame = 0; frame < kGiveFrames; ++frame) {
        const uint64_t at = resolveStrong(uint32_t(holder[0]));
        const uint32_t st = at && readable(at, 0x40) ? uint32_t((reinterpret_cast<const uint64_t*>(at)[2] >> 16) & 0xFF) : 0;
        if (st >= 5) {
            reinterpret_cast<PinFn>(g_imgLo + kUnpinRva)(holder, nullptr);
            if (st != 5) *why = fmt("statut %u", st);
            return st == 5;
        }
        WAIT(0);
    }
    *why = "toujours en cours";
    return true;
}
}  // namespace vspawn

// ---------------------------------------------------------------------------------------------------------------
// Armes (methode Kerosene weapons.cpp : don par l'inventaire, retrait par classe de port)
// ---------------------------------------------------------------------------------------------------------------
constexpr uint64_t kGiveCount1 = 1ull | (0xFFFFFFFFull << 32);
constexpr uint64_t kGiveReason = 0xE4DF46D5ull << 32;    // joaat("default")
constexpr uint64_t kFitKeep = 0;                          // equipe s'il y a la place
constexpr uint64_t kFitSwapRemove = 1ull | (2ull << 32);  // sinon remplace une arme du meme type (retiree, pas jetee)

bool carried(const Ped& p, uint32_t w) { return vh::invoke<bool>(id::IS_PED_CARRYING_WEAPON, p, w); }
bool weaponValid(uint32_t w) { return vh::invoke<bool>(id::IS_WEAPON_VALID, w); }
bool isThrown(uint32_t w) { return vh::invoke<uint32_t>(id::GET_WEAPONTYPE_GROUP, w) == joaat("GROUP_THROWN"); }
uint32_t ammoType(const Ped& p, uint32_t w) { return vh::invoke<uint32_t>(id::GET_PED_AMMO_TYPE_FROM_WEAPON, p, w); }

void fillAmmo(const Ped& p, uint32_t w) {
    const uint32_t a = ammoType(p, w);
    if (!a) return;
    alignas(16) int mx[4] = {};
    vh::invoke<uint64_t>(id::GET_MAX_AMMO, p, reinterpret_cast<uint64_t>(mx), w);
    vh::invoke<void>(id::SET_PED_AMMO_BY_TYPE, p, a, mx[0] > 0 ? mx[0] : 9999, 0u);
}

void equip(const Ped& p, uint32_t w) { vh::invoke<void>(id::SET_CURRENT_PED_WEAPON, p, w, TRUE, 0, FALSE, FALSE, 0); }

bool giveOne(const Ped& p, uint32_t w, uint64_t fit) {
    std::string why;
    if (!vspawn::giveItemRaw(p, w, kGiveCount1, kGiveReason, fit, &why)) {
        logf("don %08X refuse: %s", w, why.c_str());
        return false;
    }
    for (int i = 0; i < 30 && !carried(p, w); ++i) WAIT(0);
    return carried(p, w);
}

// Donne une arme et la met en main. Faux si elle n'a pas pu etre portee.
bool giveWeapon(const Ped& p, uint32_t w, bool inHand) {
    if (!carried(p, w)) {
        if (!giveOne(p, w, kFitKeep)) {
            logf("don %08X : pas de place, remplacement d'une arme du meme type", w);
            giveOne(p, w, kFitSwapRemove);
        }
        if (!carried(p, w)) {
            logf("don %08X : echec", w);
            return false;
        }
    }
    fillAmmo(p, w);
    if (inHand) equip(p, w);
    return true;
}

struct SavedWeapon {
    uint32_t hash;
    uint32_t ammoType;
    int ammo;
};
std::vector<SavedWeapon> g_savedWeapons;

std::vector<uint32_t> carriedAll(const Ped& p) {
    std::vector<uint32_t> out;
    for (const auto& w : kWeaponTable)
        if (carried(p, w.hash) && std::find(out.begin(), out.end(), w.hash) == out.end()) out.push_back(w.hash);
    return out;
}

// Retire tout ce que le joueur porte. Les armes lancees (grenades...) n'ont pas de place sur le corps : on vide
// leurs munitions.
void stripAll(const Ped& p) {
    std::vector<uint32_t> before = carriedAll(p);
    logf("retrait : %zu armes portees", before.size());
    for (int cls : {3, 2, 1, 4, 0, 5}) {
        for (int attempt = 0; attempt < 8; ++attempt) {
            std::vector<uint32_t> left;
            for (uint32_t h : before)
                if (!isThrown(h) && carried(p, h)) left.push_back(h);
            if (left.empty()) break;
            vh::invoke<uint64_t>(id::REMOVE_PED_WEAPONS_OF_TYPE, p, cls);
            bool gone = false;
            for (int f = 0; f < 40 && !gone; ++f) {
                WAIT(0);
                for (uint32_t h : left)
                    if (!carried(p, h)) gone = true;
            }
            logf("retrait classe %d essai %d : %s", cls, attempt, gone ? "une arme retiree" : "rien");
            if (!gone) break;
        }
    }
    for (uint32_t h : before)
        if (carried(p, h)) {
            if (const uint32_t a = ammoType(p, h)) vh::invoke<void>(id::SET_PED_AMMO_BY_TYPE, p, a, 0, 0u);
            logf("encore portee apres retrait : %08X%s", h, isThrown(h) ? " (lancee, munitions a 0)" : "");
        }
}

void saveWeapons(const Ped& p) {
    g_savedWeapons.clear();
    for (uint32_t h : carriedAll(p)) {
        SavedWeapon s{h, ammoType(p, h), 0};
        if (s.ammoType) s.ammo = vh::invoke<int>(id::GET_PED_AMMO_BY_TYPE, p, s.ammoType);
        g_savedWeapons.push_back(s);
        logf("arme gardee pour la fin : %08X munitions %d", h, s.ammo);
    }
}

void restoreWeapons(const Ped& p) {
    stripAll(p);
    for (const SavedWeapon& s : g_savedWeapons) {
        if (!carried(p, s.hash) && !giveOne(p, s.hash, kFitKeep)) giveOne(p, s.hash, kFitSwapRemove);
        if (s.ammoType) vh::invoke<void>(id::SET_PED_AMMO_BY_TYPE, p, s.ammoType, s.ammo, 0u);
        logf("arme rendue %08X : %s", s.hash, carried(p, s.hash) ? "ok" : "ECHEC");
    }
    g_savedWeapons.clear();
}

uint32_t firstValid(std::initializer_list<uint32_t> cands) {
    for (uint32_t h : cands)
        if (weaponValid(h)) return h;
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Etat du mode
// ---------------------------------------------------------------------------------------------------------------
enum class Phase { Off, Preparing, Intermission, Wave, GameOver, Stopping };
Phase g_phase = Phase::Off;
uint64_t g_phaseUntil = 0;
int g_round = 0, g_money = 0, g_kills = 0, g_toSpawn = 0, g_maxAlive = 0;
float g_runnerChance = 0.f;
uint64_t g_spawnEvery = 1500, g_nextSpawn = 0;
uint64_t g_bannerUntil = 0;
std::string g_banner;
bool g_spawnBusy = false;
int g_origMaxHp = 0, g_hpUpgrades = 0;
bool g_fast = false;
int g_savedMaxWanted = 5;
std::vector<uint32_t> g_owned;

bool running() { return g_phase != Phase::Off; }
bool playing() { return g_phase == Phase::Intermission || g_phase == Phase::Wave; }

// Ennemi : zombie (species -1) ou animal d'une manche speciale. Les PV sont les notres, en « balles dans le corps » :
// le PNJ du jeu garde une reserve de vrais PV (kBuf) remplie a chaque coup, pour que le jeu ne le mette jamais KO.
struct Zombie {
    Ped ped;
    int species = -1;
    bool runner = false, engaged = false, dead = false, frozen = false;
    float hp = 0.f, small = 0.f;
    int lastHp = -1, blip = 0, hits = 0;
    uint64_t born = 0, diedAt = 0, nextTask = 0, lastNear = 0, nextBite = 0, nextVoice = 0;
    uint64_t burnAt = 0;  // nuke : en feu, tombe a ce moment
};
std::vector<Zombie> g_z;
bool g_paused = false;   // menu F4 ou boite mystere ouverts pendant une partie : zombies figes
bool g_boxActive = false;
void loadBoxTextures();
void releaseBoxTextures();
void closeBox();
int g_boxNextRound = 0;  // manche a partir de laquelle une boite peut s'ouvrir
constexpr int kBuf = 1000;

// Resistance par manche. Corps : 4-5 balles en manche 1, puis de plus en plus. Tete : 1 balle jusqu'a la manche 4,
// 2 de la 5 a la 8, 3 de la 9 a la 12, etc.
float bodyUnits(int n) { return 4.5f + 0.55f * float(std::min(n, 40) - 1); }
int headShots(int n) { return std::min(1 + (n - 1) / 4, 8); }
float headValue(int n) { return bodyUnits(n) / float(headShots(n)) + 0.01f; }

// Manches speciales (toutes les 5) : animaux hostiles. Cles = MurmurHash3 du nom du modele (methode Kerosene).
struct Species {
    const char* name;
    uint64_t key;
    float hpMul, speed, bite;  // PV x resistance d'un zombie, vitesse, morsure en part de la vie max du joueur
    int reward;
    bool ok;
    int fails;
};
Species g_species[] = {
    {"rottweiler", 0x3CD15BC7AE86F886ull, 0.5f, 1.25f, 0.045f, 100, true, 0},
    {"doberman", 0x72FA12A8666EFEF6ull, 0.5f, 1.3f, 0.045f, 100, true, 0},
    {"pitbull", 0x93E7B25792C942F7ull, 0.5f, 1.25f, 0.05f, 100, true, 0},
    {"berger allemand", 0x1CFE14F55D98CE23ull, 0.5f, 1.3f, 0.045f, 100, true, 0},
    {"malinois", 0x9358E3A84ADD3C63ull, 0.5f, 1.3f, 0.045f, 100, true, 0},
    {"coyote", 0xDF44DF5198CAF527ull, 0.45f, 1.3f, 0.04f, 100, true, 0},
    {"sanglier", 0x63CD79FA8E9A2350ull, 1.3f, 1.1f, 0.06f, 150, true, 0},
    {"panthere", 0x26417F50D0746FE7ull, 1.4f, 1.25f, 0.075f, 200, true, 0},
    {"panthere noire", 0xC6E7E49266B1EE9Full, 1.4f, 1.25f, 0.075f, 200, true, 0},
    {"ours", 0x77DC3510037DCE9Bull, 3.5f, 1.05f, 0.11f, 400, true, 0},
    {"tigre", 0xE7F7F58DC54686D9ull, 3.5f, 1.25f, 0.13f, 500, true, 0},
};
enum { kDogs = 5, kCoyote = 5, kBoar = 6, kPanther = 7, kPantherBlack = 8, kBear = 9, kTiger = 10 };
bool g_special = false;
std::deque<int> g_queue;  // animaux encore a faire venir

int tierOf(int n) { return std::max(1, n / 5); }
float tierMul(int n) { return 1.f + 0.1f * float(tierOf(n) - 1); }
float speedOf(const Zombie& z) { return std::min(1.5f, g_species[z.species].speed * (1.f + 0.03f * float(tierOf(g_round) - 1))); }

const char* specialName(int tier) {
    switch (tier) {
    case 1: return T("LA MEUTE", "THE PACK");
    case 2: return T("CHIENS ET COYOTES", "DOGS AND COYOTES");
    case 3: return T("LA CHARGE", "THE CHARGE");
    case 4: return T("LES FAUVES", "THE BIG CATS");
    default: return T("LE TIGRE", "THE TIGER");
    }
}

// Modeles « Arcade Zombie » (cles 64 bits du jeu, liste de noms de Menyoo).
struct ZModel {
    const char* name;
    uint64_t key;
    bool ok;
};
ZModel g_models[] = {
    {"ag_beuz_m_00", 0xFBC06C02C6060292ull, true},
    {"ag_beuz_m_01", 0x45AB7E764CE674A0ull, true},
    {"ag_beuz_f_00", 0xCF33E8150110E5C8ull, true},
};

int aliveCount() {
    int n = 0;
    for (const Zombie& z : g_z) n += z.dead ? 0 : 1;
    return n;
}
bool isZombie(const Entity& e) {
    for (const Zombie& z : g_z)
        if (z.ped == e) return true;
    return false;
}

// ---- travail long sur une 2e fibre (dons d'armes, creation de zombies) ----
std::deque<std::function<void()>> g_jobs;
void post(std::function<void()> f) { g_jobs.push_back(std::move(f)); }

// ---------------------------------------------------------------------------------------------------------------
// Zones : ZombieMode\zones.txt, une par ligne « Nom | x, y, z, cap | rayon ». Le joueur y est teleporte au
// lancement ; un cercle sur la minimap et la carte marque la limite ; 20 s dehors = partie perdue.
// ---------------------------------------------------------------------------------------------------------------
struct Zone {
    std::string name;
    Vector3 pos;
    float heading = 0.f, radius = 150.f;
};
std::vector<Zone> g_zones;
int g_zone = -1;  // zone de la partie en cours
Vector3 g_returnPos;
float g_returnHeading = 0.f;
bool g_haveReturn = false, g_loading = false;
uint64_t g_outSince = 0;
std::string g_overWhy;
int g_edit = -1;              // zone ouverte dans l'editeur du menu
uint64_t g_zonesDirtyAt = 0;  // zones a enregistrer (un peu apres le dernier changement)
extern bool g_menuOpen;
extern int g_page;

void saveZones() {
    std::string out =
        "# Zombie mode zones, one per line:   Name | x, y, z, heading | radius in metres\n"
        ;
    for (const Zone& z : g_zones)
        out += fmt("%s | %.2f, %.2f, %.2f, %.1f | %.0f\n", z.name.c_str(), z.pos.x, z.pos.y, z.pos.z, z.heading, z.radius);
    FILE* f = nullptr;
    if (_wfopen_s(&f, (g_dir + L"\\ZombieMode\\zones.txt").c_str(), L"wb") == 0 && f) {
        fwrite(out.data(), 1, out.size(), f);
        fclose(f);
        logf("zones enregistrees (%zu)", g_zones.size());
    } else {
        logf("zones : impossible d'ecrire zones.txt");
    }
}
void zonesChanged() { g_zonesDirtyAt = now(); }
constexpr uint64_t kOutMs = 20000;

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n\xEF\xBB\xBF");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

void loadZones() {
    const std::wstring path = g_dir + L"\\ZombieMode\\zones.txt";
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) {
        CreateDirectoryW((g_dir + L"\\ZombieMode").c_str(), nullptr);
        if (_wfopen_s(&f, path.c_str(), L"wb") == 0 && f) {
            fputs("# Zombie mode zones, one per line:   Name | x, y, z, heading | radius in metres\n"
                  "# x, y, z, heading: F4 menu > \"Copy my position\". Radius: 150 if missing.\n"
                  "# Example:   Beach | 1234.56, -789.01, 12.34, 90.0 | 150\n",
                  f);
            fclose(f);
        }
        g_zones.clear();
        logf("zones : fichier cree, aucune zone");
        return;
    }
    std::string all;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;) all.append(buf, n);
    fclose(f);
    g_zones.clear();
    size_t start = 0;
    while (start <= all.size()) {
        size_t end = all.find('\n', start);
        if (end == std::string::npos) end = all.size();
        const std::string line = trimmed(all.substr(start, end - start));
        start = end + 1;
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t b1 = line.find('|');
        if (b1 == std::string::npos) continue;
        const size_t b2 = line.find('|', b1 + 1);
        Zone z;
        z.name = trimmed(line.substr(0, b1));
        const std::string pos = line.substr(b1 + 1, b2 == std::string::npos ? std::string::npos : b2 - b1 - 1);
        if (sscanf_s(pos.c_str(), " %f , %f , %f , %f", &z.pos.x, &z.pos.y, &z.pos.z, &z.heading) < 3) {
            logf("zones : ligne ignoree (position illisible) : %s", line.c_str());
            continue;
        }
        if (b2 != std::string::npos) {
            const float r = float(atof(line.substr(b2 + 1).c_str()));
            if (r > 0.f) z.radius = std::clamp(r, 30.f, 1500.f);
        }
        if (z.name.empty()) z.name = fmt("Zone %zu", g_zones.size() + 1);
        logf("zone %zu : %s (%.1f, %.1f, %.1f, cap %.0f), rayon %.0f m", g_zones.size() + 1, z.name.c_str(), z.pos.x,
             z.pos.y, z.pos.z, z.heading, z.radius);
        g_zones.push_back(z);
    }
    if (g_zones.empty()) logf("zones : aucune zone dans zones.txt");
}

void copyPosition() {
    const Ped p = me();
    if (!exists(p)) return;
    const Vector3 c = coords(p);
    const float h = vh::invoke<float>(id::GET_ENTITY_HEADING, p);
    const std::string s = fmt("%.2f, %.2f, %.2f, %.1f", c.x, c.y, c.z, h);
    bool ok = false;
    if (OpenClipboard(nullptr)) {
        EmptyClipboard();
        if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1)) {
            memcpy(GlobalLock(g), s.c_str(), s.size() + 1);
            GlobalUnlock(g);
            ok = SetClipboardData(CF_TEXT, g) != nullptr;
            if (!ok) GlobalFree(g);
        }
        CloseClipboard();
    }
    logf("position copiee : %s", s.c_str());
    notify(ok ? T("Position copi\xC3\xA9" "e : ", "Position copied: ") + s
              : T("Presse-papier indisponible. Position (aussi dans ZombieMode.log) : ",
                  "Clipboard unavailable. Position (also in ZombieMode.log): ") + s);
}

// Teleportation avec chargement du decor (fibre de travail : elle attend le jeu).
void teleportTo(Vector3 v, float heading) {
    const Ped p = me();
    if (!exists(p)) return;
    g_loading = true;
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, TRUE);
    vh::invoke<void>(id::SET_ENTITY_COORDS, p, v, FALSE, FALSE, FALSE, FALSE, -1.0f);
    vh::invoke<void>(id::SET_ENTITY_HEADING, p, heading);
    vh::invoke<bool>(id::NEW_LOAD_SCENE_START_SPHERE, v, 120.f, 0);
    const uint64_t until = now() + 8000;
    int steady = 0;
    while (now() < until && steady < 8) {
        vh::invoke<void>(id::REQUEST_COLLISION_AT_COORD, v);
        WAIT(100);
        steady = vh::invoke<bool>(id::HAS_COLLISION_LOADED_AROUND_ENTITY, p) ? steady + 1 : 0;
    }
    vh::invoke<void>(id::NEW_LOAD_SCENE_STOP);
    vh::invoke<void>(id::SET_ENTITY_COORDS, p, v, FALSE, FALSE, FALSE, FALSE, -1.0f);
    vh::invoke<void>(id::SET_ENTITY_HEADING, p, heading);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, FALSE);
    logf("teleporte a %.1f, %.1f, %.1f (decor %s)", v.x, v.y, v.z, steady >= 8 ? "charge" : "pas confirme apres 8 s");
    g_loading = false;
}

float zoneGap(Vector3 c) {  // distance horizontale au centre de la zone
    if (g_zone < 0) return 0.f;
    const Zone& z = g_zones[size_t(g_zone)];
    return std::hypot(c.x - z.pos.x, c.y - z.pos.y);
}



// ---------------------------------------------------------------------------------------------------------------
// Monde : vide autour du joueur, pas de police
// ---------------------------------------------------------------------------------------------------------------
void holdWorldThisFrame() {
    vh::invoke<void>(id::PED_DENSITY, 0.0f);
    vh::invoke<void>(id::AMBIENT_PED_DENSITY, 0.0f);
    vh::invoke<void>(id::SCENARIO_PED_DENSITY, 0.0f);
    vh::invoke<void>(id::VEHICLE_DENSITY, 0.0f);
    vh::invoke<void>(id::RANDOM_VEHICLE_DENSITY, 0.0f);
    vh::invoke<void>(id::PARKED_VEHICLE_DENSITY, 0.0f);
}

// Coupe le trafic routier et les generateurs de voitures garees autour du joueur (repete toutes les 10 s, car le
// joueur se deplace).
void lockTraffic(const Ped& p) {
    vh::invoke<void>(id::DISABLE_AMBIENT_ROAD_POPULATION, TRUE, TRUE);
    const Vector3 c = coords(p);
    Vector3 lo = c, hi = c;
    const float r = C.vehicleRadius + 500.f;
    lo.x -= r, lo.y -= r, lo.z -= 300.f;
    hi.x += r, hi.y += r, hi.z += 300.f;
    vh::invoke<void>(id::SET_ALL_VEHICLE_GENERATORS_ACTIVE_IN_AREA, lo, hi, FALSE, FALSE);
}

void holdNoPolice(const Ped& p) {
    vh::invoke<void>(id::SET_MAX_WANTED_LEVEL, 0);
    vh::invoke<void>(id::CLEAR_PLAYER_WANTED_LEVEL, p);
    vh::invoke<void>(id::SET_DISABLE_PLAYER_WANTED_LEVEL, p, TRUE);
    vh::invoke<void>(id::SET_POLICE_IGNORE_PLAYER, p, TRUE);
    vh::invoke<void>(id::SET_CREATE_RANDOM_COPS, FALSE);
}

void releaseWorld(const Ped& p) {
    vh::invoke<void>(id::SET_DISABLE_PLAYER_WANTED_LEVEL, p, FALSE);
    vh::invoke<void>(id::SET_MAX_WANTED_LEVEL, g_savedMaxWanted > 0 ? std::min(g_savedMaxWanted, 5) : 5);
    vh::invoke<void>(id::SET_POLICE_IGNORE_PLAYER, p, FALSE);
    vh::invoke<void>(id::SET_CREATE_RANDOM_COPS, TRUE);
    vh::invoke<void>(id::SET_RANDOM_TRAINS, TRUE);
    vh::invoke<void>(id::SET_RANDOM_BOATS, TRUE);
    vh::invoke<void>(id::ENABLE_AMBIENT_ROAD_POPULATION);
    vh::invoke<void>(id::SET_ALL_VEHICLE_GENERATORS_ACTIVE);
}

void addOnce(std::vector<Entity>& v, const Entity& e, size_t cap) {
    if (!e.valid() || v.size() >= cap) return;
    for (const Entity& o : v)
        if (o == e) return;
    v.push_back(e);
}

// Tout ce que le jeu connait dans un rayon (type 1 PNJ, 2 vehicules) : _GET_ENTITIES_NEAR_POINT remplit un item
// set. L'ordre des arguments de GET_INDEXED_ITEM_IN_ITEMSET n'est pas documente : on essaie les deux et on garde
// celui qui donne des entites.
int g_itemOrder = 0;  // 0 inconnu, 1 (index, set), 2 (set, index)
int g_nearLogs = 0;

std::vector<Entity> nearPoint(Vector3 c, float r, int type) {
    std::vector<Entity> out;
    const int set = vh::invoke<int>(id::CREATE_ITEMSET, TRUE);
    if (set == 0 || set == -1) {
        if (g_nearLogs < 5) ++g_nearLogs, logf("item set non cree (%d)", set);
        return out;
    }
    const int n = vh::invoke<int>(id::GET_ENTITIES_NEAR_POINT, c, r, set, type);
    const int size = vh::invoke<int>(id::GET_ITEMSET_SIZE, set);
    const uint64_t fromItem = type == 2 ? id::GET_VEHICLE_FROM_INDEXED_ITEM : id::GET_PED_FROM_INDEXED_ITEM;
    auto get = [&](int i, int order) {
        const int item = order == 1 ? vh::invoke<int>(id::GET_INDEXED_ITEM_IN_ITEMSET, i, set)
                                    : vh::invoke<int>(id::GET_INDEXED_ITEM_IN_ITEMSET, set, i);
        return vh::invoke<Entity>(fromItem, item);
    };
    for (int i = 0; i < size && i < 800; ++i) {
        Entity e;
        if (g_itemOrder) {
            e = get(i, g_itemOrder);
        } else {
            for (int order : {1, 2}) {
                e = get(i, order);
                if (exists(e)) {
                    g_itemOrder = order;
                    logf("item set : ordre %d trouve", order);
                    break;
                }
            }
        }
        if (e.valid()) addOnce(out, e, 800);
    }
    vh::invoke<void>(id::DESTROY_ITEMSET, set);
    if (g_nearLogs < 12) {
        ++g_nearLogs;
        logf("recherche type %d sur %.0f m : retour %d, taille %d, %zu entites", type, r, n, size, out.size());
    }
    return out;
}

struct SweepResult {
    int peds = 0, vehs = 0;
};

// Retire les PNJ (rayon pedR) et TOUS les vehicules (rayon vehR), sauf le joueur, son vehicule, les zombies et les
// personnages / vehicules de mission.
SweepResult sweep(float pedR, float vehR, int hops) {
    SweepResult out;
    const Ped p = me();
    if (!exists(p)) return out;
    const Vector3 c = coords(p);
    const Vehicle mine = vehicleOf(p);
    std::vector<Entity> peds, vehs;
    const size_t cap = 800;
    auto pedOk = [&](const Entity& e) {
        return e != p && !isZombie(e) && exists(e) && isPed(e) && !isPlayerPed(e) && dist(coords(e), c) <= pedR;
    };
    auto vehOk = [&](const Entity& e) { return e != mine && exists(e) && isVehicle(e) && dist(coords(e), c) <= vehR; };
    for (const Entity& e : nearPoint(c, vehR, 2))
        if (vehOk(e)) addOnce(vehs, e, cap);
    for (const Entity& e : nearPoint(c, pedR, 1))
        if (pedOk(e)) addOnce(peds, e, cap);
    // En plus : les listes « a proximite » du jeu, la sienne puis celles des PNJ et zombies trouves (Kerosene).
    scanManaged([&](uint64_t b) { vh::invoke<void>(id::GET_PED_NEARBY_PEDS, p, b, -1); },
                [&](const Entity& e) { if (pedOk(e)) addOnce(peds, e, cap); });
    scanManaged([&](uint64_t b) { vh::invoke<void>(id::GET_PED_NEARBY_VEHICLES, p, b); },
                [&](const Entity& e) { if (vehOk(e)) addOnce(vehs, e, cap); });
    std::vector<Entity> sources(peds);
    for (const Zombie& z : g_z)
        if (!z.dead) sources.push_back(z.ped);
    for (size_t i = 0; i < sources.size() && hops > 0; ++i, --hops) {
        const Entity src = sources[i];
        if (!exists(src)) continue;
        scanManaged([&](uint64_t b) { vh::invoke<void>(id::GET_PED_NEARBY_PEDS, src, b, -1); },
                    [&](const Entity& e) { if (pedOk(e)) addOnce(peds, e, cap); });
        scanManaged([&](uint64_t b) { vh::invoke<void>(id::GET_PED_NEARBY_VEHICLES, src, b); },
                    [&](const Entity& e) { if (vehOk(e)) addOnce(vehs, e, cap); });
    }
    for (const Entity& v : vehs) {
        if (!exists(v)) continue;
        bool hasPlayer = false;
        for (int s = -1; s < 3 && !hasPlayer; ++s) {
            const Ped o = seat(v, s);
            hasPlayer = o.valid() && (o == p || isPlayerPed(o));
        }
        if (hasPlayer) continue;
        if (vh::invoke<uint32_t>(id::GET_ENTITY_POPULATION_TYPE, v) == 7) continue;  // vehicule de mission
        for (int s = -1; s < 3; ++s) {
            const Ped o = seat(v, s);
            if (o.valid() && exists(o) && !isPlayerPed(o)) deleteEntity(o);
        }
        if (deleteEntity(v)) ++out.vehs;
    }
    for (const Entity& e : peds) {
        if (!exists(e)) continue;
        if (vh::invoke<uint32_t>(id::GET_ENTITY_POPULATION_TYPE, e) == 7) continue;  // personnage de mission
        if (mine.valid()) {
            bool inMine = false;
            for (int s = -1; s < 3; ++s) inMine = inMine || seat(mine, s) == e;
            if (inMine) continue;
        }
        if (deleteEntity(e)) ++out.peds;
    }
    if (out.peds || out.vehs) logf("nettoyage : %d PNJ, %d vehicules retires", out.peds, out.vehs);
    return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Points rouges des zombies (minimap et carte)
// ---------------------------------------------------------------------------------------------------------------
void removeBlip(int& blip) {
    if (!blip) return;
    alignas(16) uint64_t cell[2] = {uint64_t(uint32_t(blip)), 0};  // par pointeur (Kerosene)
    vh::invoke<void>(id::REMOVE_BLIP, reinterpret_cast<uint64_t>(cell));
    blip = 0;
}

int addZombieBlip(const Ped& z) {
    static const uint32_t kStyle = joaat("blip_style_heat_vehicle");  // rouge fonce (« Hostile » chez Kerosene)
    static const uint32_t kIcon = joaat("blip_npc");
    static int logs = 0;
    int b = vh::invoke<int>(id::BLIP_ADD_FOR_COORDS, kStyle, coords(z));
    if (b == 0 || b == -1) {
        if (logs < 5) ++logs, logf("blip non cree (%d)", b);
        return 0;
    }
    const int got = vh::invoke<int>(id::BLIP_SET_ATTACHED, b, z, int(0x48C76438u), 0, TRUE);
    if (got != 0 && got != -1) b = got;
    vh::invoke<void>(id::SET_BLIP_SPRITE, b, kIcon, FALSE);
    vh::invoke<uint64_t>(id::SET_BLIP_SCALE, b, 0.8f);
    if (logs < 5) ++logs, logf("blip %d cree (existe %d)", b, int(vh::invoke<bool>(id::DOES_BLIP_EXIST, b)));
    return b;
}

// ---------------------------------------------------------------------------------------------------------------
// Zombies
// ---------------------------------------------------------------------------------------------------------------
bool loadModel(uint64_t k, int timeoutMs) {
    vh::invoke<void>(id::REQUEST_MODEL, k, FALSE);
    for (int waited = 0; waited < timeoutMs; waited += 50) {
        if (vh::invoke<bool>(id::HAS_MODEL_LOADED, k)) return true;
        WAIT(50);
        vh::invoke<void>(id::REQUEST_MODEL, k, FALSE);
    }
    return vh::invoke<bool>(id::HAS_MODEL_LOADED, k);
}

// Pas de point faible hors de la tete : le jeu ne doit ni les faire tomber (jambes, pieds, mains...) ni les mettre KO.
void antiKnockdown(const Ped& p) {
    vh::invoke<void>(id::SET_PED_CAN_RAGDOLL, p, FALSE);
    vh::invoke<void>(id::SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT, p, FALSE);
    vh::invoke<void>(id::SET_RAGDOLL_BLOCKING_FLAGS, p, 0x7FFFFFFF);
    vh::invoke<void>(id::DISABLE_PED_INJURED_ON_GROUND_BEHAVIOUR, p);
}

void finishOff(const Ped& p) {
    vh::invoke<void>(id::SET_PED_CAN_RAGDOLL, p, TRUE);
    vh::invoke<void>(id::CLEAR_RAGDOLL_BLOCKING_FLAGS, p, 0x7FFFFFFF);
    vh::invoke<void>(id::APPLY_DAMAGE_TO_PED, p, 100000, 0, me(), FALSE, 0u);
    if (health(p) > 0) setHealth(p, 0);
}

void setupZombie(Zombie& z, const Ped& target) {
    const Ped& p = z.ped;
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, p, TRUE);  // la creation async les laisse invisibles
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, p, TRUE, TRUE);
    vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, kBuf);
    setHealth(p, kBuf);
    z.lastHp = health(p);
    z.hp = bodyUnits(g_round) * (z.species >= 0 ? g_species[z.species].hpMul : 1.f);
    antiKnockdown(p);
    z.blip = addZombieBlip(p);
    logf("%s : %.1f PV (balles corps), tete %.2f, reserve du jeu %d", z.species >= 0 ? g_species[z.species].name : "zombie",
         z.hp, headValue(g_round), z.lastHp);
    vh::invoke<void>(id::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, p, TRUE);
    vh::invoke<void>(id::SET_PED_KEEP_TASK, p, TRUE);
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 7, TRUE);   // AlwaysFight
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 23, TRUE);  // CanFightArmedPedsWhenNotArmed
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 43, TRUE);  // DisableFleeFromCombat
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 8, FALSE);  // AlwaysFlee
    vh::invoke<void>(id::SET_PED_FLEE_ATTRIBUTES, p, 0, FALSE);
    if (z.runner) {
        vh::invoke<void>(id::TASK_COMBAT_PED, p, target, 0u, 0, 0, 0);
        z.engaged = true;
    } else {
        vh::invoke<void>(id::TASK_GO_TO_ENTITY, p, target, -1, 1.5f, 1.0f);  // marche
    }
    z.nextTask = now() + 2500;
}

// Un animal de remplacement si une espece ne peut pas etre creee : un chien, sinon un zombie (-1).
int usableSpecies(int sp) {
    if (sp >= 0 && g_species[sp].ok) return sp;
    for (int i = 0; i < kDogs; ++i)
        if (g_species[i].ok) return i;
    return -1;
}

void spawnZombie() {
    const Ped p = me();
    if (!exists(p) || isDead(p)) return;
    int sp = -1;
    if (g_special) {
        if (g_queue.empty()) {
            g_toSpawn = 0;
            return;
        }
        sp = usableSpecies(g_queue.front());
    }
    ZModel* m = nullptr;
    if (sp < 0) {
        std::vector<int> ok;
        for (int i = 0; i < int(std::size(g_models)); ++i)
            if (g_models[i].ok) ok.push_back(i);
        if (ok.empty()) return;
        m = &g_models[ok[std::uniform_int_distribution<size_t>(0, ok.size() - 1)(g_rng)]];
    }
    const char* name = sp >= 0 ? g_species[sp].name : m->name;
    const uint64_t key = sp >= 0 ? g_species[sp].key : m->key;

    const Vector3 c = coords(p);
    Vector3 pos = c;
    bool placed = false;
    for (int tries = 0; tries < 16 && !placed; ++tries) {
        float a = frand(0.f, 6.2831853f);
        const float d = sp >= 0 ? frand(22.f, 32.f) : frand(18.f, 30.f);
        if (tries == 15 && g_zone >= 0) {  // dernier essai : vers le centre de la zone
            const Vector3 zc = g_zones[size_t(g_zone)].pos;
            a = std::atan2(zc.y - c.y, zc.x - c.x);
        }
        pos.x = c.x + std::cos(a) * d;
        pos.y = c.y + std::sin(a) * d;
        if (g_zone >= 0 && tries < 15 && zoneGap(pos) > g_zones[size_t(g_zone)].radius - 4.f) continue;  // dans la zone
        float gz;
        if (groundZ(pos.x, pos.y, c.z + 15.f, &gz) && std::fabs(gz - c.z) < 8.f) {
            pos.z = gz + 0.2f;
            placed = true;
        }
    }
    if (!placed) pos.z = c.z + 0.5f;
    const float heading = std::atan2(-(c.x - pos.x), c.y - pos.y);  // face au joueur (radians)

    if (!vh::invoke<bool>(id::HAS_MODEL_LOADED, key) && !loadModel(key, 3000)) logf("modele %s pas charge", name);
    Zombie z;
    z.species = sp;
    std::string why;
    g_spawnBusy = true;
    bool made = vspawn::ped(key, pos, heading, &z.ped, &why);
    if (!made) {
        logf("creation %s : %s ; essai par ViceHook", name, why.c_str());
        made = spawnPed(key, pos, heading, &z.ped) && z.ped.valid();
    }
    g_spawnBusy = false;
    if (!made || !exists(z.ped)) {
        if (sp >= 0) {
            if (++g_species[sp].fails >= 3) {
                g_species[sp].ok = false;
                logf("animal %s abandonne apres 3 echecs (remplace par un chien ou un zombie)", name);
            }
            return;
        }
        static int fails[std::size(g_models)] = {};
        const int idx = int(m - g_models);
        if (++fails[idx] >= 3) {
            m->ok = false;
            logf("modele %s abandonne apres 3 echecs", name);
            bool any = false;
            for (const ZModel& o : g_models) any = any || o.ok;
            if (!any) notify(T("Mode zombie : impossible de cr\xC3\xA9" "er des zombies (voir ZombieMode.log)", "Zombie mode: could not create zombies (see ZombieMode.log)"));
        }
        return;
    }
    if (g_phase != Phase::Wave) {  // arrete pendant la creation
        deleteEntity(z.ped);
        return;
    }
    z.runner = sp >= 0 || frand(0.f, 1.f) < g_runnerChance;
    z.born = z.lastNear = now();
    z.nextVoice = z.born + uint64_t(frand(300.f, 2500.f));
    setupZombie(z, p);
    g_z.push_back(z);
    if (g_special && !g_queue.empty()) g_queue.pop_front();
    --g_toSpawn;
    logf("%s cree a %.0f m (%s), reste a creer %d", name, dist(pos, c), z.runner ? "coureur" : "marcheur", g_toSpawn);
}

void deleteAllZombies() {
    for (Zombie& z : g_z) {
        removeBlip(z.blip);
        deleteEntity(z.ped);
    }
    g_z.clear();
}

// Composition d'une manche speciale : les petits d'abord (melanges), les gros a la fin.
std::deque<int> buildSpecial(int tier) {
    std::vector<int> small, big;
    auto dogs = [&](int k) {
        for (int i = 0; i < k; ++i) small.push_back(std::uniform_int_distribution<int>(0, kDogs - 1)(g_rng));
    };
    switch (tier) {
    case 1: dogs(5); break;
    case 2: dogs(6); small.insert(small.end(), 3, kCoyote); break;
    case 3: dogs(6); small.insert(small.end(), 3, kBoar); big.push_back(kPanther); break;
    case 4: dogs(6); small.insert(small.end(), 2, kCoyote); big.insert(big.end(), {kPanther, kPantherBlack, kPanther, kBear}); break;
    default: {
        dogs(std::min(6 + tier, 16));
        for (int i = 0; i < std::min(tier - 2, 6); ++i) big.push_back(i % 2 ? kPantherBlack : kPanther);
        for (int i = 0; i < std::min((tier - 3) / 2, 3); ++i) big.push_back(kBear);
        for (int i = 0; i < std::min(tier - 4, 4); ++i) big.push_back(kTiger);
        break;
    }
    }
    std::shuffle(small.begin(), small.end(), g_rng);
    std::deque<int> q(small.begin(), small.end());
    q.insert(q.end(), big.begin(), big.end());
    return q;
}

void startRound(int n) {
    g_round = n;
    g_special = n % 5 == 0;
    if (g_special) {
        g_queue = buildSpecial(tierOf(n));
        g_toSpawn = int(g_queue.size());
        g_maxAlive = std::min(g_toSpawn, 12);
        g_runnerChance = 1.f;
        g_spawnEvery = 400;
        g_banner = fmt(T("MANCHE %d : %s", "ROUND %d: %s"), n, specialName(tierOf(n)));
    } else {
        g_queue.clear();
        g_toSpawn = std::min(4 + 2 * n + (n * n) / 4, 150);
        g_maxAlive = std::min(5 + n, 16);
        g_runnerChance = std::min(0.85f, 0.15f + 0.1f * float(n - 1));
        g_spawnEvery = uint64_t(std::max(450, 1600 - 110 * n));
        g_banner = fmt(T("MANCHE %d", "ROUND %d"), n);
    }
    g_nextSpawn = now() + 1500;
    g_phase = Phase::Wave;
    g_bannerUntil = 0;
    g_roundFxAt = now();
    play(n == 1 && g_sfx[S_FIRST].ok() ? S_FIRST : g_special ? S_SPECIAL : S_ROUND);
    logf("manche %d%s : %d ennemis, %d en meme temps, %.0f %% de coureurs, corps %.1f balles, tete %d balle(s)", n,
         g_special ? " (speciale)" : "", g_toSpawn, g_maxAlive, g_runnerChance * 100.f, bodyUnits(n), headShots(n));
}

// ---------------------------------------------------------------------------------------------------------------
// Bonus : un zombie tue a une petite chance (ZombieMode.ini, [jeu] bonus_chance, en %) d'en laisser un, tire au
// hasard parmi les quatre. On les garde dans « Mes bonus » (menu F4) et on les utilise quand on veut.
// Les durees ne s'ecoulent pas pendant la pause (menu ouvert, boite mystere).
// ---------------------------------------------------------------------------------------------------------------
enum BonusId { B_INSTA, B_DOUBLE, B_AMMO, B_NUKE, B_COUNT };
struct BonusDef {
    const char* fr;
    const char* en;
    const char* what;
    double ms;    // duree, 0 = immediat
    float weight; // chances relatives au tirage
    Sfx sfx;
};
const BonusDef kBonus[B_COUNT] = {
    {"Mort instantan\xC3\xA9" "e", "Instant Kill", "une balle suffit, partout", 30000, 1.f, S_B_INSTA},
    {"Points doubl\xC3\xA9s", "Double Cash", "argent x2 par zombie tu\xC3\xA9", 60000, 1.f, S_B_DOUBLE},
    {"Munitions max", "Full Ammo", "toutes tes armes pleines", 0, 1.f, S_B_AMMO},
    {"Nuke", "Nuke", "tous les zombies br\xC3\xBBlent", 0, 0.8f, S_B_NUKE},
};
const char* bonusName(int b) { return T(kBonus[b].fr, kBonus[b].en); }
constexpr uint32_t kToxic = 0x7BE86AFFu;  // vert des bonus
int g_bonusInv[B_COUNT] = {};
double g_bonusLeft[B_COUNT] = {};  // ms restantes des bonus en cours
uint64_t g_bonusFxAt = 0, g_nukeUntil = 0;
int g_bonusFx = 0;
bool bonusOn(BonusId b) { return g_bonusLeft[b] > 0; }
int bonusCount() { int n = 0; for (int c : g_bonusInv) n += c; return n; }
void resetBonuses() {
    for (int i = 0; i < B_COUNT; ++i) g_bonusInv[i] = 0, g_bonusLeft[i] = 0;
    g_bonusFxAt = g_nukeUntil = 0;
}
void maybeDropBonus() {
    if (frand(0.f, 100.f) >= float(C.bonusChance)) return;
    float total = 0;
    for (const BonusDef& b : kBonus) total += b.weight;
    float r = frand(0.f, total);
    int pick = 0;
    for (; pick < B_COUNT - 1; ++pick) {
        r -= kBonus[pick].weight;
        if (r < 0) break;
    }
    ++g_bonusInv[pick];
    g_bonusFx = pick;
    g_bonusFxAt = now();
    play(S_BONUS_GET);
    logf("bonus obtenu : %s (%d en reserve)", kBonus[pick].fr, g_bonusInv[pick]);
}

int rewardOf(const Zombie& z) {
    if (z.species < 0) return 60;
    return int(float(g_species[z.species].reward) * (1.f + 0.25f * float(tierOf(g_round) - 1)));
}

void killEnemy(Zombie& z, const char* why, bool finish, int idx) {
    removeBlip(z.blip);
    z.dead = true;
    z.diedAt = now();
    ++g_kills;
    const int reward = rewardOf(z) * (bonusOn(B_DOUBLE) ? 2 : 1);
    g_money += reward;
    const bool head = strcmp(why, "tete") == 0;
    if (strcmp(why, "nuke") != 0 && playing()) maybeDropBonus();
    popup(fmt("+%d", reward), head ? 0xFFD54AFF : 0xF2E6B0FF);
    if (finish) finishOff(z.ped);
    logf("ennemi %d (%s) tue : %s, %d coups", idx, z.species >= 0 ? g_species[z.species].name : "zombie", why, z.hits);
}

// Tir dans la tete ? Les os de GTA VI ont pour identifiant le joaat de leur nom (Kerosene, bodyshape.cpp). On
// compare l'os touche a la tete et au cou, sinon on regarde s'il est tout pres de l'os de la tete (os du visage).
bool headHit(const Ped& p, bool log) {
    static const uint32_t kHead[] = {joaat("skel_head"), joaat("skel_neck1"), joaat("skel_neck0"), joaat("skel_neck_1"),
                                     joaat("skel_neck2"), joaat("fb_jaw"), joaat("ik_head"), 31086u, 21030u, 39317u, 12844u};
    alignas(16) uint64_t cell[2] = {};
    const bool ok = vh::invoke<bool>(id::GET_PED_LAST_DAMAGE_BONE, p, reinterpret_cast<uint64_t>(cell));
    const uint32_t bone = uint32_t(cell[0]);
    bool head = false;
    for (uint32_t h : kHead) head = head || (bone && bone == h);
    int idx = -1, hidx = -1;
    float gap = -1.f;
    if (!head && bone) {
        idx = vh::invoke<int>(id::GET_PED_BONE_INDEX, p, int(bone));
        hidx = vh::invoke<int>(id::GET_PED_BONE_INDEX, p, int(kHead[0]));
        if (idx >= 0 && hidx >= 0) {
            gap = dist(vh::invoke<Vector3>(id::GET_WORLD_POSITION_OF_ENTITY_BONE, p, idx),
                       vh::invoke<Vector3>(id::GET_WORLD_POSITION_OF_ENTITY_BONE, p, hidx));
            head = idx == hidx || gap < 0.17f;
        }
    }
    if (log) logf("  os touche %08X (lu %d), index %d, tete index %d, ecart %.2f m -> %s", bone, int(ok), idx, hidx, gap, head ? "TETE" : "corps");
    return head;
}

// Chaque image : compte les coups recus par chaque ennemi et remet la reserve de PV du jeu a plein.
void trackHits() {
    static int logs = 0;
    int idx = 0;
    for (Zombie& z : g_z) {
        ++idx;
        if (z.dead || !exists(z.ped)) continue;
        if (z.species >= 0) vh::invoke<void>(id::SET_PED_MOVE_RATE_OVERRIDE, z.ped, speedOf(z));
        const int hp = health(z.ped);
        if (hp <= 0 || isDead(z.ped)) {
            killEnemy(z, "tue par le jeu (explosion ?)", false, idx);
            continue;
        }
        if (z.lastHp < 0 || hp > z.lastHp) {
            z.lastHp = hp;
            continue;
        }
        if (hp == z.lastHp) continue;
        const int drop = z.lastHp - hp;
        const bool log = logs < 60;
        float units = 0.f;
        const char* part;
        if (drop >= 500) {
            units = 1e6f;
            part = "explosion";
        } else if (drop < 6) {  // feu, saignement : petit a petit
            z.small += float(drop);
            if (z.small >= 40.f) units = 1.f, z.small -= 40.f;
            part = "brulure";
        } else {
            const bool head = headHit(z.ped, log);
            units = head ? headValue(g_round) : (drop >= 150 ? 2.f : 1.f);
            part = head ? "tete" : "corps";
        }
        if (bonusOn(B_INSTA) && units > 0.f) units = 1e6f;  // mort instantanee
        z.hp -= units;
        ++z.hits;
        if (log && drop >= 6) {
            ++logs;
            logf("ennemi %d : coup %s, PV du jeu -%d, reste %.1f", idx, part, drop, z.hp);
        }
        if (z.hp <= 0.001f) {
            killEnemy(z, part, true, idx);
            continue;
        }
        setHealth(z.ped, kBuf);
        z.lastHp = health(z.ped);
        antiKnockdown(z.ped);
    }
}

extern bool g_menuOpen;
double nowMs();
// Utiliser un bonus de la reserve (depuis « Mes bonus »). Le menu se ferme pour qu'on voie l'effet.
void useBonus(int b) {
    if (!playing() || b < 0 || b >= B_COUNT || g_bonusInv[b] <= 0) return;
    const Ped p = me();
    if (!exists(p)) return;
    --g_bonusInv[b];
    play(kBonus[b].sfx);
    g_menuOpen = false;
    switch (b) {
    case B_INSTA:
    case B_DOUBLE: g_bonusLeft[b] = kBonus[b].ms; break;
    case B_AMMO: {
        int n = 0;
        for (uint32_t h : g_owned)
            if (carried(p, h)) fillAmmo(p, h), ++n;
        alignas(16) uint64_t cur[2] = {};
        if (vh::invoke<bool>(id::GET_CURRENT_PED_WEAPON, p, reinterpret_cast<uint64_t>(cur), 0, FALSE) && uint32_t(cur[0]))
            fillAmmo(p, uint32_t(cur[0])), ++n;
        logf("bonus munitions max : %d armes rechargees", n);
        break;
    }
    case B_NUKE: {
        int n = 0;
        const uint64_t t = now();
        for (Zombie& z : g_z) {
            if (z.dead || !exists(z.ped) || z.burnAt) continue;
            vh::invoke<void>(id::START_ENTITY_FIRE, z.ped, 1.f, 0, 0);
            z.burnAt = t + uint64_t(frand(350.f, 2900.f));  // ils tombent les uns apres les autres, 3 s au plus
            ++n;
        }
        g_nukeUntil = t + 4500;
        logf("bonus nuke : %d ennemis en feu", n);
        break;
    }
    }
    notify(fmt(T("%s !", "%s!"), bonusName(b)));
}

// Chaque image : durees, brulures de la nuke, le joueur jamais en feu pendant la nuke.
void updateBonuses() {
    static double last = 0;
    const double tm = nowMs();
    const double dt = last > 0 ? std::min(tm - last, 250.0) : 0;
    last = tm;
    if (!g_paused)
        for (double& left : g_bonusLeft)
            if (left > 0) left = std::max(0.0, left - dt);
    const uint64_t t = now();
    const Ped p = me();
    if (g_nukeUntil && t < g_nukeUntil && exists(p)) vh::invoke<void>(id::STOP_ENTITY_FIRE, p, FALSE, FALSE);
    int idx = 0;
    for (Zombie& z : g_z) {
        ++idx;
        if (!z.burnAt) continue;
        if (!z.dead && t >= z.burnAt && exists(z.ped) && !g_paused) killEnemy(z, "nuke", true, idx);
        if (z.dead && exists(z.ped) && t >= z.burnAt + 1800) {  // le corps s'eteint
            vh::invoke<void>(id::STOP_ENTITY_FIRE, z.ped, FALSE, FALSE);
            z.burnAt = 0;
        }
        if (!exists(z.ped)) z.burnAt = 0;
    }
    if (g_nukeUntil && t >= g_nukeUntil) {
        g_nukeUntil = 0;
        if (exists(p)) vh::invoke<void>(id::STOP_FIRE_IN_RANGE, coords(p), 80.f);
    }
}

void updateZombies() {
    const Ped p = me();
    if (!exists(p)) return;
    const Vector3 c = coords(p);
    const uint64_t t = now();
    int idx = 0;
    for (Zombie& z : g_z) {
        ++idx;
        if (z.dead) continue;
        if (!exists(z.ped)) {  // disparu sans etre tue : on le recree
            removeBlip(z.blip);
            z.dead = true;
            z.diedAt = 0;
            ++g_toSpawn;
            if (z.species >= 0) g_queue.push_back(z.species);
            logf("ennemi %d disparu sans etre tue : recree", idx);
            continue;
        }
        const Vector3 zp = coords(z.ped);
        const float d = dist(zp, c);
        if (d < 25.f) z.lastNear = t;
        if (d > 120.f || (t - z.born > 50000 && t - z.lastNear > 35000)) {  // trop loin ou coince : recree
            removeBlip(z.blip);
            deleteEntity(z.ped);
            z.dead = true;
            z.diedAt = 0;
            ++g_toSpawn;
            if (z.species >= 0) g_queue.push_back(z.species);
            logf("ennemi %d trop loin ou coince : recree", idx);
            continue;
        }
        // Voix des zombies, jouees depuis le zombie (distance, direction). Cri plus souvent quand il est tout pres.
        if (z.species < 0 && t >= z.nextVoice && d < kHear && !g_zVoices.empty()) {
            if (spatialVoices() < 10) {
                const bool yell = d < 4.f && !g_zYells.empty() && frand(0.f, 1.f) < 0.35f;
                const std::vector<Clip>& pool = yell ? g_zYells : g_zVoices;
                const Clip& c = pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(g_rng)];
                startVoice(c, float(C.zombieVolume) / 100.f, true, z.ped, zp);
                z.nextVoice = t + c.ms + uint64_t(frand(1200.f, 4500.f) * (z.runner ? 0.6f : 1.f));
            } else {
                z.nextVoice = t + 800;
            }
        }
        // Morsure des animaux : on ne compte pas sur leur IA de combat pour faire mal.
        if (z.species >= 0 && d < 2.2f && t >= z.nextBite && !isDead(p)) {
            const int dmg = std::max(3, int(float(maxHealth(p)) * g_species[z.species].bite * tierMul(g_round)));
            vh::invoke<void>(id::APPLY_DAMAGE_TO_PED, p, dmg, 0, z.ped, FALSE, 0u);
            z.nextBite = t + 1100;
        }
        if (!z.engaged && d < 7.f) {
            vh::invoke<void>(id::TASK_COMBAT_PED, z.ped, p, 0u, 0, 0, 0);
            z.engaged = true;
            z.nextTask = t + 2500;
        } else if (t >= z.nextTask) {
            if (z.engaged) {
                if (!vh::invoke<bool>(id::IS_PED_IN_COMBAT, z.ped, p)) vh::invoke<void>(id::TASK_COMBAT_PED, z.ped, p, 0u, 0, 0, 0);
                z.nextTask = t + 2500;
            } else {
                vh::invoke<void>(id::TASK_GO_TO_ENTITY, z.ped, p, -1, 1.5f, 1.0f);
                z.nextTask = t + 5000;
            }
        }
    }
    // Les corps restent 6 s puis disparaissent. diedAt == 0 : deja retire.
    for (Zombie& z : g_z)
        if (z.dead && z.diedAt && t - z.diedAt > 6000) {
            deleteEntity(z.ped);
            z.diedAt = 0;
        }
    g_z.erase(std::remove_if(g_z.begin(), g_z.end(), [](const Zombie& z) { return z.dead && z.diedAt == 0; }), g_z.end());
}

// ---------------------------------------------------------------------------------------------------------------
// Lancer / arreter
// ---------------------------------------------------------------------------------------------------------------
uint32_t g_batHash = 0;
int g_savedHour = -1, g_savedMinute = 0;

// Nuit pendant le mode (horloge figee), heure d'avant rendue a la fin.
void setNight(bool on) {
    if (on) {
        if (C.nightHour < 0) return;
        if (g_savedHour < 0) {
            g_savedHour = vh::invoke<int>(id::GET_CLOCK_HOURS);
            g_savedMinute = vh::invoke<int>(id::GET_CLOCK_MINUTES);
            logf("nuit : %02d:00 (il etait %02d:%02d)", C.nightHour, g_savedHour, g_savedMinute);
        }
        vh::invoke<void>(id::SET_CLOCK_TIME, C.nightHour, 0, 0, FALSE);
        vh::invoke<void>(id::PAUSE_CLOCK, TRUE, FALSE);
    } else if (g_savedHour >= 0) {
        vh::invoke<void>(id::SET_CLOCK_TIME, g_savedHour, g_savedMinute, 0, FALSE);
        vh::invoke<void>(id::PAUSE_CLOCK, FALSE, FALSE);
        logf("heure rendue : %02d:%02d", g_savedHour, g_savedMinute);
        g_savedHour = -1;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Profil criminel (temperament) fige pendant le mode : tuer des zombies ne doit pas le changer.
// Meme mecanisme que l'option « Lock Karma / Profile (Native) » de Menyoo DX12 (lu dans sa DLL et dans le jeu) :
// le jeu garde par personnage (cle = joaat du prenom) un score (+0x144) et un mode de verrou (+0x148) ;
// mode 3 = verrouille. On pose 3 au lancement, on remet l'ancien mode a l'arret, et on remet le score s'il bouge.
// Fonctions de la build 1.0.2.1, appelees seulement si leurs premiers octets sont ceux attendus.
// ---------------------------------------------------------------------------------------------------------------
namespace temper {
constexpr uint64_t kSetLock = 0x450FBE0, kGetLock = 0x45162F0, kSetScore = 0x450FB70, kGetScore = 0x4516290;
constexpr uint8_t kSetLockHead[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x89, 0xD6, 0xE8};
constexpr uint8_t kGetLockHead[] = {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x27, 0x09, 0x62};
constexpr uint8_t kSetScoreHead[] = {0x48, 0x83, 0xEC, 0x38, 0xC5, 0xF8, 0x29, 0x74};
constexpr uint8_t kGetScoreHead[] = {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x87, 0x09, 0x62};
constexpr uint32_t kChars[] = {0x2FE5AF54u /* lucia */, 0x257E5BACu /* jason */};
constexpr int kLocked = 3;

int g_ok = -1;  // -1 pas encore verifie, 0 indisponible, 1 pret
bool g_on = false;
int g_mode[2] = {};
float g_score[2] = {};
uint64_t g_nextCheck = 0;

bool head(uint64_t rva, const uint8_t* bytes, size_t n) {
    const uint64_t a = vspawn::g_imgLo + rva;
    return readable(a, n) && memcmp(reinterpret_cast<const void*>(a), bytes, n) == 0;
}
bool ready() {
    if (g_ok < 0) {
        g_ok = getGameVersion() == vspawn::kBuild && vspawn::imageRange() && head(kSetLock, kSetLockHead, 8) &&
               head(kGetLock, kGetLockHead, 8) && head(kSetScore, kSetScoreHead, 8) && head(kGetScore, kGetScoreHead, 8);
        logf(g_ok ? "profil criminel : fonctions du jeu trouvees" : "profil criminel : fonctions du jeu introuvables, pas de verrou");
    }
    return g_ok == 1;
}
int getLock(uint32_t c) { return reinterpret_cast<int (*)(uint32_t)>(vspawn::g_imgLo + kGetLock)(c); }
void setLock(uint32_t c, int m) { reinterpret_cast<void (*)(uint32_t, int)>(vspawn::g_imgLo + kSetLock)(c, m); }
float getScore(uint32_t c) { return reinterpret_cast<float (*)(uint32_t)>(vspawn::g_imgLo + kGetScore)(c); }
void setScore(uint32_t c, float v) { reinterpret_cast<void (*)(uint32_t, float)>(vspawn::g_imgLo + kSetScore)(c, v); }

void lock() {
    if (g_on || !ready()) return;
    for (int i = 0; i < 2; ++i) {
        g_mode[i] = getLock(kChars[i]);
        g_score[i] = getScore(kChars[i]);
        setLock(kChars[i], kLocked);
    }
    g_on = true;
    logf("profil criminel verrouille (lucia %.1f, mode %d ; jason %.1f, mode %d)", g_score[0], g_mode[0], g_score[1], g_mode[1]);
}
// Le score revient a sa valeur du lancement s'il a bouge malgre le verrou.
void guard(uint64_t t) {
    if (!g_on || t < g_nextCheck) return;
    g_nextCheck = t + 500;
    for (int i = 0; i < 2; ++i) {
        const float v = getScore(kChars[i]);
        if (v != g_score[i]) {
            setScore(kChars[i], g_score[i]);
            logf("profil criminel : %s %.1f -> %.1f remis", i ? "jason" : "lucia", v, g_score[i]);
        }
    }
}
void unlock() {
    if (!g_on) return;
    for (int i = 0; i < 2; ++i) {
        if (getScore(kChars[i]) != g_score[i]) setScore(kChars[i], g_score[i]);
        setLock(kChars[i], g_mode[i]);
    }
    g_on = false;
    logf("profil criminel rendu (verrous d'avant remis)");
}
}  // namespace temper

void startMode(int zone) {
    if (g_phase != Phase::Off || zone < 0 || zone >= int(g_zones.size())) return;
    g_phase = Phase::Preparing;
    g_zone = zone;
    g_outSince = 0;
    g_overWhy.clear();
    logf("=== lancement du mode zombie : zone %s ===", g_zones[size_t(zone)].name.c_str());
    post([] {
        temper::lock();
        Ped p = me();
        g_haveReturn = exists(p);
        if (g_haveReturn) {
            g_returnPos = coords(p);
            g_returnHeading = vh::invoke<float>(id::GET_ENTITY_HEADING, p);
        }
        const Zone& z = g_zones[size_t(g_zone)];
        teleportTo(z.pos, z.heading);
        p = me();
        setNight(true);
        g_money = C.startMoney;
        g_round = 0;
        g_kills = 0;
        g_special = false;
        g_queue.clear();
        resetBonuses();
        loadBoxTextures();
        g_boxNextRound = 0;
        g_boxActive = false;
        for (Species& s : g_species) s.ok = true, s.fails = 0;
        g_owned.clear();
        g_z.clear();
        g_hpUpgrades = 0;
        g_fast = false;
        g_origMaxHp = maxHealth(p);
        g_savedMaxWanted = vh::invoke<int>(id::GET_MAX_WANTED_LEVEL);
        vh::invoke<void>(id::SET_RANDOM_TRAINS, FALSE);
        vh::invoke<void>(id::SET_RANDOM_BOATS, FALSE);
        lockTraffic(p);
        for (ZModel& m : g_models) {
            m.ok = loadModel(m.key, 5000);
            logf("modele %s (0x%016llX) : %s", m.name, (unsigned long long)m.key, m.ok ? "charge" : "PAS charge");
        }
        bool any = false;
        for (const ZModel& m : g_models) any = any || m.ok;
        if (!any) {
            for (ZModel& m : g_models) m.ok = true;  // on tentera quand meme la creation
            logf("aucun modele n'a dit charge : on essaie quand meme");
        }
        for (int i = 0; i < 3; ++i) {
            const SweepResult r = sweep(C.clearRadius, C.vehicleRadius, 40);
            logf("nettoyage de depart %d : %d PNJ, %d vehicules retires", i, r.peds, r.vehs);
            WAIT(150);
        }
        saveWeapons(p);
        stripAll(p);
        g_batHash = firstValid({0x29E48687u, 0x185AE7B8u, 0xA856495Au});
        if (g_batHash && giveWeapon(p, g_batHash, true)) {
            g_owned.push_back(g_batHash);
            logf("batte donnee (%08X)", g_batHash);
        } else {
            notify(T("Mode zombie : la batte n'a pas pu \xC3\xAAtre donn\xC3\xA9" "e (voir ZombieMode.log)", "Zombie mode: the bat could not be given (see ZombieMode.log)"));
        }
        setHealth(p, maxHealth(p));
        if (g_phase != Phase::Preparing) return;  // arrete entre-temps
        g_phase = Phase::Intermission;
        g_phaseUntil = now() + 6000;
        g_banner = T("SURVIS", "SURVIVE");
        g_bannerUntil = now() + 3000;
        g_popups.clear();
        g_overAt = g_endFxAt = g_roundFxAt = 0;
        notify(T("Survis le plus longtemps possible. F4 : boutique.", "Survive as long as you can. F4: shop."));
    });
}

void stopMode(const char* why) {
    if (g_phase == Phase::Off || g_phase == Phase::Stopping) return;
    logf("=== arret du mode zombie (%s) : manche %d, %d tues ===", why, g_round, g_kills);
    g_phase = Phase::Stopping;
    g_boxActive = false;
    releaseBoxTextures();
    for (Zombie& z : g_z)
        if (z.frozen && exists(z.ped)) vh::invoke<void>(id::FREEZE_ENTITY_POSITION, z.ped, FALSE), z.frozen = false;
    g_paused = false;
    post([] {
        deleteAllZombies();
        for (const ZModel& m : g_models) vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, m.key);
        Ped p = me();
        for (int i = 0; i < 200 && (!exists(p) || isDead(p)); ++i) {  // attendre la reapparition apres une mort
            WAIT(100);
            p = me();
        }
        WAIT(1500);
        p = me();
        releaseWorld(p);
        if (g_fast) vh::invoke<void>(id::SET_PED_MOVE_RATE_OVERRIDE, p, 1.0f);
        if (g_origMaxHp > 0 && g_hpUpgrades) {
            vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, g_origMaxHp);
            if (health(p) > g_origMaxHp) setHealth(p, g_origMaxHp);
        }
        setNight(false);
        if (g_haveReturn) {
            teleportTo(g_returnPos, g_returnHeading);  // retour la ou la partie a ete lancee
            g_haveReturn = false;
            p = me();
        }
        restoreWeapons(p);
        temper::unlock();
        g_zone = -1;
        g_outSince = 0;
        g_phase = Phase::Off;
        notify(fmt(T("Mode zombie termin\xC3\xA9 : manche %d, %d zombies tu\xC3\xA9s. Tes armes t'ont \xC3\xA9t\xC3\xA9 rendues.",
                 "Zombie mode over: round %d, %d zombies killed. Your weapons are back."), g_round, g_kills));
    });
}

// ---------------------------------------------------------------------------------------------------------------
// Boutique
// ---------------------------------------------------------------------------------------------------------------
enum class Kind { Weapon, Thrown, Ammo, Heal, MaxHp, Speed };
struct ShopItem {
    const char* fr;
    const char* en;
    int price;
    Kind kind;
    std::vector<uint32_t> cands;
    uint32_t hash = 0;
    bool resolved = false;
};
std::vector<ShopItem> g_shop = {
    {"Machette", "Machete", 500, Kind::Weapon, {0xED6E6008u}},
    {"Couteau de combat", "Combat Knife", 400, Kind::Weapon, {0x4969611Cu}},
    // Vraies armes du jeu (les objets generiques « Pistol », « SMG »... tiraient sans aucun son).
    {"Pistolet Klose K17", "Klose K17 Pistol", 600, Kind::Weapon, {0x5875B5DCu}},
    {"Pistolet Girardi ES9", "Girardi ES9 Pistol", 800, Kind::Weapon, {0x362C337Eu}},
    {"Pistolet automatique Scorpio Akulus", "Scorpio Akulus Machine Pistol", 1200, Kind::Weapon, {0xA96D4140u}},
    {"Revolver Wortham WCR1", "Wortham WCR1 Revolver", 1300, Kind::Weapon, {0x40C2BFB8u}},
    {"Pistolet-mitrailleur Vom Feuer VF5", "Vom Feuer VF5 SMG", 1600, Kind::Weapon, {0x9B877501u}},
    {"Fusil à pompe Girardi AZ1200", "Girardi AZ1200 Shotgun", 1800, Kind::Weapon, {0x2E40179Cu}},
    {"Fusil d'assaut Duke 556", "Duke 556 Assault Rifle", 2500, Kind::Weapon, {0x298D4E30u}},
    {"Fusil d'assaut Kozlov KZ-59", "Kozlov KZ-59 Assault Rifle", 2800, Kind::Weapon, {0x5DD5E66Du}},
    {"Fusil de précision Hillinger M306", "Hillinger M306 Sniper Rifle", 3000, Kind::Weapon, {0xACBF3E81u}},
    {"Mitrailleuse AdB M350", "AdB M350 Machine Gun", 4000, Kind::Weapon, {0xD1882243u}},
    {"Lance-roquettes Hauners H-AT", "Hauners H-AT Rocket Launcher", 7500, Kind::Weapon, {0x1FEF3CBDu}},
    {"Cocktails Molotov", "Molotov Cocktails", 700, Kind::Thrown, {0x517AB3F0u}},
    {"Grenades", "Grenades", 900, Kind::Thrown, {0xC24E18BFu}},
    {"Munitions (toutes les armes)", "Ammo (all weapons)", 400, Kind::Ammo, {}},
    {"Soins complets", "Full Heal", 250, Kind::Heal, {}},
    {"Santé max +50 (x3 max)", "Max Health +50 (x3 max)", 1500, Kind::MaxHp, {}},
    {"Adrénaline (vitesse +15 %)", "Adrenaline (speed +15%)", 2000, Kind::Speed, {}},
};
bool g_buying = false;
const char* itemName(const ShopItem& it) { return T(it.fr, it.en); }

bool owns(uint32_t h) { return std::find(g_owned.begin(), g_owned.end(), h) != g_owned.end(); }

// Prix affiche : une arme deja possedee se recharge a moitie prix.
int priceOf(const ShopItem& it) {
    if (it.kind == Kind::Weapon && it.hash && owns(it.hash)) return it.price / 2;
    return it.price;
}

std::string money(int v);

void buy(ShopItem& it) {
    if (!playing()) { notify(T("Lance d'abord le mode zombie pour acheter.", "Start zombie mode first to buy.")); return; }
    if (g_buying) return;
    if (it.kind == Kind::MaxHp && g_hpUpgrades >= 3) { notify(T("Sant\xC3\xA9 max d\xC3\xA9j\xC3\xA0 au plus haut.", "Max health already at its highest.")); return; }
    if (it.kind == Kind::Speed && g_fast) { notify(T("Tu as d\xC3\xA9j\xC3\xA0 l'adr\xC3\xA9naline.", "You already have adrenaline.")); return; }
    const int price = priceOf(it);
    if (g_money < price) { play(S_DENY); notify(fmt(T("Pas assez d'argent : il faut %s.", "Not enough money: you need %s."), money(price).c_str())); return; }
    g_money -= price;
    g_buying = true;
    ShopItem* item = &it;
    post([item, price] {
        const Ped p = me();
        bool ok = true;
        std::string done;
        switch (item->kind) {
        case Kind::Weapon:
        case Kind::Thrown: {
            if (!item->resolved) {
                item->resolved = true;
                for (uint32_t h : item->cands)
                    if (weaponValid(h)) { item->hash = h; break; }
            }
            if (!item->hash) { ok = false; break; }
            const bool had = owns(item->hash) && carried(p, item->hash);
            ok = giveWeapon(p, item->hash, item->kind == Kind::Weapon);
            if (ok && !owns(item->hash)) g_owned.push_back(item->hash);
            // Une arme remplacee (2 armes longues, 2 de poing, 1 de melee) n'est plus a nous.
            g_owned.erase(std::remove_if(g_owned.begin(), g_owned.end(), [&](uint32_t h) { return !carried(p, h); }), g_owned.end());
            done = fmt(had ? T("%s : recharg\xC3\xA9", "%s refilled") : T("%s : achet\xC3\xA9", "%s bought"), itemName(*item));
            break;
        }
        case Kind::Ammo:
            for (uint32_t h : g_owned)
                if (carried(p, h)) fillAmmo(p, h);
            done = T("Munitions recharg\xC3\xA9" "es", "Ammo refilled");
            break;
        case Kind::Heal:
            setHealth(p, maxHealth(p));
            done = T("Soign\xC3\xA9", "Healed");
            break;
        case Kind::MaxHp: {
            const int mx = maxHealth(p) + 50;
            vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, mx);
            setHealth(p, mx);
            ++g_hpUpgrades;
            done = fmt(T("Sant\xC3\xA9 max : %d", "Max health: %d"), mx);
            break;
        }
        case Kind::Speed:
            g_fast = true;
            done = T("Adr\xC3\xA9naline : tu cours plus vite", "Adrenaline: you run faster");
            break;
        }
        if (!ok) {
            g_money += price;
            notify(fmt(T("%s : achat impossible, argent rendu (voir ZombieMode.log)", "%s: purchase failed, money refunded (see ZombieMode.log)"), itemName(*item)));
        } else {
            notify(done);
            popup(fmt("-%d", price), 0xE05050FF);
            play(S_BUY);
        }
        g_buying = false;
    });
}

// ---------------------------------------------------------------------------------------------------------------
// Menu et HUD (calque ViceHook : coordonnees 0..1 de la fenetre, couleurs 0xRRGGBBAA)
// ---------------------------------------------------------------------------------------------------------------
bool g_menuOpen = false;
int g_page = 0;  // 0 principal, 1 boutique, 2 zones (lancer), 3 gerer les zones, 4 une zone
bool g_typing = false;  // saisie du nom d'une zone
std::string g_typed;
uint64_t g_deleteArmed = 0;

int g_sel = 0;
std::deque<DWORD> g_keys;

std::string money(int v) {
    std::string s = std::to_string(std::abs(v)), out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i && (s.size() - i) % 3 == 0) out += ' ';
        out += s[i];
    }
    if (g_en) {
        out.clear();
        for (size_t i = 0; i < s.size(); ++i) {
            if (i && (s.size() - i) % 3 == 0) out += ',';
            out += s[i];
        }
        return (v < 0 ? "-$" : "$") + out;
    }
    return (v < 0 ? "-" : "") + out + " $";
}

struct Row {
    std::string label, right;
    bool enabled = true;
    std::function<void()> act;
    std::function<void(int)> adjust;  // fleches gauche / droite
};

// ---------------------------------------------------------------------------------------------------------------
// Boite mystere : depuis le menu, 1500 $, une toutes les 5 manches au plus. Une arme au hasard, rarete ponderee ;
// tout se passe dans une animation a l'ecran.
// ---------------------------------------------------------------------------------------------------------------
struct BoxWeapon {
    const char* name;
    const char* kind;
    const char* kindEn;
    uint32_t hash;
    int tier;   // 0 ordinaire, 1 rare, 2 maudite, 3 demoniaque
    int model;  // image de l'arme : kBoxModel (une par arme, meme ordre que WLIST de tools/box-render/render.js)
};
const BoxWeapon kBox[] = {
    {"Klose K17", "Pistolet", "Pistol", 0x5875B5DCu, 0, 0},
    {"Girardi ES9", "Pistolet", "Pistol", 0x362C337Eu, 0, 8},
    {"Wortham WCR1", "Revolver", "Revolver", 0x40C2BFB8u, 0, 1},
    {"Scorpio Akulus", "Pistolet automatique", "Machine Pistol", 0xA96D4140u, 0, 9},
    {"Vom Feuer VF5", "Pistolet-mitrailleur", "Submachine Gun", 0x9B877501u, 1, 2},
    {"Girardi AZ1200", "Fusil \xC3\xA0 pompe", "Shotgun", 0x2E40179Cu, 1, 3},
    {"Duke 556", "Fusil d'assaut", "Assault Rifle", 0x298D4E30u, 1, 4},
    {"Kozlov KZ-59", "Fusil d'assaut", "Assault Rifle", 0x5DD5E66Du, 1, 10},
    {"Hillinger M306", "Fusil de pr\xC3\xA9" "cision", "Sniper Rifle", 0xACBF3E81u, 2, 11},
    {"Fairview FF-50", "Fusil de pr\xC3\xA9" "cision", "Sniper Rifle", 0xF6F083A9u, 2, 5},
    {"AdB M350", "Mitrailleuse", "Machine Gun", 0xD1882243u, 2, 6},
    {"Hauners H-AT", "Lance-roquettes", "Rocket Launcher", 0x1FEF3CBDu, 3, 7},
};
const char* const kBoxModel[] = {"pistolet", "revolver", "pm", "pompe", "assaut", "precision", "mitrailleuse", "roquettes",
                                 "pistolet_es9", "akulus", "assaut_kz59", "precision_m306"};
constexpr int kBoxModels = int(std::size(kBoxModel));
constexpr float kTierWeight[] = {10.f, 6.f, 2.6f, 1.f};
const char* const kTierName[] = {"ORDINAIRE", "RARE", "MAUDITE", "D\xC3\x89MONIAQUE"};
const char* const kTierNameEn[] = {"COMMON", "RARE", "CURSED", "DEMONIC"};
constexpr float kTierLight[4][3] = {{0.86f, 0.9f, 0.95f}, {0.5f, 0.86f, 1.f}, {0.74f, 0.5f, 1.f}, {1.f, 0.26f, 0.16f}};
constexpr uint32_t kTierText[] = {0xC9C4B8FFu, 0x7FC4DDFFu, 0xA98AD8FFu, 0xD2463AFFu};
constexpr int kBoxPrice = 1500;
// Deroulement (ms), cale sur les sons : secousses, a-coups du couvercle, coeur, revelation, tenue, fermeture.
constexpr double kBoxSpin = 6200, kBoxHold = 5000, kBoxClose = 950;
double g_boxAt = 0, g_boxNextSwap = 0, g_boxCloseAt = 0;
int g_boxPick = 0, g_boxModel = 0;
bool g_boxGiven = false;

// Images du rendu 3D (ZombieMode\boite, faites par tools\box-render) : chargees au debut d'une partie, liberees a la fin.
constexpr int kBoxFrames = 40, kBoxLoop = 12;
struct BoxTex {
    int base[kBoxFrames], light[kBoxFrames], loop[kBoxLoop], wep[kBoxModels], lum[kBoxModels], grain[4];
    bool made = false, ok = false;
} g_btex;
std::vector<int> boxTextures() {
    std::vector<int> v;
    auto add = [&](const int* a, int n) { v.insert(v.end(), a, a + n); };
    add(g_btex.base, kBoxFrames), add(g_btex.light, kBoxFrames), add(g_btex.loop, kBoxLoop);
    add(g_btex.wep, kBoxModels), add(g_btex.lum, kBoxModels), add(g_btex.grain, 4);
    return v;
}
void registerBoxWeapons() {
    for (int k = 0; k < kBoxModels; ++k) {
        g_btex.wep[k] = createTexture(fmt("ZombieMode\\boite\\arme_%s.png", kBoxModel[k]).c_str());
        g_btex.lum[k] = createTexture(fmt("ZombieMode\\boite\\arme_%s_lum.png", kBoxModel[k]).c_str());
    }
}
void loadBoxTextures() {
    if (!g_btex.made) {
        g_btex.made = true;
        auto tex = [](const std::string& f) { return createTexture(("ZombieMode\\boite\\" + f).c_str()); };
        for (int k = 0; k < kBoxFrames; ++k) g_btex.base[k] = tex(fmt("base_%02d.png", k)), g_btex.light[k] = tex(fmt("light_%02d.png", k));
        for (int k = 0; k < kBoxLoop; ++k) g_btex.loop[k] = tex(fmt("light_loop%02d.png", k));
        registerBoxWeapons();
        for (int k = 0; k < 4; ++k) g_btex.grain[k] = tex(fmt("grain_%d.png", k));
        int missing = 0;
        for (int id : boxTextures()) missing += id < 0;
        g_btex.ok = missing == 0;
        if (!g_btex.ok) logf("boite mystere : %d images manquantes dans ZombieMode\\boite (animation desactivee)", missing);
    }
    if (g_btex.ok) {
        const std::vector<int> ids = boxTextures();
        preloadTex(ids.data(), int(ids.size()));
    }
}
void releaseBoxTextures() {
    if (g_btex.ok)
        for (int id : boxTextures()) releaseTex(id);
}

// Vrais modeles des armes : tant qu'une image d'arme est encore en blocs (sans le marqueur de render.js --models),
// ZombieMode\outils\vrais-modeles.ps1 part en arriere-plan au demarrage (priorite basse, sans fenetre). Il lit les
// modeles dans le jeu du joueur et remplace les images avant la prochaine ouverture.
std::atomic<HANDLE> g_renderProcess{nullptr};
bool hasModelTag(const std::wstring& png) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, png.c_str(), L"rb") != 0 || !f) return false;
    std::string s(256, '\0');  // le tEXt est juste apres l'en-tete PNG (writePng de render.js)
    s.resize(fread(s.data(), 1, s.size(), f));
    fclose(f);
    return s.find("leonida-undead:user-model") != std::string::npos;
}
void refreshBoxWeapons() {
    HANDLE process = g_renderProcess.load();
    if (!process || g_boxActive || WaitForSingleObject(process, 0) != WAIT_OBJECT_0) return;
    g_renderProcess.store(nullptr);
    DWORD code = 1;
    GetExitCodeProcess(process, &code);
    FILETIME start{}, end{}, unused{}, kernel{}, user{};
    if (GetProcessTimes(GetCurrentProcess(), &start, &unused, &kernel, &user) &&
        GetProcessTimes(process, &unused, &end, &kernel, &user)) {
        auto ticks = [](FILETIME t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
        logf("vrais modeles : fin du rendu %.1f s apres le demarrage du processus (code %lu)",
             double(ticks(end) - ticks(start)) / 1e7, code);
    }
    CloseHandle(process);
    if (code != 0) {
        logf("vrais modeles : echec du rendu (code %lu), images conservees", code);
        return;
    }
    showNotification(g_en ? "Mystery box: the real weapon models are ready"
                          : "Bo\xC3\xAEte myst\xC3\xA8re : les vrais mod\xC3\xA8les des armes sont pr\xC3\xAAts");
    if (running() && g_btex.ok) {
        // ViceHook libere les anciens identifiants en differe. Ne pas reutiliser leur cache.
        for (int id : g_btex.wep) releaseTex(id);
        for (int id : g_btex.lum) releaseTex(id);
        registerBoxWeapons();
        preloadTex(g_btex.wep, kBoxModels);
        preloadTex(g_btex.lum, kBoxModels);
    }
}
double nowMs() {  // horloge fine pour l'animation (GetTickCount64 avance par pas de 16 ms)
    static LARGE_INTEGER f{};
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * 1000.0 / double(f.QuadPart);
}

bool owns(uint32_t h);
int boxRoundsLeft() { return std::max(0, g_boxNextRound - g_round); }

void openBox() {
    if (!playing() || g_boxActive) return;
    if (boxRoundsLeft() > 0) {
        play(S_DENY);
        notify(fmt(T("Bo\xC3\xAEte myst\xC3\xA8re : de nouveau disponible \xC3\xA0 la manche %d.", "Mystery box: available again at round %d."), g_boxNextRound));
        return;
    }
    if (g_money < kBoxPrice) {
        play(S_DENY);
        notify(fmt(T("Bo\xC3\xAEte myst\xC3\xA8re : il te manque %s.", "Mystery box: you are %s short."), money(kBoxPrice - g_money).c_str()));
        return;
    }
    refreshBoxWeapons();
    g_money -= kBoxPrice;
    g_boxNextRound = std::max(1, g_round) + 5;
    // Tirage pondere par rarete ; une arme deja possedee est retiree une fois (elle reste possible)
    float total = 0;
    for (const BoxWeapon& w : kBox) total += kTierWeight[w.tier];
    for (int tries = 0; tries < 2; ++tries) {
        float r = frand(0.f, total);
        g_boxPick = 0;
        for (int i = 0; i < int(std::size(kBox)); ++i) {
            r -= kTierWeight[kBox[i].tier];
            if (r <= 0.f) {
                g_boxPick = i;
                break;
            }
        }
        if (!owns(kBox[g_boxPick].hash)) break;
    }
    g_boxActive = true;
    g_boxGiven = false;
    g_boxAt = nowMs();
    g_boxCloseAt = 0;
    g_boxNextSwap = g_boxAt + 2350;
    g_boxModel = std::uniform_int_distribution<int>(0, kBoxModels - 1)(g_rng);
    g_menuOpen = false;
    play(S_BOX_OPEN);
    logf("boite mystere ouverte (manche %d) : tirage %s", g_round, kBox[g_boxPick].name);
}

std::vector<Row> rows() {
    std::vector<Row> r;
    if (g_page == 0) {
        switch (g_phase) {
        case Phase::Off:
            r.push_back({T("Lancer le mode zombie", "Start zombie mode"), ">", true, [] { g_page = 2; g_sel = 0; }});
            break;
        case Phase::Preparing: r.push_back({T("Préparation…", "Preparing…"), "", false, nullptr}); break;
        case Phase::Stopping: r.push_back({T("Arrêt en cours…", "Stopping…"), "", false, nullptr}); break;
        default: break;
        }
        r.push_back({T("Boutique", "Shop"), ">", true, [] { g_page = 1; g_sel = 0; }});
        if (playing()) r.push_back({T("Mes bonus", "My power-ups"), bonusCount() ? fmt("%d  >", bonusCount()) : ">", true, [] { g_page = 5; g_sel = 0; }});
        if (playing() || g_phase == Phase::GameOver)
            r.push_back({T("Arrêter le mode zombie", "Stop zombie mode"), "", true, [] { stopMode("menu"); g_menuOpen = false; }});
        if (playing()) {
            const int left = boxRoundsLeft();
            Row b{T("Bo\xC3\xAEte myst\xC3\xA8re", "Mystery box"), left > 0 ? fmt(T("manche %d", "round %d"), g_boxNextRound) : money(kBoxPrice),
                  left == 0 && g_money >= kBoxPrice, [] { openBox(); }};
            r.insert(r.begin() + (r.empty() ? 0 : 1), b);
        }
        r.push_back({T("Langue", "Language"), g_en ? "English" : "Fran\xC3\xA7" "ais", true, [] { g_en = !g_en; saveLanguage(); },
                     [](int) { g_en = !g_en; saveLanguage(); }});
        r.push_back({T("Copier ma position", "Copy my position"), "", true, [] { copyPosition(); }});
        r.push_back({T("Fermer", "Close"), "", true, [] { g_menuOpen = false; }});
    } else if (g_page == 5) {
        for (int b = 0; b < B_COUNT; ++b) {
            if (g_bonusInv[b] <= 0) continue;
            const std::string dur = kBonus[b].ms > 0 ? fmt("%.0f s", kBonus[b].ms / 1000.0) : std::string(T("imm\xC3\xA9" "diat", "instant"));
            r.push_back({fmt("%s  x%d", bonusName(b), g_bonusInv[b]), dur, playing(), [b] { useBonus(b); }});
        }
        if (r.empty()) r.push_back({T("Aucun bonus pour l'instant", "No power-ups yet"), "", false, nullptr});
        r.push_back({T("Retour", "Back"), "<", true, [] { g_page = 0; g_sel = 0; }});
    } else if (g_page == 2) {
        for (size_t i = 0; i < g_zones.size(); ++i)
            r.push_back({g_zones[i].name, fmt("%.0f m", g_zones[i].radius), g_phase == Phase::Off, [i] {
                             startMode(int(i));
                             g_menuOpen = false;
                         }});
        if (g_zones.empty()) r.push_back({T("Aucune zone (zones.txt)", "No zones (zones.txt)"), "", false, nullptr});
        r.push_back({T("Retour", "Back"), "<", true, [] { g_page = 0; g_sel = 0; }});
    } else {
        for (ShopItem& it : g_shop) {
            Row row;
            row.label = itemName(it);
            const int price = priceOf(it);
            if (it.kind == Kind::Weapon && it.hash && owns(it.hash)) row.label += T(" (munitions)", " (ammo)");
            if (it.kind == Kind::MaxHp && g_hpUpgrades >= 3) row.right = "max";
            else if (it.kind == Kind::Speed && g_fast) row.right = T("acquis", "owned");
            else row.right = money(price);
            row.enabled = playing() && g_money >= price && !g_buying;
            ShopItem* p = &it;
            row.act = [p] { buy(*p); };
            r.push_back(row);
        }
        r.push_back({T("Retour", "Back"), "<", true, [] { g_page = 0; g_sel = 0; }});
    }
    return r;
}

// Style : polices Impact (chiffres, titres) et Bahnschrift (texte), noir profond, rouge sang, or pour l'argent.
constexpr uint32_t kBlood = 0xB0141CFF, kRed = 0xD9222AFF, kOrange = 0xE8781EFF, kGold = 0xF2C230FF,
                   kBone = 0xE9E2D0FF, kGrey = 0x9A968CFF;
enum Font { F_UI = 0, F_IMPACT = 1, F_BOLD = 2, F_TEXT = 3, F_LIGHT = 4, F_SERIF = 5 };

uint32_t withAlpha(uint32_t c, float a) { return (c & 0xFFFFFF00u) | uint32_t(std::clamp(a, 0.f, 1.f) * float(c & 0xFF)); }

void txt(const std::string& s, float x, float y, float size, uint32_t c, int align, int font, bool shadow = true) {
    if (s.empty()) return;
    if (shadow) drawTextF(s.c_str(), x + size * 0.045f, y + size * 0.06f, size, withAlpha(0x000000D8, float(c & 0xFF) / 255.f), align, font);
    drawTextF(s.c_str(), x, y, size, c, align, font);
}

// Degrade horizontal d'une couleur, opacite a0 a gauche vers a1 a droite.
void hgrad(float x, float y, float w, float h, uint32_t rgb, float a0, float a1, int steps = 14) {
    for (int i = 0; i < steps; ++i) {
        const float f = (float(i) + 0.5f) / float(steps);
        const uint32_t a = uint32_t(255.f * std::clamp(a0 + (a1 - a0) * f, 0.f, 1.f));
        if (a) drawRect(x + w * float(i) / float(steps), y, w / float(steps) + 0.0006f, h, (rgb & 0xFFFFFF00u) | a);
    }
}

// Opacite d'un effet lance a `at` : montee, tenue, descente (ms). 0 quand c'est fini.
float fade(uint64_t at, uint64_t inMs, uint64_t holdMs, uint64_t outMs) {
    if (!at) return 0.f;
    const uint64_t age = now() - at;
    if (age < inMs) return float(age) / float(inMs);
    if (age < inMs + holdMs) return 1.f;
    if (age < inMs + holdMs + outMs) return 1.f - float(age - inMs - holdMs) / float(outMs);
    return 0.f;
}

void drawMenu() {
    const std::vector<Row> r = rows();
    if (g_sel >= int(r.size())) g_sel = int(r.size()) - 1;
    if (g_sel < 0) g_sel = 0;
    const float x = 0.035f, w = 0.27f, rowH = 0.034f;
    float y = 0.22f;
    hgrad(x, y, w, 0.07f, 0x000000FF, 0.95f, 0.82f);
    drawRect(x, y, 0.004f, 0.07f, kRed);
    txt(T("MODE ZOMBIE", "ZOMBIE MODE"), x + 0.016f, y + 0.009f, 0.046f, kRed, 0, F_IMPACT);
    if (running()) txt(money(g_money), x + w - 0.01f, y + 0.022f, 0.026f, kGold, 2, F_BOLD);
    y += 0.07f;
    drawRect(x, y, w, 0.0025f, kBlood);
    y += 0.0025f;
    drawRect(x, y, w, 0.03f, 0x050505E8);
    txt(g_page == 0   ? "MENU"
        : g_page == 1 ? T("BOUTIQUE", "SHOP")
        : g_page == 2 ? T("CHOIX DE LA ZONE", "CHOOSE A ZONE")
        : g_page == 3 ? T("G\xC3\x89RER LES ZONES", "MANAGE ZONES")
        : g_page == 5 ? T("MES BONUS", "MY POWER-UPS")
                      : (g_edit >= 0 && g_edit < int(g_zones.size()) ? g_zones[size_t(g_edit)].name : std::string("ZONE")),
        x + 0.016f, y + 0.006f, 0.019f, kGrey, 0, F_BOLD, false);
    if (g_page == 1) txt(T("PRIX", "PRICE"), x + w - 0.012f, y + 0.006f, 0.019f, kGrey, 2, F_BOLD, false);
    y += 0.03f;
    for (int i = 0; i < int(r.size()); ++i) {
        const bool sel = i == g_sel;
        drawRect(x, y, w, rowH, sel ? 0x4A080CEE : (i % 2 ? 0x0B0B0BDE : 0x101010DE));
        if (sel) {
            drawRect(x, y, 0.004f, rowH, kRed);
            hgrad(x + 0.004f, y, w * 0.6f, rowH, 0xC81E26FF, 0.32f, 0.f);
        }
        const uint32_t col = !r[i].enabled ? 0x6E6A64FF : sel ? 0xFFFFFFFF : kBone;
        txt(r[i].label, x + 0.016f, y + 0.0065f, 0.021f, col, 0, F_TEXT, false);
        if (!r[i].right.empty()) {
            const bool price = (r[i].right[0] >= '0' && r[i].right[0] <= '9') || r[i].right[0] == '$';
            const uint32_t rc = r[i].adjust ? (sel ? kGold : kBone) : price ? (r[i].enabled ? kGold : 0xA83A3AFF) : kGrey;
            txt(r[i].right, x + w - 0.012f, y + 0.0065f, 0.021f, rc, 2, F_BOLD, false);
        }
        y += rowH;
    }
    drawRect(x, y, w, 0.028f, 0x050505E8);
    drawRect(x, y, w, 0.0015f, 0xFFFFFF18);
    const bool adj = g_sel >= 0 && g_sel < int(r.size()) && r[size_t(g_sel)].adjust;
    txt(g_typing ? T("Tape le nom      Entr\xC3\xA9" "e  valider      \xC3\x89" "chap  annuler", "Type the name      Enter  confirm      Esc  cancel")
        : adj    ? T("\xE2\x86\x90\xE2\x86\x92  r\xC3\xA9gler      \xE2\x86\x91\xE2\x86\x93  choisir", "\xE2\x86\x90\xE2\x86\x92  change      \xE2\x86\x91\xE2\x86\x93  select")
                 : T("\xE2\x86\x91\xE2\x86\x93  choisir      Entr\xC3\xA9" "e  valider      Retour  revenir", "\xE2\x86\x91\xE2\x86\x93  select      Enter  confirm      Backspace  back"),
        x + w / 2, y + 0.007f, 0.0155f, kGrey, 1, F_TEXT, false);
}

void drawVignette(float intensity) {
    const float th = 0.011f, ax = 0.5625f;  // 16/9
    for (int i = 0; i < 10; ++i) {
        const uint32_t c = 0x8C0000FF & 0xFFFFFF00u;
        const uint32_t a = uint32_t(255.f * std::clamp(intensity * 0.6f * (1.f - float(i) / 10.f), 0.f, 1.f));
        if (!a) continue;
        drawRect(0, float(i) * th, 1, th, c | a);
        drawRect(0, 1.f - float(i + 1) * th, 1, th, c | a);
        drawRect(float(i) * th * ax, 0, th * ax, 1, c | a);
        drawRect(1.f - float(i + 1) * th * ax, 0, th * ax, 1, c | a);
    }
}

void drawHud() {
    if (!running()) return;
    const uint64_t t = now();
    const Ped pl = me();
    if (playing() && exists(pl)) {  // sang sur les bords quand la vie est basse
        const int mx = std::max(1, maxHealth(pl));
        const float ratio = float(health(pl)) / float(mx);
        if (ratio > 0.f && ratio < 0.45f)
            drawVignette((0.45f - ratio) / 0.45f * (0.75f + 0.25f * std::sin(float(t % 100000) / 180.f)));
    }

    // Manche : en haut a gauche
    const float x = 0.028f, y = 0.03f;
    const bool special = g_special && g_round > 0;
    if (g_round > 0) {
        uint32_t numCol = special ? kOrange : kBlood;
        if (g_roundFxAt && t - g_roundFxAt < 3000 && std::sin(float(t - g_roundFxAt) / 70.f) > 0.f) numCol = 0xF4EFE6FF;
        txt(T("MANCHE", "ROUND"), x + 0.003f, y, 0.02f, kGrey, 0, F_BOLD);
        txt(std::to_string(g_round), x, y + 0.012f, 0.105f, numCol, 0, F_IMPACT);
        const float y2 = y + 0.135f;
        if (g_phase == Phase::Wave) {
            const int left = g_toSpawn + aliveCount();
            txt(fmt(special ? T("%d B\xC3\x8A" "TE%s", "%d BEAST%s") : "%d ZOMBIE%s", left, left > 1 ? "S" : ""), x + 0.003f, y2, 0.024f, kBone, 0, F_BOLD);
            if (special) txt(specialName(tierOf(g_round)), x + 0.003f, y2 + 0.028f, 0.02f, kOrange, 0, F_BOLD);
        } else if (g_phase == Phase::Intermission) {
            const int s = int((g_phaseUntil > t ? g_phaseUntil - t : 0) / 1000) + 1;
            txt(fmt(T("PROCHAINE MANCHE  %d", "NEXT ROUND  %d"), s), x + 0.003f, y2, 0.022f, kBone, 0, F_BOLD);
        }
    } else if (g_phase == Phase::Preparing || g_phase == Phase::Intermission) {
        txt(T("PR\xC3\x89PARATION", "GET READY"), x + 0.003f, y, 0.024f, kGrey, 0, F_BOLD);
    }

    // Argent : en bas a droite, avec les gains qui montent
    static float shown = 0.f;
    shown += (float(g_money) - shown) * 0.18f;
    if (std::fabs(float(g_money) - shown) < 1.f) shown = float(g_money);
    const float mx = 0.975f, my = 0.865f;
    hgrad(mx - 0.2f, my - 0.006f, 0.205f, 0.064f, 0x000000FF, 0.f, 0.62f);
    drawRect(mx + 0.002f, my - 0.006f, 0.003f, 0.064f, kRed);
    txt(T("ARGENT", "CASH"), mx - 0.004f, my, 0.017f, kGrey, 2, F_BOLD);
    txt(money(int(shown + 0.5f)), mx - 0.004f, my + 0.013f, 0.04f, kBone, 2, F_BOLD);
    for (const Popup& p : g_popups) {
        const uint64_t age = t - p.at;
        if (age >= 1400) continue;
        const float f = float(age) / 1400.f;
        txt(p.text, mx - 0.03f + p.dx, my - 0.03f - 0.07f * f, 0.03f, withAlpha(p.color, f < 0.65f ? 1.f : (1.f - f) / 0.35f), 2, F_BOLD);
    }
    g_popups.erase(std::remove_if(g_popups.begin(), g_popups.end(), [&](const Popup& p) { return t - p.at >= 1400; }), g_popups.end());

    // Bonus gagne : annonce au centre
    if (const float a = fade(g_bonusFxAt, 180, 2200, 700); a > 0.f) {
        const float pop = 1.f + 0.25f * std::max(0.f, 1.f - float(t - g_bonusFxAt) / 220.f);
        hgrad(0.33f, 0.6f, 0.17f, 0.085f, 0x000000FF, 0.f, 0.7f * a);
        hgrad(0.5f, 0.6f, 0.17f, 0.085f, 0x000000FF, 0.7f * a, 0.f);
        txt(T("BONUS", "POWER-UP"), 0.5f, 0.606f, 0.02f, withAlpha(kGrey, a), 1, F_BOLD);
        txt(bonusName(g_bonusFx), 0.5f, 0.626f, 0.038f * pop, withAlpha(kToxic, a), 1, F_IMPACT);
        txt(fmt(T("F4  \xE2\x80\xBA  Mes bonus  (%d)", "F4  \xE2\x80\xBA  My power-ups  (%d)"), g_bonusInv[g_bonusFx]), 0.5f, 0.668f, 0.016f, withAlpha(kBone, 0.8f * a), 1, F_TEXT);
    }
    // Bonus en cours : a gauche, temps restant
    {
        float by = 0.255f;
        for (int b = 0; b < B_COUNT; ++b) {
            if (!bonusOn(BonusId(b))) continue;
            const float k = float(g_bonusLeft[b] / kBonus[b].ms);
            const int s = int((g_bonusLeft[b] + 999.0) / 1000.0);
            const bool blink = s <= 5 && std::sin(float(t % 100000) / 90.f) < 0.f;
            const uint32_t col = blink ? withAlpha(kToxic, 0.35f) : kToxic;
            hgrad(x, by, 0.19f, 0.05f, 0x000000FF, 0.7f, 0.f);
            drawRect(x, by, 0.003f, 0.05f, col);
            txt(bonusName(b), x + 0.01f, by + 0.005f, 0.02f, col, 0, F_BOLD);
            txt(fmt("%d s", s), x + 0.17f, by + 0.004f, 0.022f, kBone, 2, F_BOLD);
            drawRect(x + 0.01f, by + 0.036f, 0.16f, 0.004f, 0xFFFFFF22u);
            drawRect(x + 0.01f, by + 0.036f, 0.16f * k, 0.004f, col);
            by += 0.058f;
        }
    }


    // Annonces au centre
    if (const float a = fade(g_roundFxAt, 350, 2300, 900); a > 0.f) {
        txt(special ? specialName(tierOf(g_round)) : T("MANCHE", "ROUND"), 0.5f, 0.24f, 0.036f, withAlpha(special ? kOrange : kBone, a), 1, F_BOLD);
        txt(std::to_string(g_round), 0.5f, 0.275f, 0.17f, withAlpha(special ? kOrange : kBlood, a), 1, F_IMPACT);
    } else if (const float b = fade(g_endFxAt, 300, 1900, 800); b > 0.f) {
        txt(fmt(T("MANCHE %d TERMIN\xC3\x89" "E", "ROUND %d COMPLETE"), g_round), 0.5f, 0.27f, 0.05f, withAlpha(kBone, b), 1, F_IMPACT);
        txt(T("PRIME  +", "REWARD  +") + money(g_endBonus), 0.5f, 0.345f, 0.028f, withAlpha(0x7CE07CFF, b), 1, F_BOLD);
    } else if (t < g_bannerUntil) {
        const float c = std::min(1.f, float(g_bannerUntil - t) / 600.f);
        txt(g_banner, 0.5f, 0.26f, 0.13f, withAlpha(kBlood, c), 1, F_IMPACT);
    }

    // Message en bas au centre
    if (const float a = fade(g_msgAt, 150, 3200, 600); a > 0.f && !g_msg.empty()) {
        hgrad(0.28f, 0.795f, 0.22f, 0.042f, 0x000000FF, 0.f, 0.72f * a);
        hgrad(0.50f, 0.795f, 0.22f, 0.042f, 0x000000FF, 0.72f * a, 0.f);
        txt(g_msg, 0.5f, 0.803f, 0.023f, withAlpha(kBone, a), 1, F_TEXT);
    }

    // Fin de partie
    if (g_phase == Phase::GameOver && g_overAt) {
        const float a = std::min(1.f, float(t - g_overAt) / 1200.f);
        drawRect(0, 0, 1, 1, withAlpha(0x000000C8, a));
        txt(T("PARTIE TERMIN\xC3\x89" "E", "GAME OVER"), 0.5f, 0.29f, 0.1f, withAlpha(kRed, a), 1, F_IMPACT);
        if (!g_overWhy.empty()) txt(g_overWhy, 0.5f, 0.385f, 0.03f, withAlpha(kOrange, a), 1, F_BOLD);
        txt(fmt(T("Tu as tenu jusqu'\xC3\xA0 la manche %d", "You held out until round %d"), g_round), 0.5f, 0.42f, 0.034f, withAlpha(kBone, a), 1, F_TEXT);
        txt(fmt(T("%d \xC3\xA9limin\xC3\xA9s    \xC2\xB7    %s", "%d killed    \xC2\xB7    %s"), g_kills, money(g_money).c_str()), 0.5f, 0.47f, 0.026f, withAlpha(kGrey, a), 1, F_TEXT);
    }

    // Hors de la zone : compte a rebours
    if (playing() && g_outSince) {
        const uint64_t gone = std::min(kOutMs, t - g_outSince);
        const int left = int((kOutMs - gone + 999) / 1000);
        drawVignette(0.8f + 0.2f * std::sin(float(t % 100000) / 120.f));
        hgrad(0.5f, 0.235f, 0.26f, 0.2f, 0x000000FF, 0.6f, 0.f);
        txt(T("RETOURNE DANS LA ZONE", "GET BACK IN THE ZONE"), 0.5f, 0.24f, 0.042f, kRed, 1, F_IMPACT);
        txt(fmt("%d", left), 0.5f, 0.29f, 0.1f, left <= 5 ? kRed : kBone, 1, F_IMPACT);
        txt(T("sinon la partie est perdue", "or the game is lost"), 0.5f, 0.405f, 0.022f, kGrey, 1, F_TEXT);
    }

    // Teleportation : ecran noir le temps que le decor charge
    if (g_loading) {
        drawRect(0, 0, 1, 1, 0x000000FF);
        txt(g_phase == Phase::Stopping ? T("RETOUR", "RETURNING") : T("CHARGEMENT DE LA ZONE", "LOADING ZONE"), 0.5f, 0.44f, 0.05f, kRed, 1, F_IMPACT);
        if (g_zone >= 0 && g_phase != Phase::Stopping) txt(g_zones[size_t(g_zone)].name, 0.5f, 0.51f, 0.028f, kBone, 1, F_TEXT);
    }
}

void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDownBefore, BOOL isUpNow) {
    if (isUpNow || g_keys.size() >= 32) return;
    if (!wasDownBefore) g_keys.push_back(key);
    else if (key == VK_LEFT || key == VK_RIGHT || key == VK_NUMPAD4 || key == VK_NUMPAD6) g_keys.push_back(key | 0x10000);  // maintenue
}

void handleKeys() {
    while (!g_keys.empty()) {
        DWORD k = g_keys.front();
        g_keys.pop_front();
        const bool repeat = (k & 0x10000) != 0;
        k &= 0xFFFF;
        if (g_boxActive) {  // animation de la boite : Entree / Echap / Retour ferment une fois l'arme sortie
            if (!repeat && (k == VK_RETURN || k == VK_ESCAPE || k == VK_BACK || k == VK_GAMEPAD_A || k == VK_GAMEPAD_B)) closeBox();
            continue;
        }
        if (g_typing && g_menuOpen) {  // saisie du nom de la zone
            if (repeat) continue;
            if (k == VK_RETURN) {
                g_typing = false;
                std::string name = trimmed(g_typed);
                for (char& ch : name)
                    if (ch == '|') ch = '/';
                if (!name.empty() && g_edit >= 0 && g_edit < int(g_zones.size())) {
                    g_zones[size_t(g_edit)].name = name;
                    zonesChanged();
                }
                play(S_SELECT);
            } else if (k == VK_ESCAPE) {
                g_typing = false;
            } else if (k == VK_BACK) {
                while (!g_typed.empty() && (g_typed.back() & 0xC0) == 0x80) g_typed.pop_back();
                if (!g_typed.empty()) g_typed.pop_back();
            } else if (g_typed.size() < 40) {
                BYTE ks[256] = {};
                if (GetAsyncKeyState(VK_SHIFT) & 0x8000) ks[VK_SHIFT] = 0x80;
                if (GetKeyState(VK_CAPITAL) & 1) ks[VK_CAPITAL] = 1;
                if ((GetAsyncKeyState(VK_RMENU) & 0x8000)) ks[VK_CONTROL] = ks[VK_MENU] = 0x80;  // Alt Gr
                wchar_t wc[4] = {};
                const int n = ToUnicodeEx(k, MapVirtualKeyW(k, MAPVK_VK_TO_VSC), ks, wc, 4, 4, GetKeyboardLayout(0));
                if (n == 1 && wc[0] >= 32) {
                    char u[8] = {};
                    const int len = WideCharToMultiByte(CP_UTF8, 0, wc, 1, u, sizeof(u), nullptr, nullptr);
                    g_typed.append(u, size_t(std::max(0, len)));
                }
            }
            continue;
        }
        if (int(k) == C.openKey) {
            g_menuOpen = !g_menuOpen;
            play(S_MOVE);
            g_page = 0;
            g_sel = 0;
            continue;
        }
        if (!g_menuOpen) continue;
        std::vector<Row> r = rows();
        const int n = int(r.size());
        const bool lr = k == VK_LEFT || k == VK_RIGHT || k == VK_NUMPAD4 || k == VK_NUMPAD6;
        if (lr && g_sel >= 0 && g_sel < n && r[size_t(g_sel)].adjust) {
            r[size_t(g_sel)].adjust(k == VK_RIGHT || k == VK_NUMPAD6 ? 1 : -1);
            if (!repeat) play(S_MOVE);
            continue;
        }
        if (repeat) continue;
        if (k == VK_UP || k == VK_NUMPAD8 || k == VK_GAMEPAD_DPAD_UP) g_sel = (g_sel + n - 1) % n, play(S_MOVE);
        else if (k == VK_DOWN || k == VK_NUMPAD2 || k == VK_GAMEPAD_DPAD_DOWN) g_sel = (g_sel + 1) % n, play(S_MOVE);
        else if (k == VK_RETURN || k == VK_NUMPAD5 || k == VK_RIGHT || k == VK_GAMEPAD_A) {
            if (g_sel < n && r[g_sel].act && (r[g_sel].enabled || g_page == 1)) play(S_SELECT), r[g_sel].act();  // en boutique, le refus explique pourquoi
        } else if (k == VK_BACK || k == VK_NUMPAD0 || k == VK_LEFT || k == VK_GAMEPAD_B || k == VK_ESCAPE) {
            if (g_page == 4) {
                g_page = 3;
                g_sel = 0;
            } else if (g_page != 0) {
                g_page = 0;
                g_sel = 0;
            } else {
                g_menuOpen = false;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Fibres
// ---------------------------------------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------------------------
// Cercle de la zone sur la minimap et la carte : une zone ronde du jeu (blip_style_area, vu en jeu le 2026-12-11) ;
// un anneau de petits points rouges seulement si le jeu refusait la zone ronde. Montre pendant la partie et dans l'editeur de zone.
// ---------------------------------------------------------------------------------------------------------------
std::vector<int> g_ringBlips;
int g_areaBlip = 0;
int g_shownZone = -2;
Vector3 g_shownPos;
float g_shownRadius = 0.f;
uint64_t g_ringBuiltAt = 0;

void removeZoneBlips() {
    for (int& b : g_ringBlips) removeBlip(b);
    g_ringBlips.clear();
    removeBlip(g_areaBlip);
    g_shownZone = -2;
}

void addZoneBlips(const Zone& z) {
    static const uint32_t kDot = joaat("blip_style_heat_vehicle");  // rouge, comme les zombies
    static const uint32_t kDotIcon = joaat("blip_npc");
    static int areaStyle = -1;  // style de zone ronde qui a marche (index), -2 aucun
    static const char* kArea[] = {"blip_style_area", "blip_style_radius", "blip_style_search_area", "blip_style_mission_area",
                                  "blip_style_objective_area", "blip_style_wanted_area", "blip_style_investigation",
                                  "blip_style_heat_vehicle", "blip_style_objective"};
    if (areaStyle != -2) {
        for (int i = areaStyle >= 0 ? areaStyle : 0; i < int(std::size(kArea)); ++i) {
            const int b = vh::invoke<int>(id::BLIP_ADD_FOR_RADIUS, joaat(kArea[i]), z.pos, z.radius, FALSE);
            if (b != 0 && b != -1 && vh::invoke<bool>(id::DOES_BLIP_EXIST, b)) {
                g_areaBlip = b;
                if (areaStyle != i) logf("zone : cercle du jeu cree avec %s (blip %d)", kArea[i], b);
                areaStyle = i;
                break;
            }
            if (areaStyle >= 0) break;
        }
        if (!g_areaBlip && areaStyle < 0) {
            areaStyle = -2;
            logf("zone : aucun style de cercle du jeu accepte, anneau de points seulement");
        }
    }
    if (g_areaBlip) return;  // le cercle du jeu suffit : pas de points
    const int n = std::clamp(int(6.2831853f * z.radius / 12.f), 24, 72);
    for (int i = 0; i < n; ++i) {
        const float a = 6.2831853f * float(i) / float(n);
        const Vector3 p{z.pos.x + z.radius * std::cos(a), z.pos.y + z.radius * std::sin(a), z.pos.z};
        const int b = vh::invoke<int>(id::BLIP_ADD_FOR_COORDS, kDot, p);
        if (b == 0 || b == -1) continue;
        vh::invoke<void>(id::SET_BLIP_SPRITE, b, kDotIcon, FALSE);
        vh::invoke<uint64_t>(id::SET_BLIP_SCALE, b, 0.45f);
        g_ringBlips.push_back(b);
    }
    static int logs = 0;
    if (logs < 3) ++logs, logf("zone : anneau de %zu points (rayon %.0f m)", g_ringBlips.size(), z.radius);
}

// Chaque image : quelle zone montrer (partie en cours, sinon zone ouverte dans l'editeur) ; refait si elle change.
void updateZoneBlips() {
    int want = -1;
    if (g_zone >= 0 && running() && g_phase != Phase::Stopping) want = g_zone;
    else if (!running() && g_menuOpen && g_page == 4 && g_edit >= 0 && g_edit < int(g_zones.size())) want = g_edit;
    if (want < 0) {
        if (g_shownZone != -2) removeZoneBlips();
        return;
    }
    const Zone& z = g_zones[size_t(want)];
    const bool same = want == g_shownZone && z.radius == g_shownRadius && z.pos.x == g_shownPos.x && z.pos.y == g_shownPos.y;
    if (same || now() - g_ringBuiltAt < 250) return;  // pendant un reglage, pas plus de 4 fois par seconde
    removeZoneBlips();
    addZoneBlips(z);
    g_shownZone = want;
    g_shownRadius = z.radius;
    g_shownPos = z.pos;
    g_ringBuiltAt = now();
}

// ---------------------------------------------------------------------------------------------------------------
// Pause : menu F4 ou boite mystere ouverts pendant une partie. Zombies figes (position bloquee, taches effacees),
// aucune apparition, minuteries (entre-manches, sortie de zone, apparitions) arretees.
// ---------------------------------------------------------------------------------------------------------------
void updatePause(uint64_t t) {
    static uint64_t last = 0;
    const uint64_t dt = last ? t - last : 0;
    last = t;
    const bool want = playing() && (g_menuOpen || g_boxActive);
    if (want) {
        if (g_phase == Phase::Intermission) g_phaseUntil += dt;
        if (g_outSince) g_outSince += dt;
        g_nextSpawn += dt;
        for (Zombie& z : g_z)
            if (!z.dead && !z.frozen && exists(z.ped)) {
                vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, z.ped, FALSE, FALSE);
                vh::invoke<void>(id::FREEZE_ENTITY_POSITION, z.ped, TRUE);
                z.frozen = true;
            }
    } else if (g_paused) {
        for (Zombie& z : g_z)
            if (z.frozen) {
                if (exists(z.ped)) vh::invoke<void>(id::FREEZE_ENTITY_POSITION, z.ped, FALSE);
                z.frozen = false;
                z.engaged = false;  // repart a l'attaque tout de suite
                z.nextTask = 0;
            }
    }
    if (want != g_paused) logf(want ? "pause : zombies figes" : "pause terminee");
    g_paused = want;
}

// ---------------------------------------------------------------------------------------------------------------
// Boite mystere : deroulement et animation
// ---------------------------------------------------------------------------------------------------------------
// Scene 3D pre-calculee (tools\box-render\render.js) : base_XX = la scene sous la lune, couvercle a l'angle XX ;
// light_XX / light_loopXX = la seule lumiere de la boite, ajoutee en direct (teinte, intensite, scintillement) ;
// arme_<type> = la silhouette qui flotte. Meme logique que l'apercu HTML (apercu-boite-mystere\index.html).
float bhash(double i) {
    const double s = std::sin(i * 12.9898 + 78.233) * 43758.5453;
    return float(s - std::floor(s));
}
float bclamp(float v, float a, float b) { return std::clamp(v, a, b); }
float easeOut(float x) { return 1.f - (1.f - x) * (1.f - x) * (1.f - x); }
float easeInOut(float x) { return x < 0.5f ? 4.f * x * x * x : 1.f - std::pow(-2.f * x + 2.f, 3.f) / 2.f; }
constexpr float kPi = 3.14159265f;
constexpr float kRattles[] = {350.f, 700.f, 1050.f};
constexpr float kJerks[3][3] = {{1300.f, 170.f, 22.f}, {1700.f, 210.f, 48.f}, {2150.f, 380.f, 100.f}};
const std::vector<float>& boxBeats() {
    static const std::vector<float> b = [] {
        std::vector<float> v;
        float t = 4600.f, gap = 620.f;
        while (t < float(kBoxSpin) - 50.f) v.push_back(t), v.push_back(t + 160.f), t += gap, gap *= 0.86f;
        return v;
    }();
    return b;
}

void giveBoxWeapon() {
    const BoxWeapon w = kBox[g_boxPick];
    post([w] {
        const Ped p = me();
        if (!exists(p)) return;
        if (giveWeapon(p, w.hash, true)) {
            if (!owns(w.hash)) g_owned.push_back(w.hash);
            logf("boite mystere : %s donnee", w.name);
        } else {
            logf("boite mystere : %s n'a pas pu etre donnee", w.name);
            notify(fmt(T("%s n'a pas pu \xC3\xAAtre donn\xC3\xA9" "e (voir ZombieMode.log).", "%s could not be given (see ZombieMode.log)."), w.name));
        }
    });
}

void closeBox() {  // Entree : on prend l'arme, le couvercle claque
    if (!g_boxActive || g_boxCloseAt > 0 || !g_boxGiven) return;
    g_boxCloseAt = nowMs();
    play(S_BOX_CLOSE);
}

void updateBox(double t) {
    if (!g_boxActive) return;
    if (!g_btex.ok) {  // images absentes : l'arme sans l'animation
        g_boxGiven = true;
        giveBoxWeapon();
        g_boxActive = false;
        return;
    }
    const double e = t - g_boxAt;
    if (g_boxCloseAt > 0 && t - g_boxCloseAt > kBoxClose) { g_boxActive = false; return; }
    if (g_boxCloseAt <= 0 && g_boxGiven && e > kBoxSpin + kBoxHold) closeBox();
    if (e < kBoxSpin && t >= g_boxNextSwap) {  // les armes defilent de plus en plus lentement
        const float k = float(e / kBoxSpin), gap = 70.f + 470.f * std::pow(k, 2.4f);
        if (e + gap >= kBoxSpin) g_boxModel = kBox[g_boxPick].model;
        else {
            int m = g_boxModel;
            while (m == g_boxModel) m = std::uniform_int_distribution<int>(0, kBoxModels - 1)(g_rng);
            g_boxModel = m;
        }
        g_boxNextSwap = t + gap;
        playVol(S_BOX_TICK, 0.25f + 0.45f * k);
    }
    if (e >= kBoxSpin && !g_boxGiven) {
        g_boxGiven = true;
        g_boxModel = kBox[g_boxPick].model;
        play(S_BOX_WEAPON);
        giveBoxWeapon();
    }
}

float lidAngle(float e, float c) {
    if (c >= 0) { const float k = bclamp(c / 260.f, 0, 1); return 0.6f + 99.4f * (1.f - k * k); }  // retombe d'un coup
    float a = 0.6f;
    for (float r : kRattles)
        if (e >= r && e < r + 170.f) a = std::max(a, 0.6f + 2.8f * std::sin(kPi * (e - r) / 170.f));
    float from = 0.6f, cur = 0.6f;
    for (const auto& j : kJerks) {
        if (e < j[0]) break;
        cur = from + (j[2] - from) * easeOut(bclamp((e - j[0]) / j[1], 0, 1));
        from = j[2];
    }
    if (e > 1300.f && e < 2150.f) cur += 0.7f * std::sin(e * 0.09f);  // il tremble entre deux a-coups
    const float b = e - 2530.f;
    if (b > 0 && b < 340.f) cur -= 7.f * std::sin(kPi * b / 340.f) * (1.f - b / 340.f);  // rebond
    return bclamp(std::max(a, cur), 0.6f, 100.f);
}
float boxFlicker(float e, float rare) {  // ampoule qui faiblit par instants
    const double q = std::floor(double(e) / 70.0);
    const float r = bhash(q);
    if (r < rare * 0.4f) return 0.3f;
    if (r < rare) return 0.65f;
    return 0.9f + 0.1f * bhash(q + 3);
}
float boxShake(float e, float c) {  // en pixels d'une image de 720 de haut
    float s = 0;
    for (float r : kRattles)
        if (e >= r && e < r + 220.f) s = std::max(s, 4.f * (1.f - (e - r) / 220.f));
    for (const auto& j : kJerks)
        if (e >= j[0] && e < j[0] + 200.f) s = std::max(s, 3.5f * (1.f - (e - j[0]) / 200.f));
    const float sp = float(kBoxSpin);
    if (e >= sp && e < sp + 700.f) s = std::max(s, 9.f * (1.f - (e - sp) / 700.f));
    for (float b : boxBeats())
        if (e >= b && e < b + 110.f) s = std::max(s, 1.2f);
    if (c >= 230.f && c < 650.f) s = std::max(s, 8.f * (1.f - (c - 230.f) / 420.f));
    return s;
}

struct BoxCam { float x, y, s; };  // ou poser une image plein ecran : decalage + agrandissement
uint32_t boxTint(const float* tint, float strength) {
    auto b = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    return b(tint[0]) << 24 | b(tint[1]) << 16 | b(tint[2]) << 8 | uint32_t(std::clamp(strength * 128.f, 0.f, 255.f));
}
void boxLight(const int* arr, int n, float k, bool wrap, const float* tint, float I, const BoxCam& c, float dy, float alpha) {
    if (I * alpha <= 0.003f) return;
    const float fl = std::floor(k);
    const int a = ((int(fl) % n) + n) % n, b = wrap ? (a + 1) % n : std::min(a + 1, n - 1);
    const float f = b == a ? 0.f : k - fl;
    drawImageGlow(arr[a], c.x, c.y + dy * c.s, c.s, c.s, boxTint(tint, I * alpha * (1.f - f)));
    if (f > 0.01f) drawImageGlow(arr[b], c.x, c.y + dy * c.s, c.s, c.s, boxTint(tint, I * alpha * f));
}

// Majuscules (y compris a, e accentues) et lettres espacees d'une espace fine.
std::string spacedUpper(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (!out.empty()) out += "\xE2\x80\x8A";
        const unsigned char ch = static_cast<unsigned char>(s[i]);
        if (ch == 0xC3 && i + 1 < s.size()) {
            unsigned char n = static_cast<unsigned char>(s[i + 1]);
            if (n >= 0xA0 && n <= 0xBE && n != 0xB7) n = static_cast<unsigned char>(n - 0x20);
            out += char(ch), out += char(n), ++i;
        } else if (ch < 0x80) out += char(std::toupper(ch));
        else out += char(ch);
    }
    return out;
}
void drawBoxTitle(float r, float c, int tier, float lb) {
    float a = bclamp((r - 350.f) / 900.f, 0, 1);
    if (c >= 0) a *= bclamp(1.f - c / 250.f, 0, 1);
    if (a <= 0) return;
    const BoxWeapon& w = kBox[g_boxPick];
    const float x = 0.075f, dy = (1.f - easeOut(a)) * 8.f / 720.f;
    txt(spacedUpper(T(kTierName[tier], kTierNameEn[tier])), x, 0.364f + dy, 0.018f, withAlpha(kTierText[tier], a), 0, F_TEXT);
    drawRect(x, 0.392f + dy, 46.f / 1280.f, 1.f / 720.f, withAlpha(0xC9C4B8FFu, 0.35f * a));
    txt(w.name, x - 2.f / 1280.f, 0.407f + dy, 0.064f, withAlpha(0xE4DDCCFFu, a), 0, F_SERIF);
    txt(spacedUpper(T(w.kind, w.kindEn)), x, 0.484f + dy, 0.0195f, withAlpha(0x8A8478FFu, a), 0, F_LIGHT);
    const float h = bclamp((r - 1500.f) / 600.f, 0, 1) * a;
    if (h > 0)
        txt(g_en ? spacedUpper("Enter") + "      take the weapon" : spacedUpper("Entr\xC3\xA9" "e") + "      prendre l\xE2\x80\x99" "arme", 0.5f, 1.f - lb / 2.f - 0.0105f, 0.018f,
            withAlpha(0x77716AFFu, h), 1, F_TEXT, false);
}

void drawBox(double t) {
    if (!g_boxActive || !g_btex.ok) return;
    const float e = float(t - g_boxAt), c = g_boxCloseAt > 0 ? float(t - g_boxCloseAt) : -1.f, sp = float(kBoxSpin);
    const int tier = kBox[g_boxPick].tier;
    const float ang = lidAngle(e, c), ki = (ang - 0.6f) / 99.4f * float(kBoxFrames - 1);
    const bool settled = e > 2900.f && c < 0;
    // intensite de la lumiere : filet qui vacille, eclats aux secousses, ouverture, battements de coeur
    float I;
    if (e < 1300.f) {
        I = (0.32f + 0.1f * std::sin(e * 0.013f)) * boxFlicker(e, 0.25f);
        for (float r : kRattles)
            if (e >= r) I += 0.55f * std::exp(-(e - r) / 160.f);
    } else {
        I = (0.5f + 0.45f * bclamp((ang - 0.6f) / 99.4f, 0, 1)) * boxFlicker(e, 0.05f);
        for (float b : boxBeats())
            if (e >= b) I += 0.22f * std::exp(-(e - b) / 150.f);
        I += 0.04f * std::sin(e * 0.0021f);
    }
    float tint[3] = {0.8f, 0.9f, 1.f};
    if (e >= sp) {  // revelation : la lumiere enfle et prend la couleur de la rarete
        const float r = e - sp, k = easeInOut(bclamp(r / 800.f, 0, 1));
        I = (1.f + 0.55f * std::exp(-r / 450.f) + 0.05f * std::sin(e * 0.003f)) * boxFlicker(e, 0.015f);
        for (int i = 0; i < 3; ++i) tint[i] += (kTierLight[tier][i] - tint[i]) * k;
    }
    if (c >= 0) I *= bclamp(1.f - c / 300.f, 0.08f, 1.f);

    // camera : lente avancee + tremblements
    const float push = 1.f + 0.05f * easeInOut(bclamp(e / (sp + 1500.f), 0, 1));
    const float sk = boxShake(e, c) / 720.f;
    const double q = std::floor(t / 16.0);
    const float sx = (bhash(q) - 0.5f) * 2.f * sk * (9.f / 16.f), sy = (bhash(q + 7) - 0.5f) * 2.f * sk;
    const BoxCam cam{0.5f - 0.5f * push + sx, 0.56f - 0.56f * push + sy, push};

    // 1. la scene
    {
        const int a = std::clamp(int(std::floor(ki)), 0, kBoxFrames - 1);
        const float f = ki - float(a);
        drawImage(g_btex.base[a], cam.x, cam.y, cam.s, cam.s, 1.f);
        if (f > 0.01f && a + 1 < kBoxFrames) drawImage(g_btex.base[a + 1], cam.x, cam.y, cam.s, cam.s, f);
    }
    // 2. la lumiere de la boite
    if (settled) boxLight(g_btex.loop, kBoxLoop, std::fmod((e - 2900.f) / 3600.f * float(kBoxLoop), float(kBoxLoop)), true, tint, I, cam, 0, 1);
    else boxLight(g_btex.light, kBoxFrames, ki, false, tint, I, cam, 0, 1);
    // 3. l'arme qui flotte
    float wa = 0, wy = 0;
    if (e > 2300.f && c < 200.f) {
        const float rise = easeOut(bclamp((e - 2300.f) / 1100.f, 0, 1));
        wa = bclamp((e - 2300.f) / 500.f, 0, 1);
        wy = (1.f - rise) * 0.09f + std::sin(e * 0.0017f) * 0.004f;
        if (e < sp) wa *= 0.82f + 0.18f * boxFlicker(e + 999.f, 0.2f);
        if (c >= 0) wa *= 1.f - c / 200.f, wy -= c / 200.f * 0.03f;
    }
    if (wa > 0) {
        drawImage(g_btex.wep[g_boxModel], cam.x, cam.y + wy * cam.s, cam.s, cam.s, wa);
        boxLight(&g_btex.lum[g_boxModel], 1, 0, false, tint, I, cam, wy, wa);
    }
    // 4. poussiere dans le faisceau
    if (ang > 5.f) {
        const float rimY = 0.5f * (0.6159f + 0.674f) - 0.05f;
        for (int i = 0; i < 45; ++i) {
            const float dx = bhash(i) - 0.5f, s = 0.6f + 1.6f * bhash(i + 7), v = 0.012f + 0.03f * bhash(i + 31), ph = bhash(i + 5) * 6.28f;
            float y = std::fmod(bhash(i + 99) - e / 1000.f * v, 1.f);
            if (y < 0) y += 1.f;
            const float yy = rimY - y * rimY * 0.95f, spread = 0.13f + (rimY - yy) * 0.12f;
            const float x = 0.5f + dx * 2.f * spread + std::sin(e * 0.0006f + ph) * 0.01f;
            const float g = (x - 0.5f) / (spread * 0.9f);
            const float b = I * std::exp(-g * g) * bclamp((rimY - yy) / 0.06f, 0, 1) * (0.35f + 0.65f * (1.f - y)) * bclamp((ang - 5.f) / 40.f, 0, 1);
            if (b < 0.02f) continue;
            const float hh = 2.f * s / 720.f * push, ww = hh * 9.f / 16.f;
            const uint32_t col = boxTint(tint, 0) & 0xFFFFFF00u;
            drawRect(cam.x + x * push - ww / 2, cam.y + yy * push - hh / 2, ww, hh, col | uint32_t(std::clamp(b * 0.55f, 0.f, 1.f) * 255.f));
        }
    }
    // 5. grain de pellicule
    drawImage(g_btex.grain[int(std::fmod(t / 42.0, 4.0))], 0, 0, 1, 1, 1.f);
    // 6. bandes noires de cinema
    const float lb = 0.09f * easeInOut(bclamp(e / 700.f, 0, 1)) * (c >= 0 ? 1.f - easeInOut(bclamp((c - 450.f) / 500.f, 0, 1)) : 1.f);
    if (lb > 0) drawRect(0, 0, 1, lb, 0x000000FFu), drawRect(0, 1.f - lb, 1, lb, 0x000000FFu);
    // 7. le nom de l'arme
    if (g_boxGiven) drawBoxTitle(e - sp, c, tier, lb);
    // 8. fondus d'entree et de sortie
    float fade = 1.f - bclamp(e / 450.f, 0, 1);
    if (c >= 0) fade = std::max(fade, bclamp((c - 450.f) / 500.f, 0, 1));
    if (fade > 0) drawRect(0, 0, 1, 1, withAlpha(0x000000FFu, fade));
}

void gameOver(const char*) {
    g_phase = Phase::GameOver;
    g_phaseUntil = now() + 7000;
    g_overAt = now();
    g_outSince = 0;
    play(S_GAMEOVER);
}

// ---------------------------------------------------------------------------------------------------------------
// Vrais modeles des armes de la boite mystere. Le mod est livre avec des armes en blocs (rien du jeu dans la release).
// Au demarrage, si ces images sont encore les blocs, il lance ZombieMode\outils\vrais-modeles.ps1 -Auto en
// arriere-plan : sans fenetre, en priorite basse et sur 2 coeurs, il rend les 12 armes depuis le jeu installe du
// joueur (SixNG + render.js --models). Quand il a fini, une notification le signale et la prochaine ouverture de la
// boite utilise les nouvelles images, sans relancer le jeu. Apres 3 echecs (vrais-modeles.etat), il ne reessaie plus ;
// journal dans ZombieMode\outils\vrais-modeles.log.
// ---------------------------------------------------------------------------------------------------------------
namespace realmodels {

bool g_started = false;  // start() une seule fois : ViceHookOnLoad, sinon la fibre principale (ancien ViceHook)

std::string readAll(const std::wstring& f) {
    std::string data;
    FILE* h = nullptr;
    if (_wfopen_s(&h, f.c_str(), L"rb") != 0 || !h) return data;
    char buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof buf, h)) > 0;) data.append(buf, n);
    fclose(h);
    return data;
}

void start() {
    if (g_started) return;
    g_started = true;
    if (!C.realModels) {
        logf("vrais modeles : desactives (real_models=0)");
        return;
    }
    const std::wstring box = g_dir + L"\\ZombieMode\\boite\\", tools = g_dir + L"\\ZombieMode\\outils\\";
    const std::wstring ps1 = tools + L"vrais-modeles.ps1";
    if (GetFileAttributesW(ps1.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    int real = 0;
    for (const char* n : kBoxModel) {
        const auto base = box + L"arme_" + std::wstring(n, n + strlen(n));
        real += hasModelTag(base + L".png") && hasModelTag(base + L"_lum.png");
    }
    if (real == kBoxModels) {
        logf("vrais modeles : les %d armes de la boite sont deja les vraies", real);
        return;
    }
    const std::string etat = readAll(tools + L"vrais-modeles.etat");
    const size_t d = etat.find_first_of("0123456789");
    const int fails = d == std::string::npos ? 0 : atoi(etat.c_str() + d);
    if (fails >= 3) {
        logf("vrais modeles : %d echecs, plus d'essai automatique (voir ZombieMode\\outils\\vrais-modeles.log ; "
             "supprimer vrais-modeles.etat pour reessayer)", fails);
        return;
    }
    wchar_t sys[MAX_PATH] = {};
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring cmd = L"\"" + std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe\" -NoProfile -NonInteractive "
                       L"-ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + ps1 + L"\" -Auto";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    const DWORD flags = CREATE_NO_WINDOW | IDLE_PRIORITY_CLASS;
    // hors du job du jeu si possible, pour que le rendu finisse meme si on quitte le jeu
    bool ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, flags | CREATE_BREAKAWAY_FROM_JOB, nullptr,
                             tools.c_str(), &si, &pi);
    if (!ok) ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, flags, nullptr, tools.c_str(), &si, &pi);
    if (!ok) {
        logf("vrais modeles : lancement impossible (erreur %lu)", GetLastError());
        return;
    }
    CloseHandle(pi.hThread);
    g_renderProcess.store(pi.hProcess);
    logf("vrais modeles : %d/%d armes reelles, rendu lance en arriere-plan ("
         "journal : ZombieMode\\outils\\vrais-modeles.log)", real, kBoxModels);
}

}  // namespace realmodels

void mainFiber() {
    logf("fibre principale demarree (ViceHook %06X, jeu %u)", getHookVersion(), getGameVersion());
    realmodels::start();  // deja fait par ViceHookOnLoad, sauf avec un ViceHook.dll sans cet appel
    uint64_t nextWanted = 0, nextZombies = 0, nextSweep = 0, nextTraffic = 0;
    bool sweepDue = false;
    while (true) {
        refreshBoxWeapons();
        handleKeys();
        const uint64_t t = now();
        if (running()) {
            const Ped p = me();
            holdWorldThisFrame();
            if (t >= nextWanted) {
                nextWanted = t + 200;
                if (exists(p)) holdNoPolice(p);
            }
            if (t >= nextTraffic && g_phase != Phase::Stopping && exists(p)) {
                nextTraffic = t + 10000;
                lockTraffic(p);
                if (g_savedHour >= 0 && g_phase != Phase::Preparing) setNight(true);  // l'heure reste figee
            }
            if (g_fast && exists(p)) vh::invoke<void>(id::SET_PED_MOVE_RATE_OVERRIDE, p, 1.15f);
            if (t >= nextSweep) {
                nextSweep = t + 2000;
                sweepDue = true;
            }
            if (sweepDue && !g_spawnBusy && g_phase != Phase::Stopping && g_phase != Phase::Preparing) {
                sweepDue = false;
                sweep(C.clearRadius, C.vehicleRadius, 16);
            }
            if (playing() && exists(p) && isDead(p)) {
                logf("joueur mort a la manche %d", g_round);
                gameOver("");
            }
            // Limite de la zone : 20 s pour revenir dans le cercle.
            if (playing() && g_zone >= 0 && exists(p) && !isDead(p)) {
                const float gap = zoneGap(coords(p));
                if (gap > g_zones[size_t(g_zone)].radius) {
                    static int lastTick = -1;
                    if (!g_outSince) {
                        g_outSince = t;
                        lastTick = -1;
                        play(S_DENY);
                        logf("sorti de la zone (%.0f m du centre)", gap);
                    }
                    const int left = int((kOutMs - std::min(kOutMs, t - g_outSince) + 999) / 1000);
                    if (left != lastTick && left <= 5 && left > 0) play(S_MOVE);
                    lastTick = left;
                    if (t - g_outSince >= kOutMs) {
                        logf("hors zone depuis 20 s : partie perdue");
                        g_overWhy = T("TU AS QUITT\xC3\x89 LA ZONE", "YOU LEFT THE ZONE");
                        g_outSince = 0;
                        gameOver("zone");
                    }
                } else if (g_outSince) {
                    g_outSince = 0;
                    logf("retour dans la zone");
                }
            }
            updatePause(t);
            updateBox(nowMs());
            if (g_phase == Phase::Wave) trackHits();
            if (playing()) updateBonuses();
            if (running()) temper::guard(t);
            if (g_phase == Phase::Wave && !g_paused && t >= nextZombies) {
                nextZombies = t + 250;
                updateZombies();
                if (g_toSpawn <= 0 && aliveCount() == 0) {
                    const int bonus = 100 * g_round * (g_special ? 3 : 1);
                    g_money += bonus;
                    logf("manche %d terminee, prime %d", g_round, bonus);
                    popup(fmt("+%d", bonus), 0x7CE07CFF);
                    g_endFxAt = t;
                    g_endBonus = bonus;
                    play(S_ROUND_END);
                    g_phase = Phase::Intermission;
                    g_phaseUntil = t + 12000;
                }
            }
            if (g_phase == Phase::Intermission && t >= g_phaseUntil) {
                deleteAllZombies();  // les corps de la manche precedente
                startRound(g_round + 1);
            }
            if (g_phase == Phase::GameOver && t >= g_phaseUntil) stopMode("joueur mort");
        }
        if (g_zonesDirtyAt && t - g_zonesDirtyAt > 700) {
            g_zonesDirtyAt = 0;
            saveZones();
        }
        updateCamera();
        updateAudio();
        updateZoneBlips();
        drawHud();
        if (g_boxActive) {
            drawBox(nowMs());
            blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
        }
        if (g_menuOpen) {
            drawMenu();
            blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
        }
        WAIT(0);
    }
}

void workerFiber() {
    while (true) {
        if (!g_jobs.empty()) {
            std::function<void()> job = std::move(g_jobs.front());
            g_jobs.pop_front();
            job();
        } else if (g_phase == Phase::Wave && !g_paused && g_toSpawn > 0 && aliveCount() < g_maxAlive && now() >= g_nextSpawn) {
            spawnZombie();
            g_nextSpawn = now() + g_spawnEvery;
        }
        WAIT(0);
    }
}

}  // namespace

extern "C" __declspec(dllexport) void ViceHookOnLoad() { realmodels::start(); }

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(module, path, MAX_PATH);  // ViceHook rend le chemin du dossier mods
        g_dir = path;
        g_dir.resize(g_dir.find_last_of(L"\\/"));
        // VISE avec rechargement a chaud charge une copie depuis plugins\.vise-hot : les fichiers sont un dossier plus haut
        if (g_dir.size() > 10 && _wcsicmp(g_dir.c_str() + g_dir.size() - 10, L"\\.vise-hot") == 0) g_dir.resize(g_dir.size() - 10);
        vhopt::bind();
        g_log = _wfsopen((g_dir + L"\\ZombieMode.log").c_str(), L"w", _SH_DENYNO);
        logf("ZombieMode 1.3.1 charge depuis %ls (%s)", g_dir.c_str(), vhopt::textFont ? "ViceHook complet" : "ViceHook sans polices, VISE ?");
        loadConfig();
        loadSounds();
        loadZones();
        scriptRegister(module, mainFiber);
        scriptRegister(module, workerFiber);
        keyboardHandlerRegister(onKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (HANDLE process = g_renderProcess.exchange(nullptr)) CloseHandle(process);
        temper::unlock();  // rechargement du mod (Inser) en pleine partie : rendre le profil
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
        if (g_log) fclose(g_log);
    }
    return TRUE;
}
