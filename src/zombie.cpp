// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 ssyst3mfr and contributors (Leonida Undead)
//
// ZombieMode.asi - mode survie zombie par vagues pour GTA VI (hors ligne), sur ViceHook.
//
// Menu (F4 par defaut) : lancer / arreter le mode, boutique. Pendant le mode :
//  - plus de PNJ ni de vehicules dans un grand rayon autour du joueur (trafic coupe, densites a 0, nettoyage) ;
//  - aucune police, aucun indice de recherche ;
//  - vagues de zombies qui marchent ou courent vers le joueur et l'attaquent au corps a corps, point rouge sur la
//    minimap et la carte ;
//  - armes retirees au depart, pistolet donne, armes rendues a la fin ;
//  - argent par zombie tue et par manche terminee, boutique d'armes et d'equipement ;
//  - bandeau en haut au centre : manche, argent, zombies restants.
//
// Repris (licence MIT) : la creation d'entites, le don d'objets et les blips de Kerosene (ACDevkit/Kerosene,
// spawn.cpp, weapons.cpp, engine_vicehook.cpp), qui suivent eux-memes ViceHook (0x000NULL/vicehook). Ids des
// natives : NativeDB de ScriptHook VI (CC BY 4.0) via ViceHook ; recherche d'entites par item set : doc VISE.
// Voir THIRD-PARTY.txt.
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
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
#include <queue>
#include <functional>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include "lang.h"
#include "main.h"
#include "nativecaller.h"
#include "net.h"
#include "sync.h"
#include "rules.h"
#include "intro.h"

#include "weapons_table.inc"

#undef near
#undef far
namespace {
#include "box3d_logic.h"
#include "box3d_net.h"
#include "box3d_geom.h"
#include "skyplan.h"
#include "theatreplan.h"

// ---------------------------------------------------------------------------------------------------------------
// Natives (ids de la build 1.0.2.1)
// ---------------------------------------------------------------------------------------------------------------
namespace id {
constexpr uint64_t SET_ENTITY_LOD_DIST = 0x58378840A04BF80Full;
constexpr uint64_t SET_ENTITY_ROTATION = 0x0121BBE16337CEB2ull;
constexpr uint64_t CREATE_OBJECT_ASYNC = 0xB5D931480F975EE7ull;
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
constexpr uint64_t GET_WATER_HEIGHT_NO_WAVES = 0x5D9D3FC0230C96F5ull;
constexpr uint64_t GET_FINAL_RENDERED_CAM_COORD = 0x13D4BE90ACAD1FDAull;
constexpr uint64_t GET_FINAL_RENDERED_CAM_ROT = 0x7A22D9359FD97A42ull;  // (ordre de rotation 2)
constexpr uint64_t GET_GAMEPLAY_CAM_COORD = 0xF467A691A6ACDFDFull;
constexpr uint64_t GET_GAMEPLAY_CAM_ROT = 0xA7D6A859FDAD2D4Aull;  // (ordre 2) -> radians
constexpr uint64_t GET_GAMEPLAY_CAM_FOV = 0x311391AF095691A5ull;
constexpr uint64_t CREATE_CAMERA = 0x15B993B9A8320786ull;       // (u32 type, activer) -> camera
constexpr uint64_t DESTROY_CAM = 0x2802AEBAB1981F49ull;         // (camera, b)
constexpr uint64_t SET_CAM_ACTIVE = 0x9EC7FF3778D6A435ull;      // (camera, b)
constexpr uint64_t SET_CAM_COORD = 0x611B6219061182BEull;       // (camera, v3, b)
constexpr uint64_t SET_CAM_ROT = 0xF52878E69C20597Eull;         // (camera, v3 radians, ordre, b)
constexpr uint64_t SET_CAM_FOV = 0x77262BD6D89991A6ull;         // (camera, degres)
constexpr uint64_t SET_CAM_PARAMS = 0x47C2B2F55B844000ull;      // (camera, v3, v3, fov, ms, courbe, courbe, ordre, b, b)
constexpr uint64_t RENDER_SCRIPT_CAMS = 0x1B6BD1B0CCD7EE98ull;  // (afficher, fondu, ms, b, b, i32)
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
constexpr uint64_t SET_PED_COMBAT_MOVEMENT = 0x65042FA8B2635EFFull;             // (entite, int)
constexpr uint64_t IS_PED_RAGDOLL = 0xA7E3A4AAB81B1688ull;
constexpr uint64_t SET_PED_CAN_RAGDOLL = 0xA95AB1D54ED7C88Full;
constexpr uint64_t SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT = 0x16F545DA2066C11Aull;
constexpr uint64_t SET_RAGDOLL_BLOCKING_FLAGS = 0x988D727BD996A138ull;
constexpr uint64_t CLEAR_RAGDOLL_BLOCKING_FLAGS = 0x302FF5B42792EFE0ull;
constexpr uint64_t DISABLE_PED_INJURED_ON_GROUND_BEHAVIOUR = 0x31DD415D8CC3782Bull;
constexpr uint64_t GET_PED_LAST_DAMAGE_BONE = 0x42615B6328A69F09ull;  // (ped, int*) -> bool ; os = joaat du nom
constexpr uint64_t GET_PED_BONE_INDEX = 0x41A551CEC0BD72F7ull;
constexpr uint64_t GET_WORLD_POSITION_OF_ENTITY_BONE = 0xCB97E35A7D305AF1ull;
constexpr uint64_t GET_SCREEN_COORD_FROM_WORLD_COORD = 0x3374F13934AF2850ull;  // (position, float* x, float* y) -> a l'ecran
constexpr uint64_t APPLY_DAMAGE_TO_PED = 0x29C0E72B968EA831ull;  // (ped, degats, 0, auteur, FALSE, arme)
constexpr uint64_t IS_PED_CARRYING_WEAPON = 0x2BD74AAD0D65E791ull;
constexpr uint64_t SET_CURRENT_PED_WEAPON = 0xAB6883F352096D4Dull;
constexpr uint64_t GET_PED_AMMO_TYPE_FROM_WEAPON = 0xCD94608B80152C74ull;
constexpr uint64_t GET_MAX_AMMO = 0x85DF36CC23E9EDD3ull;
constexpr uint64_t SET_PED_AMMO_BY_TYPE = 0xEE189281A02E1E0Full;
constexpr uint64_t GET_PED_AMMO_BY_TYPE = 0xAA86B93EC62DDFCEull;
constexpr uint64_t CLEAR_PED_SECONDARY_TASK = 0x06DF28F8E8931309ull;
constexpr uint64_t CLEAR_PED_TASKS = 0xE9500D321E10C3EDull;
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
constexpr uint64_t IS_ENTITY_ON_FIRE = 0x31DA83C1E4283C8Eull;
constexpr uint64_t ADD_EXPLOSION = 0x6256DACF8290A709ull;  // (v3, sorte, degats, audible, invisible, secousse de camera)
constexpr uint64_t GET_CURRENT_PED_WEAPON = 0x465FE2ABC5781BB4ull;
// Coop (NativeDB 1794606036, comme LuzLink pour ses marionnettes)
constexpr uint64_t SET_ENTITY_INVINCIBLE = 0x3BD903475A3C78C9ull;          // (entite, bool)
constexpr uint64_t SET_ENTITY_COORDS_NO_OFFSET = 0x53E25C7ADC65CCAEull;    // (entite, v3, bool, bool, bool, float)
constexpr uint64_t SET_ENTITY_VELOCITY = 0x91692E90E3664484ull;            // (entite, v3)
// Coop : faire marcher un corps pour de vrai (methode et parametres de LuzLink, essayes en jeu par son auteur)
constexpr uint64_t TASK_GO_TO_COORD_ANY_MEANS = 0x8705C177A43BB734ull;     // (entite, v3, allure, entite, bool, uint, float)
constexpr uint64_t TASK_STAND_STILL = 0x126CE6A66E641EC1ull;               // (entite, ms)
constexpr uint64_t SET_PED_DESIRED_MOVE_BLEND_RATIO = 0x8E96ED3AE167D537ull;  // (entite, allure 0 a 3)
constexpr uint64_t SET_PED_DESIRED_HEADING = 0xD557018F55A58131ull;        // (entite, radians)
constexpr uint64_t SET_ENTITY_COLLISION = 0xF6BAC47309907DF6ull;           // (entite, bool, bool, bool)
constexpr uint64_t SET_ENTITY_CAN_BE_DAMAGED = 0x46F179E0F2F92ADDull;      // (entite, bool)
// Alliances (groupe = joaat de son nom) et chemins a pied : arguments lus dans le jeu et dans ses scripts
constexpr uint64_t ADD_RELATIONSHIP_GROUP = 0xD6A6DBC9C781CF9Aull;            // (u32 groupe, u32* sortie) -> bool
constexpr uint64_t REMOVE_RELATIONSHIP_GROUP = 0x54C6C25D4945DBBBull;         // (u32 groupe)
constexpr uint64_t SET_RELATIONSHIP_BETWEEN_GROUPS = 0xC8A5C85240DA1476ull;   // (1 respect .. 5 haine, u32, u32)
constexpr uint64_t SET_PED_RELATIONSHIP_GROUP_HASH = 0x7D62226D37F58B53ull;   // (ped, u32)
constexpr uint64_t GET_PED_RELATIONSHIP_GROUP_HASH = 0x9D26A0FB82422FB7ull;   // (ped) -> u32
constexpr uint64_t SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP = 0x79B61FEAF10E504Eull;  // (entite, bool, u32)
constexpr uint64_t NAVMESH_REQUEST_PATH = 0x5DBFBFC6CB70DEE3ull;              // (ped ou rien, v3, v3, options) -> demande, -1 refusee
constexpr uint64_t NAVMESH_PATH_STATUS = 0x11DD6E37C5F07D09ull;               // (demande) -> 0 inconnue, 1 finie, 2 en calcul
constexpr uint64_t NAVMESH_PATH_FOUND = 0xBEF1499677FF8891ull;                // (demande) -> bool
constexpr uint64_t NAVMESH_PATH_POINTS = 0xF8FC2DD02B8F8DA1ull;               // (demande) -> nombre de points
constexpr uint64_t NAVMESH_PATH_POINT = 0x51A93756BCF07CE6ull;                // (demande, numero) -> v3
constexpr uint64_t NAVMESH_PATH_CLEAR = 0x00888BD299E44E1Eull;                // (demande) : 8 places pour tout le jeu, toujours rendre
constexpr uint64_t DISABLE_LODLIGHTS = 0x953D811632D7B1D0ull;                 // (bool) lumieres lointaines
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
// Variables de lumiere du jeu (ViceHook 0.18.0 ou plus recent, VISE) : pour le mode Blackout
using VarGetFn = BOOL (*)(uint32_t, float*);
using VarSetFn = BOOL (*)(uint32_t, float);
using VarClearFn = void (*)(uint32_t);
VarGetFn varGet = nullptr;
VarSetFn varSet = nullptr;
VarClearFn varClear = nullptr;
void bind() {
    HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
    if (!vh) return;
    textFont = reinterpret_cast<DrawTextFontFn>(GetProcAddress(vh, "drawTextFont"));
    imageAdd = reinterpret_cast<DrawImageAddFn>(GetProcAddress(vh, "drawImageAdd"));
    preload = reinterpret_cast<PreloadFn>(GetProcAddress(vh, "preloadTextures"));
    release = reinterpret_cast<ReleaseFn>(GetProcAddress(vh, "releaseTexture"));
    varGet = reinterpret_cast<VarGetFn>(GetProcAddress(vh, "timecycleVarGet"));
    varSet = reinterpret_cast<VarSetFn>(GetProcAddress(vh, "timecycleVarSet"));
    varClear = reinterpret_cast<VarClearFn>(GetProcAddress(vh, "timecycleVarClear"));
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
double nowMs();  // horloge fine (plus bas)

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
    int startRound = 1;  // pour essayer une manche ; absent du reglage livre
    int volume = 80;
    int zombieVolume = 100;
    int nightHour = 0;  // heure imposee pendant le mode, -1 = ne pas toucher
    int bonusChance = 4;  // % de chances qu'un zombie tue laisse un bonus
    bool damageNumbers = true;  // degats affiches a cote de l'ennemi touche
    bool blackout = false;      // toutes les lumieres de la carte eteintes (menu F4, choix de l'hote en coop)
    int realModels = 1;  // 1 : rendre les vraies armes de la boite depuis le jeu du joueur (outils\vrais-modeles)
    int port = 27420;    // port UDP de la coop quand on cree une partie
} C;

constexpr const char* kVersionTag = "LeonidaUndead 2.6.0";  // lu dans le .asi par LeonidaUndead-Setup
constexpr const char* kVersion = kVersionTag + 14;

// Joueur : pseudo (demande a la premiere ouverture du menu) et corps que les autres voient en coop.
std::string g_nick;
int g_lead = 0;  // 0 Lucia, 1 Jason

// Langue des textes a l'ecran : anglais par defaut, francais avec [game] language=fr, ou un fichier de ZombieMode\lang (lang.h).
// Le choix se fait aussi dans le menu F4. Avec un fichier, g_en reste vrai : ce qui n'est pas traduit sort en anglais.
bool g_en = true;
const char* T(const char* fr, const char* en) { return lang::find(en, g_en ? en : fr); }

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
    "; language of the texts: en = English, fr = Francais, or the name of a file in ZombieMode\\lang, like pt-BR (also in the F4 menu)\n"
    "language=en\n"
    "start_money=500\n"
    "; in-game hour during the mode (0 = midnight, -1 = keep the game's time)\n"
    "hour=0\n"
    "; chance in percent that a killed zombie drops a power-up\n"
    "bonus_chance=4\n"
    "; 1 = the mystery box shows the real weapon models, rendered once in the background from your own game\n"
    "; (ZombieMode\\outils\\vrais-modeles), 0 = keep the block weapons\n"
    "real_models=1\n"
    "; 1 = the damage you deal is shown next to the zombie you hit (also in F4 > Settings), 0 = hidden\n"
    "damage_numbers=1\n"
    "; 1 = Blackout: every light of the map is out, only the moon is left (also in the F4 menu), 0 = off\n"
    "blackout=0\n"
    "[sound]\n"
    "; 0 = muted, 100 = full volume\n"
    "volume=80\n"
    "; zombie voices, in percent of the main volume (0 = muted)\n"
    "zombie_volume=100\n"
    "[coop]\n"
    "; UDP port of the games you host (the mod asks your router to open it with UPnP)\n"
    "port=27420\n"
    "[player]\n"
    "; your nickname and the character the other players see (lucia or jason), also in F4 > Settings\n"
    "name=\n"
    "character=lucia\n";

// Cle anglaise, sinon l'ancienne cle francaise (fichiers d'avant la traduction), sinon la valeur par defaut.
int iniInt(const std::wstring& ini, const wchar_t* sec, const wchar_t* key, const wchar_t* oldSec, const wchar_t* oldKey, int def) {
    const int old = int(GetPrivateProfileIntW(oldSec, oldKey, def, ini.c_str()));
    return int(GetPrivateProfileIntW(sec, key, old, ini.c_str()));
}

std::string languageId() {
    const lang::Pack* p = lang::g_pack;
    return p ? p->id : g_en ? "en" : "fr";
}
std::string languageName() {
    const lang::Pack* p = lang::g_pack;
    if (p && p->name != p->id) return p->name;
    const std::string id = languageId();
    return lang::same(id, "en") ? "English" : lang::same(id, "fr") ? "Fran\xC3\xA7" "ais" : id;
}
void useLanguage(const std::string& id) {
    const lang::Pack* now = lang::g_pack;
    const lang::Pack* p = nullptr;
    for (const lang::File& f : lang::files(g_dir + L"\\ZombieMode\\lang")) {
        if (!lang::same(f.id, id)) continue;
        if (now && now->id == f.id && CompareFileTime(&now->at, &f.at) == 0) return;  // rien de neuf
        std::vector<std::string> bad;
        p = lang::read(f, &bad);
        if (p) logf("langue : %s.txt, %zu textes", f.id.c_str(), p->text.size());
        for (size_t i = 0; i < bad.size() && i < 20; ++i) logf("langue : %%s ou %%d differents, ligne laissee en anglais : %s", bad[i].c_str());
        break;
    }
    if (!p && now && lang::same(now->id, id)) return;  // fichier retire ou illisible pendant la partie : garder ce qu'on a
    g_en = _strnicmp(id.c_str(), "fr", 2) != 0;  // « francais » dans les anciens .ini ; fr-CA.txt se complete avec le francais
    if (!p && !lang::same(id, "en") && !lang::same(id, "fr")) logf("langue : pas de fichier %s.txt dans ZombieMode\\lang", id.c_str());
    lang::g_pack = p;
}
void refreshLanguage() { useLanguage(languageId()); }  // le fichier modifie pendant que le jeu tourne est relu a l'ouverture du menu
void nextLanguage(int step) {
    std::vector<std::string> ids{"en", "fr"};
    for (const lang::File& f : lang::files(g_dir + L"\\ZombieMode\\lang"))
        if (!lang::same(f.id, "en") && !lang::same(f.id, "fr")) ids.push_back(f.id);
    int at = 0;
    for (size_t i = 0; i < ids.size(); ++i)
        if (lang::same(ids[i], languageId())) at = int(i);
    const std::string id = ids[size_t((at + step + int(ids.size())) % int(ids.size()))];
    useLanguage(id);
    std::wstring w(id.size(), L'\0');
    w.resize(size_t(std::max(0, MultiByteToWideChar(CP_UTF8, 0, id.c_str(), int(id.size()), w.data(), int(w.size())))));
    WritePrivateProfileStringW(L"game", L"language", w.c_str(), (g_dir + L"\\ZombieMode.ini").c_str());
}

void toggleDamageNumbers() {
    C.damageNumbers = !C.damageNumbers;
    WritePrivateProfileStringW(L"game", L"damage_numbers", C.damageNumbers ? L"1" : L"0", (g_dir + L"\\ZombieMode.ini").c_str());
}

void saveBlackout() {
    WritePrivateProfileStringW(L"game", L"blackout", C.blackout ? L"1" : L"0", (g_dir + L"\\ZombieMode.ini").c_str());
}

std::wstring utf8ToWide(const std::string& s) {
    std::wstring w(s.size() + 1, L'\0');
    w.resize(size_t(std::max(0, MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), w.data(), int(w.size())))));
    return w;
}
std::string wideToUtf8(const std::wstring& w) {
    std::string s(w.size() * 4 + 1, '\0');
    s.resize(size_t(std::max(0, WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr))));
    return s;
}

void savePlayer() {
    const std::wstring ini = g_dir + L"\\ZombieMode.ini";
    WritePrivateProfileStringW(L"player", L"name", utf8ToWide(g_nick).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"player", L"character", g_lead ? L"jason" : L"lucia", ini.c_str());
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
    C.startRound = std::clamp(int(GetPrivateProfileIntW(L"game", L"start_round", 1, ini.c_str())), 1, 100);
    C.nightHour = std::clamp(iniInt(ini, L"game", L"hour", L"jeu", L"heure", 0), -1, 23);
    C.bonusChance = std::clamp(iniInt(ini, L"game", L"bonus_chance", L"jeu", L"bonus_chance", 4), 0, 100);
    C.damageNumbers = iniInt(ini, L"game", L"damage_numbers", L"jeu", L"degats", 1) != 0;
    C.blackout = GetPrivateProfileIntW(L"game", L"blackout", 0, ini.c_str()) != 0;
    C.realModels = iniInt(ini, L"game", L"real_models", L"jeu", L"vrais_modeles", 1) != 0;
    wchar_t language[64] = {};
    GetPrivateProfileStringW(L"game", L"language", L"en", language, 64, ini.c_str());
    useLanguage(wideToUtf8(language));
    C.port = std::clamp(iniInt(ini, L"coop", L"port", L"coop", L"port", 27420), 1024, 65535);
    wchar_t nick[128] = {}, lead[16] = {};
    GetPrivateProfileStringW(L"player", L"name", L"", nick, 128, ini.c_str());
    GetPrivateProfileStringW(L"player", L"character", L"lucia", lead, 16, ini.c_str());
    g_nick = wideToUtf8(nick);
    g_lead = towlower(lead[0]) == L'j' ? 1 : 0;
    logf("reglages: touche menu %d, rayon PNJ %.0f m, rayon vehicules %.0f m, argent de depart %d", C.openKey,
         C.clearRadius, C.vehicleRadius, C.startMoney);
}

// Nom d'une touche a montrer au joueur (celle du menu se change dans ZombieMode.ini)
std::string keyName(int vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return fmt("F%d", vk - VK_F1 + 1);
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::string(1, char(vk));
    if (vk == VK_PAUSE) return "Pause";
    const UINT sc = MapVirtualKeyW(UINT(vk), MAPVK_VK_TO_VSC);
    // Touches etendues : sans ce bit, Windows donne le nom de celle du pave numerique (Inser -> 0)
    const bool ext = (vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE || vk == VK_DIVIDE || vk == VK_NUMLOCK;
    wchar_t w[64] = {};
    if (sc && GetKeyNameTextW(LONG(sc << 16 | (ext ? 1u << 24 : 0u)), w, 64) > 0) return wideToUtf8(w);
    return fmt("#%d", vk);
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

namespace sky { bool ground(float x, float y, float fromZ, float* z); }  // carte construite par le mod : skymap.h
bool groundZ(float x, float y, float fromZ, float* z) {
    if (sky::ground(x, y, fromZ, z)) return true;
    Vector3 at;
    at.x = x, at.y = y, at.z = fromZ;
    alignas(16) float found[4] = {};
    alignas(16) float normal[4] = {};
    if (!vh::invoke<bool>(id::GET_GROUND_Z_AND_NORMAL, at, reinterpret_cast<uint64_t>(found), reinterpret_cast<uint64_t>(normal)))
        return false;
    *z = found[0];
    return std::isfinite(*z);
}

// Surface de l'eau sous ce point (vrai seulement si aucun sol ne la recouvre).
bool waterZ(float x, float y, float fromZ, float* z) {
    Vector3 at;
    at.x = x, at.y = y, at.z = fromZ;
    alignas(16) float found[4] = {};
    if (!vh::invoke<bool>(id::GET_WATER_HEIGHT_NO_WAVES, at, reinterpret_cast<uint64_t>(found))) return false;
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
    // Pas de VirtualQuery : il parcourt toute la zone pour en donner la taille, 6 a 18 ms par appel dans un bloc de 3 Go comme
    // ceux du jeu. Lire un octet par page coute moins d'un millieme de cela et refuse les memes adresses.
    uint8_t b;
    SIZE_T got = 0;
    for (uint64_t q = p; q < p + n; q = (q & ~0xFFFull) + 0x1000)
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(q), &b, 1, &got) || got != 1) return false;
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

bool g_boxMusic = false;  // sons\boite_musique.wav est la : pas de tics par-dessus

void loadSounds() {
    const std::wstring dir = g_dir + L"\\ZombieMode\\sons";
    int ok = 0;
    for (int i = 0; i < S_COUNT; ++i) ok += loadWav(dir + L"\\" + kSfxFile[i] + L".wav", g_sfx[i]) ? 1 : 0;
    // musique de la boite, facultative : prend la place de boite_ouverture.wav
    Clip music;
    if (loadWav(dir + L"\\boite_musique.wav", music)) g_sfx[S_BOX_OPEN] = std::move(music), g_boxMusic = true;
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
    // X3DAudio retranche ces deux valeurs de la clarte du son (1 = muet) : rien devant, etouffe derriere.
    g_cone.InnerLPF = 0.f;
    g_cone.OuterLPF = 0.55f;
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

// VI_CREATE_OBJECT_ASYNC : meme recette que ped(). Fibre worker seulement (attend).
bool object(uint64_t key, Vector3 pos, Object* out, std::string* why) {
    *out = Object{};
    if (!ready(why)) return false;
    const uint64_t prog = currentProgram();
    if (!prog) { *why = "aucun programme de script trouve"; return false; }
    const uint32_t token = tokenFor(prog, 0x5A67CA801EB43EC7ull);
    if (!token) { *why = "pas de type de tache objet"; return false; }
    uint64_t cells[11] = {key, 0, 0, 0, 1, 0, 0, 0, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    nativeInit(id::CREATE_OBJECT_ASYNC);
    for (uint64_t c : cells) nativePush64(c);
    const uint64_t task = nativeCall()[0];
    if (!readable(task, 0x40)) { *why = "la native n'a rendu aucune tache"; return false; }
    uint64_t holder[4] = {};
    reinterpret_cast<PinFn>(g_imgLo + kPinRva)(holder, reinterpret_cast<void*>(task));
    if (!uint32_t(holder[0])) { *why = "tache non epinglee"; return false; }
    for (int frame = 0; frame < kMaxFrames; ++frame) {
        const uint64_t at = resolveStrong(uint32_t(holder[0]));
        if (at && readable(at, 0x40)) {
            const uint64_t* q = reinterpret_cast<const uint64_t*>(at);
            if (((q[2] >> 16) & 0xFF) == 5) {
                const uint64_t err = q[4], a = q[5], b = q[6];
                reinterpret_cast<PinFn>(g_imgLo + kUnpinRva)(holder, nullptr);
                if (err) { *why = "le jeu a refuse"; return false; }
                out->a = a, out->b = b;
                if (!out->valid()) { *why = "tache finie sans entite"; return false; }
                return true;
            }
        }
        WAIT(0);
    }
    *why = "pas fini a temps (laissee epinglee)";
    return false;
}

// Plusieurs copies du meme objet d'un coup (8 au plus) : attendues ensemble. Celles qui ratent restent invalides.
void objects(uint64_t key, const Vector3* pos, size_t n, Object* out) {
    std::string why;
    if (n > 8 || !ready(&why)) return;
    const uint64_t prog = currentProgram();
    const uint32_t token = prog ? tokenFor(prog, 0x5A67CA801EB43EC7ull) : 0;
    if (!token) return;
    uint64_t holder[8][4] = {};
    size_t left = 0;
    for (size_t i = 0; i < n; ++i) {
        out[i] = Object{};
        uint64_t cells[11] = {key, 0, 0, 0, 1, 0, 0, 0, 0, 0, token};
        memcpy(&cells[1], &pos[i], 16);
        nativeInit(id::CREATE_OBJECT_ASYNC);
        for (uint64_t c : cells) nativePush64(c);
        const uint64_t task = nativeCall()[0];
        if (!readable(task, 0x40)) continue;
        reinterpret_cast<PinFn>(g_imgLo + kPinRva)(holder[i], reinterpret_cast<void*>(task));
        left += uint32_t(holder[i][0]) != 0;
    }
    for (int frame = 0; left && frame < kMaxFrames; ++frame) {
        for (size_t i = 0; i < n; ++i) {
            const uint32_t h = uint32_t(holder[i][0]);
            const uint64_t at = h ? resolveStrong(h) : 0;
            if (!at || !readable(at, 0x40)) continue;
            const uint64_t* q = reinterpret_cast<const uint64_t*>(at);
            if (((q[2] >> 16) & 0xFF) != 5) continue;
            const uint64_t err = q[4], a = q[5], b = q[6];
            reinterpret_cast<PinFn>(g_imgLo + kUnpinRva)(holder[i], nullptr);
            holder[i][0] = 0, --left;
            if (!err) out[i].a = a, out[i].b = b;
        }
        if (left) WAIT(0);
    }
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
    float size = 1.f;     // chien : taille acceptee par le jeu
    float stride = 3.f;   // chien : allure permise (3 = sprint), baissee s'il va trop vite
    int flames[3] = {};   // chien : effets de flammes accroches a ses os (hounds) ; -1 = refuse par le jeu
    // Remplacement (rules.h) : derniere fois vu par la camera, touche par une balle, avance de plus de 1,5 m.
    uint64_t lastSeen = 0, lastHit = 0, lastMove = 0;
    Vector3 anchor;
    // Chemin a pied jusqu'a sa proie (namespace paths) : refus de suite, coupe depuis, derniere verification, relance
    rules::Closing closing;
    int cuts = 0;
    uint64_t cutSince = 0, askedAt = 0, nudgedAt = 0;
    bool suspect = false;
    rules::Stall stall;  // animal qui n'avance pas vers sa proie : tache relancee, puis pousse par le mod
    Vector3 prey;        // position de sa proie
    Vector3 way;         // carte construite par le mod (skymap.h) : point vise, pousse depuis, combien de fois
    uint64_t pushAt = 0;
    uint64_t liftedAt = 0;  // enfonce dans le sol, releve
    float foot = 0.f;       // sol sous ses pieds, suivi d'une image a l'autre
    bool grounded = false;
    int pushes = 0;
    // Coop : numero commun a tous les joueurs. Chez l'hote, l'original (IA, PV) ; chez un invite, une copie qui suit
    // la position envoyee par l'hote et n'attaque que quand l'hote dit qu'elle vise ce joueur.
    uint16_t zid = 0;
    bool copy = false;
    int target = 0, burnBy = -1;     // joueur vise ; qui a lance la nuke
    sync::Track track;               // copie : positions recues
    sync::Follow follow;             // copie : sa marche vers la position a montrer
    Vector3 netVel, lastPos;         // original : vitesse et position au dernier envoi
    double lastPosAt = 0;
    // Animations du mod (zanims.h) : clip de deplacement en cours, sa cadence et son pas ; attaque commencee a hitAt
    int anim = 0, blows = 0;
    float rate = 0.f, phase = 0.f, speed = 0.f;
    uint64_t animAt = 0, animSet = 0, checkAt = 0, hitAt = 0, nextHit = 0, turnAt = 0, peaceAt = 0, chasedAt = 0;
    bool checked = false;
    int rise = 0, dust = 0;  // sortie du sol : 1 a lancer (cache), 2 en cours ; effet de terre du jeu
    uint64_t riseAt = 0;
    bool shown = true, fresh = false;
};
std::vector<Zombie> g_z;
namespace zanim {
bool active();            // les zombies utilisent nos animations ; faux : le combat du jeu
void begin();             // worker, pendant la preparation
void end();               // worker, a l'arret
void release();           // worker, tout a la fin
void frame(uint64_t t);   // principale, chaque image
bool bury(Zombie& z);     // a la creation : cache, il sortira du sol ; faux : il apparait debout
constexpr uint64_t kFxAsset = 0x3DCB22ED5EF24F80ull, kFxLoopAt = 0x98DF1D7AC33CD18Cull, kFxStop = 0xF774ECC4DD68F0C5ull, kFxExists = 0x9E1770D5622A500Aull;
void endDust(Zombie& z);
}  // namespace zanim
bool g_paused = false;   // menu F4 ouvert pendant une partie : zombies figes
void loadBoxTextures();
void releaseBoxTextures();
namespace boxw {  // boite 3D dans le monde : box3d_game.h
void reset();             // principale, au lancement
void begin();             // worker, pendant la preparation
void end();               // worker, a l'arret
void release();           // worker, tout a la fin : rend les accessoires au jeu
void frame(uint64_t t);   // principale, chaque image
void use();               // touche d'action
void shift(uint64_t dt);  // pause du solo
bool inWorld();
bool rolling();
bool loading();           // des modeles 3D arrivent encore
std::string menuValue();
bool onData(int from, const std::vector<uint8_t>& d);
void playerLeft(int slot);
void joined();
}  // namespace boxw
namespace box3d { std::string menuHelp(); bool isUseKey(DWORD k); }
namespace punch {  // machine Pack a Punch : punch.h, memes moments que boxw
void reset();
void begin();
void end();
void release();
void frame(uint64_t t);
bool use();       // vrai : le joueur est a la machine
void shift(uint64_t dt);
bool inWorld();
float damage();   // multiplicateur de l'arme en main
std::string menuValue();
std::string menuHelp();
}  // namespace punch
namespace perks {  // machines a atouts : perks.h, memes moments
constexpr uint8_t kMsgRaise = 21;  // coop : un equipier est releve
void reset();
void begin();
void end();
void release();
void frame(uint64_t t);
bool use();
void shift(uint64_t dt);
bool inWorld();
float damage();
bool secondLife(uint64_t t);
bool loading();
bool waiting();   // vrai : deuxieme vie en cours, le joueur va revenir
void holdHealth(const Ped& p, bool fill);
void drawHud(uint64_t t);
bool onData(int from, const std::vector<uint8_t>& d);
std::string menuValue();
std::string menuHelp();
}  // namespace perks
std::atomic<bool> g_useHeld{false};  // touche d'action enfoncee
constexpr int kBuf = 1000;

// Resistance par manche. Corps : 4-5 balles en manche 1, puis de plus en plus. Tete : 1 balle jusqu'a la manche 4,
// 2 de la 5 a la 8, 3 de la 9 a la 12, etc.
float bodyUnits(int n) { return 4.5f + 0.55f * float(std::min(n, 40) - 1); }
int headShots(int n) { return std::min(1 + (n - 1) / 4, 8); }
float headValue(int n) { return bodyUnits(n) / float(headShots(n)) + 0.01f; }

// Manches speciales (toutes les 5) : que des chiens de l'enfer, en flammes (namespace hounds). Cles = MurmurHash3 du nom du
// modele (methode Kerosene).
struct Species {
    const char* name;
    uint64_t key;
    float hp, speed, bite;  // PV en balles dans le corps, vitesse, morsure en part de la vie max du joueur
    int reward;
    bool ok;
    int fails;
};
// PV, vitesse et morsure fixes, ils ne montent pas avec les manches : deux balles, toujours.
Species g_species[] = {
    {"LU Chien", 0xFC748F410E64E823ull, 2.f, 1.f, 0.015f, 100, true, 0},  // modele perso, facultatif : pas fourni avec le mod
    // Les chiens du jeu. Le berger allemand d'abord : kStand (hounds) est mesure sur son squelette
    {"berger allemand", 0x1CFE14F55D98CE23ull, 2.f, 1.f, 0.015f, 100, true, 0},
    {"rottweiler", 0x3CD15BC7AE86F886ull, 2.f, 1.f, 0.015f, 100, true, 0},
    {"doberman", 0x72FA12A8666EFEF6ull, 2.f, 1.f, 0.015f, 100, true, 0},
    {"pitbull", 0x93E7B25792C942F7ull, 2.f, 1.f, 0.015f, 100, true, 0},
    {"malinois", 0x9358E3A84ADD3C63ull, 2.f, 1.f, 0.015f, 100, true, 0},
};
constexpr int kHound = 0;
// La tache de combat du jeu. Les zombies n'y vont plus quand nos animations sont la : le mod fait leur attaque (zanims.h).
bool gameCombat(int sp) { return sp >= 0 || !zanim::active(); }
constexpr float kBiteRange = 2.5f;
bool g_special = false;
std::deque<int> g_queue;  // animaux encore a faire venir

int tierOf(int n) { return std::max(1, n / 5); }
int biteDamage(int sp, int maxHp) { return std::max(3, int(float(maxHp) * g_species[sp].bite)); }
// Une balle dans la tete d'un animal vaut toujours celle de la manche 1.
float headUnits(const Zombie& z) { return headValue(z.species >= 0 ? 1 : g_round); }

const char* specialName() { return T("LA MEUTE", "THE PACK"); }

// Zombies du mod (fichiers Custom Characters\\<nom>.character), puis en secours les modeles « Arcade Zombie » du jeu
// (cles 64 bits, liste de noms de Menyoo).
struct ZModel {
    const char* name;
    uint64_t key;
    bool ok;
    bool missed = false;  // pas charge a temps une fois : on ne l'attend plus
};
constexpr size_t kOwnModels = 8;
ZModel g_models[] = {
    {"LU Soldat", 0x3CBA0CE33085AA7Full, false},
    {"LU Fossoyeur", 0xF526E2840B81CA01ull, false},
    {"LU Mineur", 0x9DDF1E706D5FD6CCull, false},
    {"LU Chirurgien", 0x36255F29343A7EE6ull, false},
    {"LU Mariee", 0xC38B995FDCF2367Eull, false},
    {"LU Colosse", 0xD2B5DA72B4C6DCADull, false},
    {"LU Brule", 0x025D311B4FDFA388ull, false},
    {"LU Noye", 0x1DD081C31CFEC5E9ull, false},
    {"ag_beuz_m_00", 0xFBC06C02C6060292ull, true},
    {"ag_beuz_m_01", 0x45AB7E764CE674A0ull, true},
    {"ag_beuz_f_00", 0xCF33E8150110E5C8ull, true},
};
bool ownReady() { return std::any_of(g_models, g_models + kOwnModels, [](const ZModel& m) { return m.ok; }); }
void useOldModels() {
    for (size_t i = 0; i < std::size(g_models); ++i) g_models[i].ok = i >= kOwnModels;
}
// Prochain modele : tires d'un sac melange, pour que chacun sorte autant que les autres. Nul s'il n'y en a aucun.
ZModel* nextModel() {
    static std::vector<int> bag;
    for (int pass = 0; pass < 2; ++pass) {
        while (!bag.empty()) {
            ZModel& m = g_models[bag.back()];
            bag.pop_back();
            if (m.ok) return &m;
        }
        for (int i = 0; i < int(std::size(g_models)); ++i)
            if (g_models[i].ok) bag.push_back(i);
        std::shuffle(bag.begin(), bag.end(), g_rng);
    }
    return nullptr;
}
// Modele de la copie d'un zombie en coop : le meme s'il est pret chez ce joueur, sinon un autre du mod, sinon un ancien.
uint64_t copyModel(uint64_t key, uint16_t zid) {
    const auto own = std::find_if(g_models, g_models + kOwnModels, [&](const ZModel& m) { return m.key == key; });
    if (own != g_models + kOwnModels && own->ok) return key;
    std::vector<uint64_t> ready;
    for (size_t i = 0; i < kOwnModels; ++i)
        if (g_models[i].ok) ready.push_back(g_models[i].key);
    if (!ready.empty()) return ready[zid % ready.size()];
    return own == g_models + kOwnModels ? key : g_models[kOwnModels + zid % (std::size(g_models) - kOwnModels)].key;
}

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
// Zones : ZombieMode\zones.txt, une par ligne « Nom | x, y, z, cap | rayon | difficulte ». Le joueur y est teleporte au
// lancement ; un cercle sur la minimap et la carte marque la limite ; 20 s dehors = partie perdue.
// ---------------------------------------------------------------------------------------------------------------
struct Zone {
    std::string name;
    Vector3 pos;
    float heading = 0.f, radius = 150.f;
    int diff = 0;  // 0 facile, 1 moyen : les zombies apparaissent plus pres (rules::spawnRange) ; 2 difficile : grande carte du mod
    uint32_t map = 0;  // carte perso (dossier « custom map », theatre.h) : empreinte de son .dat ; 0 = zone normale
    bool ours = false;  // grande carte livree avec le mod (dossier « maps ») : dans la liste CARTE, pas dans CARTE PERSO
};
std::vector<Zone> g_zones;
constexpr const char* kZonesHelp = "# Zombie mode zones, one per line:   Name | x, y, z, heading | radius in metres | difficulty (easy or medium)\n";
// Cartes ajoutees en 1.5.0 : ecrites une fois a la suite d'un zones.txt plus ancien (une mise a jour garde ce fichier).
constexpr const char* kZones150[] = {"Port Area / Zone Portuaire | 995.26, -397.96, 5.10, 1.8 | 200 | easy", "Zoo | 298.58, 477.43, 4.22, 3.4 | 200 | medium"};
// « Nom anglais / Nom francais » : chacun voit le sien (en coop, le nom entier est envoye). Sans « / », le meme partout.
std::string zoneName(const std::string& n) {
    const size_t s = n.find(" / ");
    if (s == std::string::npos) return T(n.c_str(), n.c_str());
    return T(n.substr(s + 3).c_str(), n.substr(0, s).c_str());
}
const char* diffName(int d) { return d > 1 ? T("DIFFICILE", "HARD") : d > 0 ? T("MOYEN", "MEDIUM") : T("FACILE", "EASY"); }
uint32_t diffColor(int d) { return d > 1 ? 0xE04A4AFFu : d > 0 ? 0xE8A03CFFu : 0x8FD18FFFu; }
int g_zone = -1;  // zone de la partie en cours
namespace sky {  // carte construite par le mod, dans le ciel : skymap.h
bool is(const Zone& z);
bool on();
bool level();
bool holds(Vector3 v);
void addZone();
void reset(const Zone& z);
void teleport(Vector3 v, float heading);
void end();
void recover();
bool spawn(Vector3 player, Vector3* out, bool shown = false);  // shown : il peut apparaitre a l'ecran
void drive(Zombie& z, const Ped& prey, Vector3 at, Vector3 c, uint64_t t);
void walkTo(const Ped& p, Vector3 from, Vector3 to, float pace);
void frame(uint64_t t);
std::string lightValue();
void nextLight();
std::vector<Vector3> views();  // places d'ou regarder la carte pendant le chargement
}
namespace theatre {  // portes a acheter, armes murales : theatre_shop.h
void shopReset();
void scan();
int find(uint32_t map);
int find(uint32_t map);
struct Ambience { int hour = -1; std::string weather; };  // map.ini de la carte
Ambience ambience(uint32_t map);
bool prepare(const Zone& z);
std::vector<std::string> broken();
bool use();
bool shopData(int from, const std::vector<uint8_t>& d);
}  // namespace sky
void stopMode(const char* why);
Vector3 g_returnPos;
float g_returnHeading = 0.f;
bool g_haveReturn = false, g_loading = false;
bool g_cover = false;  // lancement sans camera d'intro : l'ecran de chargement reste d'un bout a l'autre, une seule fois
// Avancement du lancement, 0 a 100 %, montre par l'ecran de chargement. Chaque etape a sa part, d'apres les durees mesurees
// en jeu (Town, 43 s), et avance avec ce qui est vraiment fini. Il ne recule jamais.
namespace progress {
enum Step { MAP, FLOOR, ENEMIES, CLEAN, BOX, PUNCH, SPOTS, GUNS, MODELS, VIEWS, CALM, STEPS };
constexpr float kFrom[STEPS + 1] = {0.f, 0.44f, 0.46f, 0.49f, 0.51f, 0.53f, 0.54f, 0.55f, 0.65f, 0.86f, 0.96f, 1.f};
float g_at = 0.f, g_drawn = 0.f;
uint64_t g_drawnAt = 0;
int g_models = 0, g_modelsDone = 0;  // machines et armes 3D : deux files qui avancent en meme temps
std::string g_what;
void reset() { g_at = g_drawn = 0.f, g_drawnAt = 0, g_models = g_modelsDone = 0, g_what.clear(); }
void set(Step s, float part, const std::string& what) {
    if (g_phase != Phase::Preparing) return;
    g_at = std::max(g_at, kFrom[s] + (kFrom[s + 1] - kFrom[s]) * std::clamp(part, 0.f, 1.f));
    g_what = what;
}
void set(Step s, size_t done, size_t all, const char* what) {  // « Morceaux de la carte 12/35 »
    set(s, all ? float(done) / float(all) : 1.f, fmt("%s %d/%d", what, int(std::min(done + 1, all)), int(all)));
}
void model(const std::string& what) { set(MODELS, g_models ? float(g_modelsDone) / float(g_models) : 0.f, what); }
float drawn(uint64_t t) {  // rattrape la vraie valeur en douceur, sans jamais la depasser
    const float dt = g_drawnAt ? std::min(float(t - g_drawnAt) / 1000.f, 0.1f) : 0.f;
    g_drawnAt = t;
    return g_drawn = std::min(g_at, g_drawn + std::max((g_at - g_drawn) * 8.f, 0.05f) * dt);
}
}  // namespace progress
uint64_t g_outSince = 0;
std::string g_overWhy;
int g_edit = -1;              // zone ouverte dans l'editeur du menu
uint64_t g_zonesDirtyAt = 0;  // zones a enregistrer (un peu apres le dernier changement)
extern bool g_menuOpen;
extern int g_page;

// ---------------------------------------------------------------------------------------------------------------
// Coop : declarations (le reste a la fin du fichier, section « Coop »)
// ---------------------------------------------------------------------------------------------------------------
namespace coop {
net::Session S;
bool isHost() { return S.role() == net::Session::Role::Host; }
bool isGuest() { return S.role() == net::Session::Role::Guest; }
bool g_game = false;  // une partie coop est en cours (lancee depuis le lobby)
bool inGame() { return g_game && S.role() != net::Session::Role::Off; }
bool hostGame() { return inGame() && isHost(); }
bool guestGame() { return inGame() && isGuest(); }
int mySlot() { return S.role() == net::Session::Role::Off ? 0 : std::max(0, S.mySlot()); }
bool g_down = false;  // mort pendant une partie coop : de retour a la prochaine manche
// Cible d'un zombie : le joueur vivant le plus proche (soi ou la marionnette d'un autre).
struct Target {
    Ped ped;
    Vector3 pos;
    int slot = 0;
};
bool nearest(Vector3 from, Target* out);
bool spawnCenter(Vector3* c);
void zombieSpawned(const Zombie& z, uint64_t key);
void zombieKilled(const Zombie& z, int killer, int reward, bool head, bool nuke);
void zombieGone(const Zombie& z);
void sendHit(const Zombie& z, float units, bool head);
void sendNuke();
void phaseChanged();
void roundCash(int bonus);
void sendStop(bool over);  // hote : fin de partie pour tout le monde
void endGame();             // retire les marionnettes, rouvre le lobby
Vector3 startOffset();      // chacun a sa place autour du point de depart
void prepared();            // invite : la preparation est finie, appliquer la phase recue entre-temps
bool waveWaiting();         // invite : l'hote a deja lance la manche pendant notre preparation
void updateCopies();        // invite : les copies suivent les zombies de l hote
void update(uint64_t t);    // chaque image : reseau, marionnettes

// Les autres joueurs. Index = emplacement (0 = hote) ; celui de ce PC sert seulement a la liste du lobby.
struct Mate {
    bool used = false;
    std::string name;
    uint8_t lead = 0;
    bool fresh = false;  // une position a deja ete recue
    Vector3 pos, vel;
    float heading = 0.f;
    int hp = 100;
    bool dead = false;
    uint32_t weapon = 0;
    uint32_t stamp = 0;    // heure de ce joueur (son PC) a cette position ; l'hote la relaie telle quelle
    sync::Clock clock;
    sync::Track track;
    sync::Follow follow;
    Ped puppet;  // son corps dans ce monde
    int blip = 0;
    uint32_t shownWeapon = 0;
    bool spawning = false, hidden = false;
    int fails = 0;
};
Mate g_mates[net::kMaxPlayers];
bool isPuppet(const Entity& e) {
    for (const Mate& m : g_mates)
        if (m.puppet.valid() && m.puppet == e) return true;
    return false;
}
int g_map = 0;               // zone choisie dans le lobby (hote ou solo)
std::string g_mapName;       // invite : la zone choisie par l'hote
uint32_t g_mapHash = 0;      // idem, si c'est une carte perso
float g_mapRadius = 0.f;
int g_mapDiff = -1;          // -1 : hote d'une version sans difficulte
bool g_mapDark = false;      // invite : l'hote a choisi le Blackout
std::string g_status;        // derniere nouvelle du lobby, affichee dans le menu
uint64_t g_statusAt = 0;
std::string g_code, g_localCode, g_vpnCode;  // codes d'invitation de l'hote : Internet, reseau local, Radmin VPN
net::Upnp g_upnp;
void createLobby();
void joinLobby(const std::string& code);
void leaveLobby();
void setMap(int i);
void toggleBlackout();  // reglage du lobby (hote ou solo)
void startGame();
void sendInfo();  // pseudo ou personnage changes
void drawTeam();
}  // namespace coop

void saveZones() {
    std::string out = kZonesHelp;
    for (const Zone& z : g_zones)
        if (!sky::is(z)) out += fmt("%s | %.2f, %.2f, %.2f, %.1f | %.0f | %s\n", z.name.c_str(), z.pos.x, z.pos.y, z.pos.z, z.heading, z.radius, z.diff > 0 ? "medium" : "easy");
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
            fputs(kZonesHelp, f);
            fputs("# x, y, z, heading: F4 menu > \"Copy my position\". Radius: 150 if missing. Difficulty: easy if missing.\n"
                  "# Example:   Beach | 1234.56, -789.01, 12.34, 90.0 | 150 | easy\n",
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
    if (all.find("difficult") == std::string::npos) {  // fichier d'avant la 1.5.0 : rien n'est efface, on ajoute a la fin
        std::string add = all.empty() || all.back() == '\n' ? "" : "\n";
        add += kZonesHelp;
        for (const char* z : kZones150) add += std::string(z) + "\n";
        all += add;
        if (_wfopen_s(&f, path.c_str(), L"ab") == 0 && f) {
            fwrite(add.data(), 1, add.size(), f);
            fclose(f);
        }
        logf("zones : cartes de la 1.5.0 ajoutees a zones.txt");
    }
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
            const size_t b3 = line.find('|', b2 + 1);
            const std::string d = b3 == std::string::npos ? std::string() : trimmed(line.substr(b3 + 1));
            z.diff = !d.empty() && (d[0] == 'm' || d[0] == 'M');  // medium / moyen
        }
        if (z.name.empty()) z.name = fmt("Zone %zu", g_zones.size() + 1);
        logf("zone %zu : %s (%.1f, %.1f, %.1f, cap %.0f), rayon %.0f m, %s", g_zones.size() + 1, z.name.c_str(), z.pos.x,
             z.pos.y, z.pos.z, z.heading, z.radius, z.diff > 0 ? "moyen" : "facile");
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
    if (sky::holds(v)) return sky::teleport(v, heading);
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
        progress::set(progress::MAP, float(steady) / 8.f, T("D\xC3\xA9" "cor de la zone", "Zone scenery"));
    }
    vh::invoke<void>(id::NEW_LOAD_SCENE_STOP);
    vh::invoke<void>(id::SET_ENTITY_COORDS, p, v, FALSE, FALSE, FALSE, FALSE, -1.0f);
    vh::invoke<void>(id::SET_ENTITY_HEADING, p, heading);
    vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, FALSE);
    logf("teleporte a %.1f, %.1f, %.1f (decor %s)", v.x, v.y, v.z, steady >= 8 ? "charge" : "pas confirme apres 8 s");
    if (g_cover) vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, TRUE);
    g_loading = g_cover;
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
        return e != p && !isZombie(e) && !coop::isPuppet(e) && exists(e) && isPed(e) && !isPlayerPed(e) && dist(coords(e), c) <= pedR;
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

// Demande ensemble les zombies du mod dont le fichier est la. Un seul delai pour tous ; celui qui le rate n'est plus attendu.
void loadOwnModels(int timeoutMs) {
    for (size_t i = 0; i < kOwnModels; ++i) g_models[i].ok = false;
    if (!GetModuleHandleW(L"CustomCharacters.dll") || !GetModuleHandleW(L"vicerpf_mods.dll")) {
        logf("zombies du mod : chargeur de personnages absent, anciens modeles");
        g_species[kHound].ok = false;
        return;
    }
    const auto there = [](const std::string& name) {
        const std::string file = name + ".character";
        const std::wstring path = g_dir + L"\\Custom Characters\\" + std::wstring(file.begin(), file.end());
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
        logf("zombies du mod : %s absent", file.c_str());
        return false;
    };
    Species& hound = g_species[kHound];  // demande des maintenant, il ne sert qu'a la manche 5
    hound.ok = there(hound.name);
    if (hound.ok) vh::invoke<void>(id::REQUEST_MODEL, hound.key, FALSE);
    std::vector<ZModel*> asked;
    for (size_t i = 0; i < kOwnModels; ++i)
        if (there(g_models[i].name)) asked.push_back(&g_models[i]);
    for (int waited = 0;; waited += 50) {
        size_t ready = 0;
        bool wait = false;
        for (ZModel* m : asked) {
            if (!m->ok) {
                vh::invoke<void>(id::REQUEST_MODEL, m->key, FALSE);
                m->ok = vh::invoke<bool>(id::HAS_MODEL_LOADED, m->key);
            }
            ready += m->ok;
            wait = wait || (!m->ok && !m->missed);
        }
        progress::set(progress::ENEMIES, ready, kOwnModels, T("Mod\xC3\xA8les des zombies", "Zombie models"));
        if (!wait || waited >= timeoutMs) break;
        WAIT(50);
    }
    for (ZModel* m : asked) {
        m->missed = !m->ok;
        if (m->missed) vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, m->key);
        logf("modele %s (0x%016llX) : %s", m->name, (unsigned long long)m->key, m->ok ? "charge" : "PAS charge");
    }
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

// Va vers sa proie : les animaux courent, les zombies marchent.
void chase(Zombie& z, const Ped& target) {
    const bool animal = z.species >= 0;
    if (!animal && zanim::active()) {  // il s'approche assez pour frapper, et presse le pas a la fin
        const bool close = z.prey.x != 0.f && dist(coords(z.ped), z.prey) < 7.f;
        vh::invoke<void>(id::TASK_GO_TO_ENTITY, z.ped, target, -1, 1.0f, z.runner ? 2.0f : close ? 1.4f : 1.0f);
        return;
    }
    vh::invoke<void>(id::TASK_GO_TO_ENTITY, z.ped, target, -1, animal ? 1.2f : 1.5f, animal ? 3.0f : 1.0f);
}

// Dernier recours, a chaque image : un animal que ses taches ne font pas avancer glisse vers sa proie en suivant le sol.
void pushToPrey(const Zombie& z) {
    const Vector3 c = coords(z.ped);
    const float dx = z.prey.x - c.x, dy = z.prey.y - c.y, d = std::sqrt(dx * dx + dy * dy);
    if (d < 1.6f) return;
    const float ux = dx / d, uy = dy / d, speed = z.species >= 0 ? 5.f * g_species[z.species].speed : z.runner ? 3.2f : 1.4f;
    float here = 0.f, ahead = 0.f;
    const bool ok = groundZ(c.x, c.y, c.z + 1.f, &here) && groundZ(c.x + ux, c.y + uy, c.z + 1.5f, &ahead);
    Vector3 v{ux * speed, uy * speed, sky::level() ? 0.f : rules::climb(ok, here, ahead, speed)};  // sol plat : ne pas l'y enfoncer
    vh::invoke<void>(id::SET_ENTITY_VELOCITY, z.ped, v);
    vh::invoke<void>(id::SET_ENTITY_HEADING, z.ped, std::atan2(-dx, dy));
}

// Tous les ennemis dans un meme groupe : allies entre eux, ennemis du joueur. Sans cela, un coup de poing perdu sur un
// voisin lancait une bagarre entre zombies (issue Undead 8). Ils ne peuvent plus se blesser non plus : un coup recu
// d'un voisin comptait comme une balle du joueur.
namespace ally {
constexpr uint32_t kGroup = 0x29A2C7A9u;  // UNDEAD_HORDE
void begin() {
    alignas(16) uint64_t out[2] = {};
    vh::invoke<bool>(id::ADD_RELATIONSHIP_GROUP, kGroup, reinterpret_cast<uint64_t>(out));
    vh::invoke<void>(id::SET_RELATIONSHIP_BETWEEN_GROUPS, 1, kGroup, kGroup);
}
void against(const Ped& p) {  // un joueur ou sa marionnette
    const uint32_t g = vh::invoke<uint32_t>(id::GET_PED_RELATIONSHIP_GROUP_HASH, p);
    if (!g || g == kGroup) return;
    vh::invoke<void>(id::SET_RELATIONSHIP_BETWEEN_GROUPS, 5, kGroup, g);
    vh::invoke<void>(id::SET_RELATIONSHIP_BETWEEN_GROUPS, 5, g, kGroup);
}
void join(const Ped& p) {
    vh::invoke<void>(id::SET_PED_RELATIONSHIP_GROUP_HASH, p, kGroup);
    vh::invoke<void>(id::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP, p, FALSE, kGroup);
}
void end() { vh::invoke<void>(id::REMOVE_RELATIONSHIP_GROUP, kGroup); }
}  // namespace ally

void setupZombie(Zombie& z, const Ped& target) {
    const Ped& p = z.ped;
    ally::join(p);
    ally::against(target);
    const bool buried = zanim::bury(z);
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, p, buried ? FALSE : TRUE);  // la creation async les laisse invisibles
    vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, p, TRUE, TRUE);
    vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, kBuf);
    setHealth(p, kBuf);
    z.lastHp = health(p);
    z.hp = z.species >= 0 ? g_species[z.species].hp : bodyUnits(g_round);
    antiKnockdown(p);
    z.blip = addZombieBlip(p);
    logf("%s : %.1f PV (balles corps), tete %.2f, reserve du jeu %d", z.species >= 0 ? g_species[z.species].name : "zombie",
         z.hp, headUnits(z), z.lastHp);
    vh::invoke<void>(id::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, p, TRUE);
    vh::invoke<void>(id::SET_PED_KEEP_TASK, p, TRUE);
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 7, TRUE);   // AlwaysFight
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 23, TRUE);  // CanFightArmedPedsWhenNotArmed
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 43, TRUE);  // DisableFleeFromCombat
    vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 8, FALSE);  // AlwaysFlee
    vh::invoke<void>(id::SET_PED_FLEE_ATTRIBUTES, p, 0, FALSE);
    if (z.species >= 0) vh::invoke<void>(id::SET_PED_COMBAT_MOVEMENT, p, 2);  // avance vers la cible
    if (sky::on() || buried) {
        z.nextTask = 0;  // skymap.h le conduit des le prochain tour ; sinon updateZombies, une fois sorti du sol
        return;
    }
    if (z.runner && z.species < 0 && gameCombat(z.species)) {
        vh::invoke<void>(id::TASK_COMBAT_PED, p, target, 0u, 0, 0, 0);
        z.engaged = true;
    } else {
        chase(z, target);  // les animaux aussi : en combat des le depart, ils s'eparpillaient (issue #8)
    }
    z.nextTask = now() + 2500;
}

// Le chien demande, sinon un chien du jeu, sinon un zombie (-1).
int usableSpecies(int sp) {
    if (sp >= 0 && g_species[sp].ok) return sp;
    for (int i = 0; i < int(std::size(g_species)); ++i)
        if (g_species[i].ok) return i;
    return -1;
}

bool seen(Vector3 at) {  // peut-etre a l'ecran de ce PC
    const float cam[3] = {g_cam.pos.x, g_cam.pos.y, g_cam.pos.z}, to[3] = {at.x, at.y, at.z};
    return rules::inView(g_cam.ok, cam, g_cam.f, to);
}

// Un point pour un ennemi a cet endroit ? 0 : non (pas de sol, eau, hors de la zone), 1 : sol en pente ou sous un toit,
// 2 : terrain degage a la hauteur du joueur. pos.z est mis au sol.
int groundFor(Vector3& pos, float playerZ, bool anyZone = false) {
    if (g_zone >= 0 && !anyZone && zoneGap(pos) > g_zones[size_t(g_zone)].radius - 4.f) return 0;
    float high = 0.f, low = 0.f, gz = 0.f;
    const bool hasHigh = groundZ(pos.x, pos.y, playerZ + 15.f, &high), hasLow = groundZ(pos.x, pos.y, playerZ + 2.f, &low);
    const bool open = rules::pickGround(hasHigh, high, hasLow, low, playerZ, true, &gz);
    if (!open && !rules::pickGround(hasHigh, high, hasLow, low, playerZ, false, &gz)) return 0;
    float water = 0.f;
    const bool wet = waterZ(pos.x, pos.y, playerZ + 15.f, &water);
    if (rules::underWater(wet, water, gz, playerZ)) return 0;  // port, bassins
    pos.z = gz + 0.2f;
    return open ? 2 : 1;
}
int zoneDiff() { return g_zone >= 0 ? g_zones[size_t(g_zone)].diff : 0; }

// ---------------------------------------------------------------------------------------------------------------
// Chemins a pied (issue Undead 8) : au zoo, des zombies apparaissaient de l'autre cote d'une cloture et y restaient. Le
// jeu calcule un chemin par seconde au plus, sans bloquer : le mod en demande un en continu, soit pour un ennemi qui
// n'avance plus, soit pour un point autour du joueur. Les points bons servent aux apparitions suivantes ; un ennemi
// sans chemin (deux refus) est refait ailleurs (rules::shouldRecycle).
// ---------------------------------------------------------------------------------------------------------------
namespace paths {
constexpr uint64_t kEvery = 1050;
rules::Spots g_spots;
int g_query = 0;
uint64_t g_askedAt = 0, g_nextAsk = 0, g_logAt = 0;
Vector3 g_from, g_to;
uint16_t g_zid = 0;  // ennemi concerne ; 0 : un point d'apparition
int g_yes = 0, g_no = 0;

void drop() {
    if (g_query > 0) vh::invoke<bool>(id::NAVMESH_PATH_CLEAR, g_query);
    g_query = 0;
}
void reset() {
    drop();
    g_spots.v.clear();
    g_yes = g_no = 0;
    g_logAt = now();
}
void ask(const Ped& ped, Vector3 from, Vector3 to, uint16_t zid, uint64_t t) {
    const int q = vh::invoke<int>(id::NAVMESH_REQUEST_PATH, ped, from, to, 1);
    if (q <= 0) {  // le jeu vient d'en calculer un pour quelqu'un d'autre
        g_nextAsk = t + 200;
        return;
    }
    g_query = q, g_askedAt = t, g_nextAsk = t + kEvery;
    g_from = from, g_to = to, g_zid = zid;
}
rules::Walk result() {
    if (!vh::invoke<bool>(id::NAVMESH_PATH_FOUND, g_query)) return rules::Walk::No;
    const int n = std::min(vh::invoke<int>(id::NAVMESH_PATH_POINTS, g_query), 256);
    if (n <= 0) return rules::Walk::Unknown;
    Vector3 at = g_from;
    float length = 0.f;
    for (int i = 0; i < n; ++i) {
        const Vector3 next = vh::invoke<Vector3>(id::NAVMESH_PATH_POINT, g_query, i);
        length += dist(at, next);
        at = next;
    }
    const float dx = at.x - g_to.x, dy = at.y - g_to.y;
    return rules::walkResult(true, std::sqrt(dx * dx + dy * dy), at.z - g_to.z, length, dist(g_from, g_to));
}
void answer(rules::Walk w, uint64_t t) {
    if (w == rules::Walk::Unknown) return;
    const bool ok = w == rules::Walk::Yes;
    if (!g_zid) {
        ++(ok ? g_yes : g_no);
        g_spots.add({g_from.x, g_from.y, g_from.z, g_to.x, g_to.y, t, ok});
        return;
    }
    for (Zombie& z : g_z) {
        if (z.zid != g_zid || z.dead) continue;
        if (ok) z.cuts = 0, z.cutSince = 0;
        else if (g_spots.count(g_to.x, g_to.y, t) && ++z.cuts >= 2 && !z.cutSince) {  // sinon : le joueur est perche, personne ne l'atteint
            z.cutSince = t;
            logf("ennemi sans chemin jusqu'au joueur (%.0f m) : il sera refait ailleurs", dist(g_from, g_to));
        }
    }
}
// A chaque image, chez l'hote ou en solo.
void tick(uint64_t t) {
    if (g_query > 0) {
        const int st = vh::invoke<int>(id::NAVMESH_PATH_STATUS, g_query);
        if (st == 2 && t - g_askedAt < 3000) return;
        if (st == 1) answer(result(), t);
        drop();
        return;
    }
    if (t < g_nextAsk) return;
    if (t - g_logAt > 30000) {
        if (g_yes + g_no) logf("chemins verifies : %d points bons, %d coupes du joueur", g_yes, g_no);
        g_logAt = t;
    }
    Vector3 c;
    if (coop::hostGame()) {
        if (!coop::spawnCenter(&c)) return;
    } else {
        const Ped p = me();
        if (!exists(p) || isDead(p)) return;
        c = coords(p);
    }
    // Un ennemi suspect d'abord ; un tour sur deux tant qu'il manque de bons points.
    static bool turn = false;
    turn = !turn;
    Zombie* worst = nullptr;
    if (turn || g_spots.count(c.x, c.y, t) >= 4)
        for (Zombie& z : g_z)
            if (!z.dead && z.suspect && t - z.askedAt > 3000 && exists(z.ped) && (!worst || z.askedAt < worst->askedAt)) worst = &z;
    if (worst) {
        worst->askedAt = t;
        ask(worst->ped, coords(worst->ped), worst->prey, worst->zid, t);
        return;
    }
    const rules::Range range = rules::spawnRange(zoneDiff(), false);
    for (int i = 0; i < 6; ++i) {
        const float a = frand(0.f, 6.2831853f), d = frand(range.lo, range.hi + 2.f);
        Vector3 pos = c;
        pos.x += std::cos(a) * d, pos.y += std::sin(a) * d;
        if (groundFor(pos, c.z) != 2 || g_spots.known(pos.x, pos.y, pos.z, c.x, c.y, t) != rules::Walk::Unknown) continue;
        ask(Ped{}, pos, c, 0, t);
        return;
    }
    g_nextAsk = t + 250;
}
}  // namespace paths

void spawnZombie() {
    Ped p = me();
    Vector3 c;
    if (coop::hostGame()) {  // autour d'un joueur vivant au hasard
        if (!coop::spawnCenter(&c)) return;
        coop::Target tg;
        if (!coop::nearest(c, &tg)) return;
        p = tg.ped;
    } else {
        if (!exists(p) || isDead(p)) return;
        c = coords(p);
    }
    int sp = -1;
    if (g_special) {
        if (g_queue.empty()) {
            g_toSpawn = 0;
            return;
        }
        sp = usableSpecies(g_queue.front());
    }
    ZModel* m = nullptr;
    if (sp < 0 && !(m = nextModel())) return;
    const char* name = sp >= 0 ? g_species[sp].name : m->name;
    const uint64_t key = sp >= 0 ? g_species[sp].key : m->key;

    // Un chemin mene au joueur, terrain degage a sa hauteur, hors de l'ecran ; en secours, un point visible, puis un sol en
    // pente, puis un point coupe du joueur (tout vaut mieux que rien : il sera refait ailleurs).
    // Jamais sur un toit : les zombies y restaient plantes (issue #8).
    constexpr int kTries = 24;
    Vector3 pos = c, spare = c;
    bool placed = false;
    int spareRank = 0;
    float spareD = 0.f;
    const int diff = zoneDiff();
    const uint64_t at = now();
    const bool rises = sp < 0 && zanim::active();  // il sort du sol : il peut le faire sous les yeux du joueur
    if (sky::on()) {  // points fixes du plan
        if (!sky::spawn(c, &pos, rises)) return;
        placed = true;
    } else {  // d'abord un point dont on sait qu'un chemin mene au joueur
        const rules::Range range = rules::spawnRange(diff, sp >= 0);
        rules::Spot* s = paths::g_spots.pick(c.x, c.y, at, range.lo, range.hi + 4.f, unsigned(g_rng()), [&](const rules::Spot& s) {
            Vector3 v = c;
            v.x = s.x, v.y = s.y, v.z = s.z;
            return (rises || !seen(v)) && (g_zone < 0 || zoneGap(v) < g_zones[size_t(g_zone)].radius - 4.f);
        });
        if (s) pos.x = s->x, pos.y = s->y, pos.z = s->z, s->used = at, placed = true;
    }
    for (int tries = 0; tries < kTries && !placed; ++tries) {
        float a = frand(0.f, 6.2831853f);
        const rules::Range range = rules::spawnRange(tries < kTries / 2 ? diff : 0, sp >= 0);  // rien de cache pres du joueur : plus loin
        const float d = frand(range.lo, range.hi);
        const bool lastTry = tries == kTries - 1;
        if (lastTry && g_zone >= 0) {  // dernier essai : vers le centre de la zone
            const Vector3 zc = g_zones[size_t(g_zone)].pos;
            a = std::atan2(zc.y - c.y, zc.x - c.x);
        }
        pos.x = c.x + std::cos(a) * d;
        pos.y = c.y + std::sin(a) * d;
        const int ground = groundFor(pos, c.z, lastTry);
        if (!ground) continue;
        const bool cut = paths::g_spots.known(pos.x, pos.y, pos.z, c.x, c.y, at) == rules::Walk::No;  // derriere une cloture
        if (ground == 2 && !cut && (rises || !seen(pos))) placed = true;
        else if (const int rank = cut ? 1 : ground + 1; rank > spareRank || (rank == spareRank && d > spareD)) spare = pos, spareRank = rank, spareD = d;
    }
    if (!placed && spareRank) pos = spare, placed = true;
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
            if (idx < int(kOwnModels) && !ownReady()) useOldModels();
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
    z.born = z.lastNear = z.lastMove = now();
    if (sky::on()) vh::invoke<void>(0x12B7F8D164611CE5ull, z.ped, TRUE);  // SET_ENTITY_LOAD_COLLISION_FLAG : des collisions completes, meme loin du joueur
    z.anchor = pos;
    z.prey = c;
    z.nextVoice = z.born + uint64_t(frand(300.f, 2500.f));
    setupZombie(z, p);
    z.lastPos = pos;
    z.lastPosAt = nowMs();
    static uint16_t nextZid = 0;
    if (++nextZid == 0) ++nextZid;
    z.zid = nextZid;
    g_z.push_back(z);
    if (coop::hostGame()) coop::zombieSpawned(g_z.back(), key);
    if (g_special && !g_queue.empty()) g_queue.pop_front();
    --g_toSpawn;
    logf("%s cree a %.0f m (%s), reste a creer %d", name, dist(pos, c), z.runner ? "coureur" : "marcheur", g_toSpawn);
}

namespace hounds {
void stand(Zombie& z, float floor);
void dress(Zombie& z);
void undress(Zombie& z);
void end();
}
void deleteAllZombies() {
    hounds::end();
    for (Zombie& z : g_z) {
        zanim::endDust(z);
        hounds::undress(z);
        removeBlip(z.blip);
        deleteEntity(z.ped);
    }
    g_z.clear();
}

// Combien de chiens a tuer pour finir la manche speciale : 20 a la manche 5, puis 24, 28... 40 au plus. Jamais plus de
// kHoundsAtOnce vivants en meme temps : un nouveau n'arrive que quand un autre est mort.
constexpr int kHoundsAtOnce = 5;
int houndCount(int tier) { return std::min(16 + 4 * std::max(tier, 1), 40); }

void startRound(int n) {
    g_round = n;
    g_special = n % 5 == 0;
    if (g_special) {
        g_queue.assign(size_t(houndCount(tierOf(n))), kHound);
        g_toSpawn = int(g_queue.size());
        g_maxAlive = kHoundsAtOnce;
        g_runnerChance = 1.f;
        g_spawnEvery = 1000;
        g_banner = fmt(T("MANCHE %d : %s", "ROUND %d: %s"), n, specialName());
    } else {
        g_queue.clear();
        g_toSpawn = std::min(4 + 2 * n + (n * n) / 4, 150);
        g_maxAlive = std::min(5 + n, 16);
        g_runnerChance = std::min(0.85f, 0.1f + 0.05f * float(n - 1));
        g_spawnEvery = uint64_t(std::max(450, 1600 - 110 * n));
        g_banner = fmt(T("MANCHE %d", "ROUND %d"), n);
    }
    g_nextSpawn = now() + 1500;
    g_phase = Phase::Wave;
    g_bannerUntil = 0;
    g_roundFxAt = now();
    play(n == 1 && g_sfx[S_FIRST].ok() ? S_FIRST : g_special ? S_SPECIAL : S_ROUND);
    if (coop::hostGame()) coop::phaseChanged();
    logf("manche %d%s : %d ennemis, %d en meme temps, %.0f %% de coureurs, corps %.1f balles, tete %d balle(s)", n,
         g_special ? " (speciale)" : "", g_toSpawn, g_maxAlive, g_runnerChance * 100.f, bodyUnits(n), headShots(n));
}

// ---------------------------------------------------------------------------------------------------------------
// Bonus : un zombie tue a une petite chance (ZombieMode.ini, [jeu] bonus_chance, en %) d'en laisser un, tire au
// hasard parmi les quatre, la ou il tombe (drops.h). Passer dessus l'active tout de suite.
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
double g_bonusLeft[B_COUNT] = {};  // ms restantes des bonus en cours
uint64_t g_bonusFxAt = 0, g_nukeUntil = 0;
int g_bonusFx = 0;
Vector3 g_lastDeath{};  // dernier ennemi tombe : la manche speciale y laisse ses munitions
bool g_haveDeath = false;
namespace drops {  // drops.h
void clear();
void spawn(int b, Vector3 body);
void frame(uint64_t t, double dt);
void begin();
void end();
void release();
}
bool bonusOn(BonusId b) { return g_bonusLeft[b] > 0; }
void resetBonuses() {
    std::fill(g_bonusLeft, g_bonusLeft + B_COUNT, 0.0);
    g_bonusFxAt = g_nukeUntil = 0;
    g_haveDeath = false;
    drops::clear();
}
void maybeDropBonus(Vector3 at) {
    if (frand(0.f, 100.f) >= float(C.bonusChance)) return;
    float total = 0;
    for (const BonusDef& b : kBonus) total += b.weight;
    float r = frand(0.f, total);
    int pick = 0;
    for (; pick < B_COUNT - 1; ++pick) {
        r -= kBonus[pick].weight;
        if (r < 0) break;
    }
    drops::spawn(pick, at);
}

// Les chiens portent les flammes que le jeu met sur un corps en feu, mais ne sont pas « en feu » pour le jeu : le vrai feu les
// tuait en 2 s, avec les cris (essai du 2026-12-30). Morts, ils partent dans une petite explosion de flammes et leur corps
// disparait aussitot.
namespace hounds {
constexpr uint32_t kFireCore = 0xFEDB9F90u;  // dictionnaire fire_core
constexpr uint64_t kFxRequest = 0x43F2B1700D4DCAC4ull, kFxLoaded = 0x6EC70A299A448D0Dull;
constexpr uint64_t kFxLoopBone = 0x4F8D9BFB6F7973B3ull;   // (effet, entite, os, v3, v3, taille, 4 bool, int) -> effet
constexpr uint64_t kFxEvolve = 0x4F05327FC98B0C76ull;     // (effet, reglage, valeur, bool)
constexpr uint64_t kSetProofs = 0x9076F4470511F663ull;    // (entite, masque, bool) ; 2 = flammes
constexpr uint64_t kMutePain = 0x6BF04F17565BE3E1ull;     // DISABLE_PED_PAIN_AUDIO
constexpr uint64_t kAiMelee = 0x22BE8DAB99B9F212ull, kAiMeleeReset = 0x2E29C3C0B91A9583ull;  // force des coups des PNJ
constexpr uint64_t kSpeedOf = 0x5ACC207E04945AEFull;      // GET_ENTITY_SPEED
constexpr uint64_t kGetsUp = 0x0D0FF113D58B1E2Aull;       // IS_PED_GETTING_UP
constexpr uint64_t kMaxPace = 0xBD882D146BFE0D2Dull, kVelocity = 0x27306B56B7FA2D4Eull;  // allure la plus haute, a redire a chaque image
// La taille allonge aussi la foulee : a 2, ils couraient a 15 m/s (essai du 2026-12-30). La cadence n'y change presque rien.
constexpr float kSize = 1.3f, kTopSpeed = 6.8f;           // m/s
struct Flame { const char* fx; const char* bone; };
constexpr Flame kFlame[] = {{"fire_ped_body", "skel_spine2"}, {"fire_ped_hip", "skel_pelvis"}, {"fire_ped_limb", "skel_neck1"}};
constexpr int kMolotov = 2;            // eExplosionTag du jeu (molotov) : une gerbe de flammes, sans souffle
constexpr uint64_t kFlames = 900;      // ce que dure la gerbe avant que le mod l'eteigne
uint64_t g_fireUntil = 0;              // le joueur ne prend pas feu jusque-la
struct Burst { Vector3 at; uint64_t until; };
std::vector<Burst> g_bursts;

// Taille : la fonction du jeu (corps, animations et collisions ensemble), adresses de la 1.0.2.1 verifiees avant l'appel.
constexpr uint64_t kEntityOf = 0x350170, kBodyOf = 0x4E726B0, kSetSize = 0x29688F0, kGetSize = 0x522CF70;
constexpr uint8_t kHeads[4][8] = {{0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x56, 0x71}, {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D},
                                  {0xC5, 0xFA, 0x10, 0x41, 0x30, 0xC5, 0xF8, 0x2E}, {0xC5, 0xFA, 0x10, 0x41, 0x3C, 0xC5, 0xF0, 0x57}};
bool sizeReady() {
    static int ok = -1;
    if (ok < 0) {
        ok = getGameVersion() == vspawn::kBuild && vspawn::imageRange();
        const uint64_t at[4] = {kEntityOf, kBodyOf, kSetSize, kGetSize};
        for (int i = 0; ok && i < 4; ++i)
            ok = readable(vspawn::g_imgLo + at[i], 8) && !memcmp(reinterpret_cast<const void*>(vspawn::g_imgLo + at[i]), kHeads[i], 8);
        logf("taille des chiens : fonctions du jeu %s", ok ? "trouvees" : "introuvables, taille normale");
    }
    return ok == 1;
}
float callSize(uint64_t img, const Entity* e, float size) {  // 0 = refuse
    __try {
        const uint64_t ped = reinterpret_cast<uint64_t (*)(const Entity*)>(img + kEntityOf)(e);
        if (!ped) return 0.f;
        const uint64_t body = reinterpret_cast<uint64_t (*)(uint32_t)>(img + kBodyOf)(*reinterpret_cast<uint32_t*>(ped + 0x9C));
        if (!body) return 0.f;
        reinterpret_cast<void (*)(uint64_t, float)>(img + kSetSize)(body, size);
        return reinterpret_cast<float (*)(uint64_t)>(img + kGetSize)(body);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0.f;
    }
}
void grow(Zombie& z) {
    static int logs = 0;
    if (!sizeReady()) return;
    const float got = callSize(vspawn::g_imgLo, &z.ped, kSize);
    if (got > 0.f) z.size = got;
    if (got > 1.f && !z.copy) {  // son origine monte avec ses pattes : ne pas le laisser les pieds dans le sol
        const Vector3 c = coords(z.ped);
        vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, z.ped, Vector3{c.x, c.y, c.z + 0.45f * (got - 1.f)}, TRUE, TRUE, FALSE, -1.f);
    }
    if (++logs <= 10) logf("chien %u : taille %.2f%s", unsigned(z.zid), got, got > 0.f ? "" : " (refusee par le jeu)");
}

// Jamais les pattes dans le sol, sur toutes les cartes. Debout ou en course, le milieu d'un chien est a 0,42 m du sol fois sa
// taille (mesure dans la salle de test). Plus bas, il est remonte sans a-coup et sans toucher a son elan.
constexpr float kStand = 0.42f;
void stand(Zombie& z, float floor) {
    Vector3 c = coords(z.ped);
    const float gap = floor + kStand * z.size - c.z;
    if (gap < 0.02f) return;
    if (gap < 0.8f && (vh::invoke<bool>(id::IS_PED_RAGDOLL, z.ped) || vh::invoke<bool>(kGetsUp, z.ped))) return;
    static int logs = 0;
    static uint64_t next = 0;
    if (gap > 0.1f && logs < 20 && now() >= next) next = now() + 1000, ++logs, logf("chien %u : %.2f m dans le sol, remonte", unsigned(z.zid), gap);
    c.z += gap > 0.4f ? gap : std::min(gap, std::max(0.04f, gap * 0.4f));
    vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, z.ped, c, TRUE, TRUE, FALSE, -1.f);
    Vector3 v = vh::invoke<Vector3>(kVelocity, z.ped, 0);
    if (v.z < 0.f) v.z = 0.f, vh::invoke<void>(id::SET_ENTITY_VELOCITY, z.ped, v);  // il tombait
}

// Jamais plus vite que kTopSpeed : l'allure baisse, et ce qui depasse encore est retire de sa vitesse a plat.
void brake(Zombie& z, float speed) {
    z.stride = std::clamp(z.stride + (speed > kTopSpeed ? -0.05f : 0.01f), 1.8f, 3.f);
    vh::invoke<void>(kMaxPace, z.ped, z.stride);
    if (speed <= kTopSpeed) return;
    Vector3 v = vh::invoke<Vector3>(kVelocity, z.ped, 0);
    const float flat = std::hypot(v.x, v.y);
    if (!(flat > kTopSpeed)) return;
    v.x *= kTopSpeed / flat, v.y *= kTopSpeed / flat;
    vh::invoke<void>(id::SET_ENTITY_VELOCITY, z.ped, v);
}

void undress(Zombie& z) {
    for (int& fx : z.flames) {
        if (fx > 0 && vh::invoke<bool>(zanim::kFxExists, fx)) vh::invoke<void>(zanim::kFxStop, fx, FALSE);
        fx = 0;
    }
}

void dress(Zombie& z) {
    static int logs = 0;
    if (z.flames[0]) return;
    if (!vh::invoke<bool>(kFxLoaded, kFireCore)) return vh::invoke<void>(kFxRequest, kFireCore);  // a l'image suivante
    vh::invoke<void>(kSetProofs, z.ped, 2u, FALSE);
    vh::invoke<void>(kMutePain, z.ped, TRUE);
    grow(z);
    for (size_t i = 0; i < std::size(kFlame); ++i) {
        const int bone = vh::invoke<int>(id::GET_PED_BONE_INDEX, z.ped, int(joaat(kFlame[i].bone)));
        int fx = 0;
        if (bone >= 0) {
            vh::invoke<void>(zanim::kFxAsset, kFireCore);
            fx = vh::invoke<int>(kFxLoopBone, joaat(kFlame[i].fx), z.ped, bone, Vector3{}, Vector3{}, z.size, FALSE, FALSE, FALSE, FALSE, 0);
        }
        if (fx) {  // sans « strength », ces effets ne sortent presque rien
            vh::invoke<void>(kFxEvolve, fx, int(joaat("strength")), 1.f, FALSE);
            vh::invoke<void>(kFxEvolve, fx, int(joaat("size")), 0.5f, FALSE);
        }
        z.flames[i] = fx ? fx : -1;
        if (++logs <= 12) logf("chien %u : %s sur %s (os %d) -> effet %d", unsigned(z.zid), kFlame[i].fx, kFlame[i].bone, bone, fx);
    }
}

void burst(Zombie& z) {
    Vector3 at = coords(z.ped);
    undress(z);
    vh::invoke<void>(id::SET_ENTITY_VISIBLE, z.ped, FALSE);
    vh::invoke<void>(id::STOP_ENTITY_FIRE, z.ped, FALSE, FALSE);
    if (deleteEntity(z.ped)) z.diedAt = 0;  // sinon le corps, deja invisible, part avec les autres
    vh::invoke<void>(id::ADD_EXPLOSION, at, kMolotov, 0.f, TRUE, FALSE, 0.f);  // aucun degat
    const uint64_t t = now();
    g_bursts.push_back({at, t + kFlames});
    g_fireUntil = std::max(g_fireUntil, t + 3000);
}

void end() {  // fin de partie, ou manche suivante chez un invite
    if (g_fireUntil) vh::invoke<void>(kAiMeleeReset);
    if (g_fireUntil && exists(me())) {
        vh::invoke<void>(id::STOP_ENTITY_FIRE, me(), FALSE, FALSE);
        vh::invoke<void>(id::STOP_FIRE_IN_RANGE, coords(me()), 80.f);
    }
    g_fireUntil = 0;
    g_bursts.clear();
}

// A chaque image, solo, hote et invite.
void tick(uint64_t t) {
    for (Zombie& z : g_z) {
        if (z.species < 0 || z.dead || !exists(z.ped)) continue;
        g_fireUntil = t + 3000;
        dress(z);
        if (!sky::on()) {  // en ville, le sol du jeu ; sur nos cartes, sky::lift s'en charge
            const Vector3 c = coords(z.ped);
            float floor = 0.f;
            if (groundZ(c.x, c.y, c.z + 0.6f, &floor) && c.z - floor > -0.6f) stand(z, floor);
        }
        vh::invoke<void>(kAiMelee, 1.f / 3.f);  // les coups que le jeu leur fait donner, en plus des morsures du mod
        // Allume par la gerbe d'un autre, un cocktail... : le vrai feu le tuerait
        if (vh::invoke<bool>(id::IS_ENTITY_ON_FIRE, z.ped)) vh::invoke<void>(id::STOP_ENTITY_FIRE, z.ped, FALSE, FALSE);
    }
    for (size_t i = g_bursts.size(); i-- > 0;)
        if (t >= g_bursts[i].until) {
            vh::invoke<void>(id::STOP_FIRE_IN_RANGE, g_bursts[i].at, 2.5f);
            g_bursts.erase(g_bursts.begin() + std::ptrdiff_t(i));
        }
    if (!g_fireUntil) return;
    const Ped p = me();
    if (!exists(p)) return;
    if (t < g_fireUntil) {
        vh::invoke<void>(id::STOP_ENTITY_FIRE, p, FALSE, FALSE);
    } else {  // plus aucun chien : rien ne reste a bruler
        vh::invoke<void>(id::STOP_FIRE_IN_RANGE, coords(p), 80.f);
        vh::invoke<void>(kAiMeleeReset);
        g_fireUntil = 0;
    }
}
}  // namespace hounds

int rewardOf(const Zombie& z) {
    if (z.species < 0) return 60;
    return int(float(g_species[z.species].reward) * (1.f + 0.25f * float(tierOf(g_round) - 1)));
}

// KILLER : -1 ou soi = le joueur de ce PC ; en coop (hote), un autre emplacement = un invite, qui touche la prime.
void killEnemy(Zombie& z, const char* why, bool finish, int idx, int killer = -1, bool dbl = false) {
    removeBlip(z.blip);
    z.dead = true;
    z.diedAt = now();
    const bool there = exists(z.ped);
    if (there) g_lastDeath = coords(z.ped), g_haveDeath = true;
    const bool mine = killer < 0 || killer == coop::mySlot();
    const bool head = strcmp(why, "tete") == 0, nuke = strcmp(why, "nuke") == 0;
    const int reward = rewardOf(z) * ((mine ? bonusOn(B_DOUBLE) : dbl) ? 2 : 1);
    if (mine) {
        ++g_kills;
        g_money += reward;
        if (!nuke && there && playing()) maybeDropBonus(g_lastDeath);
        popup(fmt("+%d", reward), head ? 0xFFD54AFF : 0xF2E6B0FF);
    }
    if (z.species >= 0 && there) hounds::burst(z);
    else if (finish) finishOff(z.ped);
    if (coop::hostGame()) coop::zombieKilled(z, mine ? coop::mySlot() : killer, reward, head, nuke);
    logf("ennemi %d (%s) tue : %s, %d coups%s", idx, z.species >= 0 ? g_species[z.species].name : "zombie", why, z.hits,
         mine ? "" : fmt(" (par le joueur %d)", killer + 1).c_str());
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

// Degats affiches a droite de l'ennemi touche, facon Fortnite : blanc au corps, jaune a la tete. Le nombre est le
// vrai compte du mode : une balle dans le corps = 1 unite = 30, une balle dans la tete vaut bien plus.
namespace dmg {
struct Num {
    Vector3 at;       // point du monde, un peu a droite de l'ennemi vu de la camera
    Ped ped;
    int value;
    bool gold, kill;
    uint64_t t;
    float lift, shown;  // place laissee aux nombres plus recents (hauteur d'ecran), voulue et affichee
};
constexpr float kPerUnit = 30.f;
constexpr uint64_t kLife = 1000;
std::vector<Num> g_nums;

void add(const Zombie& z, float units, bool head) {
    if (!C.damageNumbers || units <= 0.f) return;
    // coup mortel d'office (explosion, mort instantanee) : ce qui lui restait
    const float full = z.species >= 0 ? g_species[z.species].hp : bodyUnits(g_round), left = z.copy ? full : std::max(z.hp, 1.f);
    Num n{};
    n.value = std::max(1, int((units >= 1e5f ? left : units) * kPerUnit + 0.5f));
    n.gold = head;
    n.kill = units >= 1e5f || (!z.copy && units >= z.hp - 0.001f);
    n.ped = z.ped;
    n.t = now();
    n.at = coords(z.ped);
    n.at.z += z.species >= 0 ? 0.35f : 0.45f;
    if (head) {
        const int bone = vh::invoke<int>(id::GET_PED_BONE_INDEX, z.ped, int(joaat("skel_head")));
        const Vector3 h = bone >= 0 ? vh::invoke<Vector3>(id::GET_WORLD_POSITION_OF_ENTITY_BONE, z.ped, bone) : n.at;
        if (dist(h, n.at) < 2.f) n.at = h;
    }
    const Vector3 cam = vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_COORD);
    const float dx = n.at.x - cam.x, dy = n.at.y - cam.y, d = std::sqrt(dx * dx + dy * dy);
    if (d > 0.1f && d < 1000.f) n.at.x += dy / d * 0.38f, n.at.y -= dx / d * 0.38f;
    for (Num& o : g_nums)
        if (o.ped == n.ped) o.lift += head || n.kill ? 0.05f : 0.038f;
    if (g_nums.size() >= 24) g_nums.erase(g_nums.begin());
    g_nums.push_back(n);
}

// Point du monde -> ecran (0 a 1). Le jeu repond ; s'il se tait, le calcul avec sa camera.
bool toScreen(Vector3 p, float* sx, float* sy) {
    alignas(16) uint64_t bx[2] = {}, by[2] = {};
    const bool ok = vh::invoke<bool>(id::GET_SCREEN_COORD_FROM_WORLD_COORD, p, reinterpret_cast<uint64_t>(bx), reinterpret_cast<uint64_t>(by));
    float nx = 0.f, ny = 0.f;
    std::memcpy(&nx, bx, 4);
    std::memcpy(&ny, by, 4);
    const Vector3 cam = vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_COORD), rot = vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_ROT, 2);
    const float fov = vh::invoke<float>(id::GET_GAMEPLAY_CAM_FOV);
    const intro::V3 f = intro::direction({rot.x, rot.y, rot.z});
    const float flat = std::max(1e-4f, std::sqrt(f.x * f.x + f.y * f.y));
    const float rx = f.y / flat, ry = -f.x / flat;                                  // droite de la camera
    const float ux = -f.z * f.x / flat, uy = -f.z * f.y / flat, uz = flat;          // haut de la camera
    const float dx = p.x - cam.x, dy = p.y - cam.y, dz = p.z - cam.z, depth = dx * f.x + dy * f.y + dz * f.z;
    if (!(depth > 0.2f)) return false;  // derriere la camera
    const float th = std::tan(std::clamp(fov, 10.f, 130.f) * 0.5f * intro::kPi / 180.f);
    const float aspect = float(std::max(1, GetSystemMetrics(SM_CXSCREEN))) / float(std::max(1, GetSystemMetrics(SM_CYSCREEN)));
    const float cx = 0.5f + (dx * rx + dy * ry) / depth / (2.f * th * aspect), cy = 0.5f - (dx * ux + dy * uy + dz * uz) / depth / (2.f * th);
    static int logs = 0;
    static uint64_t last = 0;
    if (logs < 5 && now() - last > 1500) {
        last = now(), ++logs;
        logf("degats affiches : jeu %d (%.3f %.3f), calcul (%.3f %.3f), champ %.0f", int(ok), nx, ny, cx, cy, fov);
    }
    const bool good = ok && std::isfinite(nx) && std::isfinite(ny) && (nx != 0.f || ny != 0.f);
    *sx = good ? nx : cx, *sy = good ? ny : cy;
    return *sx > -0.1f && *sx < 1.1f && *sy > -0.1f && *sy < 1.1f;
}
bool (*g_toScreen)(Vector3, float*, float*) = toScreen;  // remplace par les essais hors du jeu
}  // namespace dmg

// Chaque image : compte les coups recus par chaque ennemi et remet la reserve de PV du jeu a plein.
void trackHits() {
    static int logs = 0;
    int idx = 0;
    for (Zombie& z : g_z) {
        ++idx;
        if (z.dead || !exists(z.ped)) continue;
        if (z.species >= 0 && !z.copy) {
            const float most = g_species[z.species].speed, v = vh::invoke<float>(hounds::kSpeedOf, z.ped);
            vh::invoke<void>(id::SET_PED_MOVE_RATE_OVERRIDE, z.ped, most);
            hounds::brake(z, v);
            static int seen = 0;
            static uint64_t next = 0;
            if (v > 2.f && seen < 40 && now() >= next) next = now() + 1000, ++seen, logf("chien %u : %.1f m/s, allure %.2f", unsigned(z.zid), v, z.stride);
        }
        if (z.stall.level == 2 && !z.copy && !g_paused) pushToPrey(z);
        const int hp = health(z.ped);
        if (hp <= 0 || isDead(z.ped)) {
            if (now() >= g_nukeUntil) dmg::add(z, 1e6f, false);
            if (z.copy) {  // copie tuee par le jeu chez un invite : l'hote decide, en attendant elle reste a terre
                coop::sendHit(z, 1e6f, false);
                removeBlip(z.blip);
                z.dead = true;
                z.diedAt = now();
                if (z.species >= 0) hounds::burst(z);
                continue;
            }
            killEnemy(z, "tue par le jeu (explosion ?)", false, idx);
            continue;
        }
        if (z.lastHp < 0 || hp > z.lastHp) {
            z.lastHp = hp;
            continue;
        }
        if (hp == z.lastHp) continue;
        const int drop = z.lastHp - hp;
        if (z.species >= 0 && drop < 6) {  // ses propres flammes ne lui font rien
            setHealth(z.ped, kBuf);
            z.lastHp = health(z.ped);
            continue;
        }
        z.lastHit = now();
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
            units = head ? headUnits(z) : (drop >= 150 ? 2.f : 1.f);
            part = head ? "tete" : "corps";
        }
        if (drop >= 6 && units < 1e5f) units *= punch::damage() * perks::damage();  // Pack a Punch, Double Tap
        if (bonusOn(B_INSTA) && units > 0.f) units = 1e6f;  // mort instantanee
        if (drop >= 6 || now() >= g_nukeUntil) dmg::add(z, units, strcmp(part, "tete") == 0);  // pas les flammes de la nuke
        if (z.copy) {  // invite : le coup part chez l'hote, qui tient les PV ; la copie reste debout en attendant
            if (units > 0.f) coop::sendHit(z, units, strcmp(part, "tete") == 0);
            ++z.hits;
            setHealth(z.ped, kBuf);
            z.lastHp = health(z.ped);
            antiKnockdown(z.ped);
            continue;
        }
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

double nowMs();
// Le joueur vient de passer sur un bonus : effet immediat.
void useBonus(int b) {
    if (!playing() || b < 0 || b >= B_COUNT) return;
    const Ped p = me();
    if (!exists(p)) return;
    play(kBonus[b].sfx);
    g_bonusFx = b;
    g_bonusFxAt = now();
    logf("bonus ramasse : %s", kBonus[b].fr);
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
        if (coop::guestGame()) {  // l'hote fait bruler les originaux ; ici le feu sur les copies, pour le voir tout de suite
            coop::sendNuke();
            for (Zombie& z : g_z)
                if (!z.dead && z.species < 0 && exists(z.ped)) vh::invoke<void>(id::START_ENTITY_FIRE, z.ped, 1.f, 0, 0), ++n;
            g_nukeUntil = t + 4500;
            logf("bonus nuke envoye a l'hote : %d copies en feu", n);
            break;
        }
        for (Zombie& z : g_z) {
            if (z.dead || !exists(z.ped) || z.burnAt) continue;
            if (z.species < 0) vh::invoke<void>(id::START_ENTITY_FIRE, z.ped, 1.f, 0, 0);
            z.burnAt = t + uint64_t(frand(350.f, 2900.f));  // ils tombent les uns apres les autres, 3 s au plus
            z.burnBy = -1;
            ++n;
        }
        g_nukeUntil = t + 4500;
        logf("bonus nuke : %d ennemis en feu", n);
        break;
    }
    }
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
    drops::frame(t, g_paused ? 0.0 : dt);
    const Ped p = me();
    hounds::tick(t);
    if (g_nukeUntil && t < g_nukeUntil && exists(p)) vh::invoke<void>(id::STOP_ENTITY_FIRE, p, FALSE, FALSE);
    int idx = 0;
    for (Zombie& z : g_z) {
        ++idx;
        if (!z.burnAt) continue;
        if (!z.dead && t >= z.burnAt && exists(z.ped) && !g_paused && !z.copy) killEnemy(z, "nuke", true, idx, z.burnBy);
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
    const Ped self = me();
    const bool co = coop::hostGame();
    if (!co && !exists(self)) return;
    const Vector3 selfPos = exists(self) ? coords(self) : Vector3{};
    const uint64_t t = now();
    const bool lastOnes = g_toSpawn <= 0 && aliveCount() <= 3;  // fin de manche : ne pas faire chercher le joueur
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
            if (co) coop::zombieGone(z);
            logf("ennemi %d disparu sans etre tue : recree", idx);
            continue;
        }
        const Vector3 zp = coords(z.ped);
        Ped p = self;
        Vector3 c = selfPos;
        if (co) {  // coop : le joueur vivant le plus proche, soi ou la marionnette d'un autre
            coop::Target tg;
            if (!coop::nearest(zp, &tg)) continue;
            if (tg.slot != z.target) z.engaged = false, z.nextTask = 0;  // change de proie
            p = tg.ped;
            c = tg.pos;
            z.target = tg.slot;
        }
        const float d = dist(zp, c);
        if (d < 25.f) z.lastNear = t;
        if (seen(zp)) z.lastSeen = t;
        if (z.rise || dist(zp, z.anchor) > 1.5f) z.anchor = zp, z.lastMove = t;
        rules::Watch w;
        w.born = z.born, w.lastNear = z.lastNear, w.lastSeen = z.lastSeen, w.lastHit = z.lastHit, w.lastMove = z.lastMove;
        w.cutSince = z.cutSince;
        z.prey = c;
        // Il ne bouge plus, ou il tourne sans se rapprocher : le mod verifiera qu'un chemin mene au joueur
        const uint64_t away = rules::notCloser(z.closing, t, d);
        z.suspect = d > 6.f && (t - z.lastMove > 5000 || away > 15000);
        if (!z.suspect && d < 6.f) z.cuts = 0, z.cutSince = 0;
        if (rules::shouldRecycle(w, t, d, z.species >= 0 || lastOnes)) {  // trop loin ou coince, et pas sous nos yeux : recree
            removeBlip(z.blip);
            deleteEntity(z.ped);
            z.dead = true;
            z.diedAt = 0;
            ++g_toSpawn;
            if (z.species >= 0) g_queue.push_back(z.species);
            if (co) coop::zombieGone(z);
            logf("ennemi %d %s (%.0f m) : recree", idx, z.cutSince ? "sans chemin jusqu'au joueur" : "trop loin ou coince", d);
            continue;
        }
        // Voix des zombies, jouees depuis le zombie (distance, direction). Cri plus souvent quand il est tout pres.
        const float dv = co && exists(self) ? dist(zp, selfPos) : d;  // voix : distance a soi, pas a la proie
        if (z.species < 0 && t >= z.nextVoice && dv < kHear && !g_zVoices.empty()) {
            if (spatialVoices() < 10) {
                const bool yell = dv < 4.f && !g_zYells.empty() && frand(0.f, 1.f) < 0.35f;
                const std::vector<Clip>& pool = yell ? g_zYells : g_zVoices;
                const Clip& c = pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(g_rng)];
                startVoice(c, float(C.zombieVolume) / 100.f, true, z.ped, zp);
                z.nextVoice = t + c.ms + uint64_t(frand(1200.f, 4500.f) * (z.runner ? 0.6f : 1.f));
            } else {
                z.nextVoice = t + 800;
            }
        }
        // Morsure des animaux : on ne compte pas sur leur IA de combat pour faire mal.
        if (z.species >= 0 && p == self && d < kBiteRange && t >= z.nextBite && !isDead(p)) {  // chez un invite : sa copie mord
            const int dmg = biteDamage(z.species, maxHealth(p));
            vh::invoke<void>(id::APPLY_DAMAGE_TO_PED, p, dmg, 0, z.ped, FALSE, 0u);
            z.nextBite = t + 1100;
        }
        if (z.rise) continue;  // il sort du sol (zanims.h)
        if (sky::on()) {  // le jeu ne connait pas ces murs
            sky::drive(z, p, zp, c, t);
            continue;
        }
        // Zombie plante loin du joueur : en combat sans pouvoir l'atteindre, le jeu lui fait jouer des cris de victoire.
        if (z.species < 0 && d > 8.f && t - z.lastMove > 4000 && t - z.nudgedAt > 4000) {
            vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, z.ped, FALSE, FALSE);
            z.engaged = false;
            z.nextTask = 0;
            z.nudgedAt = t;
        }
        if (z.species >= 0) {
            if (rules::stalled(z.stall, t, zp.x, zp.y, d, kBiteRange)) {
                static int logs = 0;
                if (++logs <= 80) logf("ennemi %d (%s) n'avance pas (%.0f m) : %s", idx, g_species[z.species].name, d,
                     z.stall.level == 2 ? "pousse par le mod" : "tache relancee");
                vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, z.ped, FALSE, FALSE);
                z.engaged = false;
                z.nextTask = 0;
            }
        }
        if (z.species < 0 && zanim::active()) {  // il marche ou court sur sa proie ; zanims.h fait l'attaque
            // Arrive, sa tache se termine : la relancer vite si le joueur recule.
            if (!z.hitAt && d > 1.3f && (t >= z.nextTask || (z.speed < 0.3f && t - z.chasedAt > 500))) {
                chase(z, p);
                z.chasedAt = t, z.nextTask = t + 2500;
            }
            continue;
        }
        if (!gameCombat(z.species) || z.stall.level) {  // jamais en combat : il court sur sa proie et mord
            if (t >= z.nextTask) {
                const bool fights = vh::invoke<bool>(id::IS_PED_IN_COMBAT, z.ped, p);  // le jeu l'y a remis tout seul
                if (fights) vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, z.ped, FALSE, FALSE);
                if (fights || d > 1.8f) chase(z, p);
                z.nextTask = t + 1000;
            }
            continue;
        }
        if (z.species >= 0 && z.engaged && d > 14.f) z.engaged = false, z.nextTask = 0;  // parti trop loin : on le rappelle
        if (!z.engaged && d < 7.f) {
            vh::invoke<void>(id::TASK_COMBAT_PED, z.ped, p, 0u, 0, 0, 0);
            z.engaged = true;
            z.nextTask = t + 2500;
        } else if (t >= z.nextTask) {
            if (z.engaged) {
                if (!vh::invoke<bool>(id::IS_PED_IN_COMBAT, z.ped, p)) vh::invoke<void>(id::TASK_COMBAT_PED, z.ped, p, 0u, 0, 0, 0);
                z.nextTask = t + 2500;
            } else {
                chase(z, p);
                z.nextTask = t + (z.species >= 0 ? 2000 : 5000);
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
int g_savedHour = -1, g_savedMinute = 0;
bool g_blackout = false;  // la partie en cours (ou qui se lance) est en Blackout

int g_mapHour = -1;         // heure voulue par la carte (map.ini), avant celle du mod
std::string g_mapWeather;   // meteo voulue par la carte, vide = ne pas toucher

// Meteo de la carte, celle d'avant rendue a la fin. Le jeu la reprend au bout d'une minute environ : redemandee avec l'heure.
namespace weather {
constexpr uint64_t kGet = 0xCBD0EB0DF539864Dull, kSet = 0x5E2192A205C1C357ull;
struct State { uint32_t from = 0, to = 0; float mix = 0.f; };
State g_was;
bool g_on = false;
int g_logs = 0;

uint32_t joaat(const std::string& n) {
    uint32_t h = 0;
    for (const char c : n) h += uint8_t(std::tolower(uint8_t(c))), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
State read() {
    alignas(16) uint64_t a[2] = {}, b[2] = {};
    alignas(16) float m[4] = {};
    vh::invoke<void>(kGet, reinterpret_cast<uint64_t>(a), reinterpret_cast<uint64_t>(b), reinterpret_cast<uint64_t>(m));
    return {uint32_t(a[0]), uint32_t(b[0]), m[0] >= 0.f && m[0] <= 1.f ? m[0] : 0.f};
}
void hold() {
    if (g_mapWeather.empty()) return;
    const uint32_t want = joaat(g_mapWeather);
    if (!g_on) g_was = read(), g_on = true, g_logs = 0;
    vh::invoke<void>(kSet, want, want, 0.f, TRUE);
    if (g_logs++ < 3) {
        const State s = read();
        logf("meteo : %s (%08X) demandee, lu %08X / %08X (avant : %08X / %08X)", g_mapWeather.c_str(), want, s.from, s.to, g_was.from, g_was.to);
    }
}
void restore() {
    if (!g_on) return;
    g_on = false;
    if (g_was.from && g_was.to) vh::invoke<void>(kSet, g_was.from, g_was.to, g_was.mix, FALSE);
    logf("meteo rendue");
}
}  // namespace weather

// Nuit pendant le mode (horloge figee), heure d'avant rendue a la fin.
void setNight(bool on) {
    if (on) weather::hold();
    else weather::restore();
    const int hour = g_mapHour >= 0 ? g_mapHour : C.nightHour < 0 && g_blackout ? 0 : C.nightHour;  // un blackout en plein jour ne se verrait pas
    if (on) {
        if (hour < 0) return;
        if (g_savedHour < 0) {
            g_savedHour = vh::invoke<int>(id::GET_CLOCK_HOURS);
            g_savedMinute = vh::invoke<int>(id::GET_CLOCK_MINUTES);
            logf("nuit : %02d:00 (il etait %02d:%02d)", hour, g_savedHour, g_savedMinute);
        }
        vh::invoke<void>(id::SET_CLOCK_TIME, hour, 0, 0, FALSE);
        vh::invoke<void>(id::PAUSE_CLOCK, TRUE, FALSE);
    } else if (g_savedHour >= 0) {
        vh::invoke<void>(id::SET_CLOCK_TIME, g_savedHour, g_savedMinute, 0, FALSE);
        vh::invoke<void>(id::PAUSE_CLOCK, FALSE, FALSE);
        logf("heure rendue : %02d:%02d", g_savedHour, g_savedMinute);
        g_savedHour = -1;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Blackout (idee de l'issue Undead 8) : toutes les lumieres de la carte eteintes. Les autres mods n'eteignent que les
// lumieres lointaines (DISABLE_LODLIGHTS) ; ici le mod met aussi a zero les multiplicateurs de lumiere du jeu (ses
// fichiers timecycle) : lampadaires, interieurs, vehicules, enseignes, fenetres et leur lumiere renvoyee. Restent la
// lune, les tirs, le feu et la lampe des armes. ViceHook les tient a chaque image et les rend quand on les libere.
// ---------------------------------------------------------------------------------------------------------------
namespace blackout {
constexpr const char* kVars[] = {"light_override_mapdata_intensity", "light_override_interior_intensity", "light_override_vehicle_intensity",
                                 "light_override_tc_synced_intensity", "global_emissive_scale", "window_emissive_intensity_multiplier",
                                 "indirect_light_emissive_multiplier", "indirect_light_local_lights_multiplier", "light_distance_intensity"};
constexpr const wchar_t* kFlag = L"UNDEAD_BLACKOUT";  // rechargement du mod (Inser) en pleine partie
bool g_on = false;
uint64_t g_checkAt = 0;  // relecture unique, quelques secondes apres, pour le journal

uint32_t joaat(const char* n) {
    uint32_t h = 0;
    for (; *n; ++n) h += uint8_t(*n), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
bool full() { return vhopt::varSet && vhopt::varClear; }  // sinon : lumieres lointaines seulement
void clearVars() {
    if (vhopt::varClear)
        for (const char* v : kVars) vhopt::varClear(joaat(v));
}
void set(bool on) {
    if (on == g_on) return;
    g_on = on;
    SetEnvironmentVariableW(kFlag, on ? L"1" : nullptr);
    vh::invoke<void>(id::DISABLE_LODLIGHTS, on ? TRUE : FALSE);
    if (!on) {
        clearVars();
        logf("blackout : lumieres rendues");
        return;
    }
    int held = 0;
    if (full())
        for (const char* v : kVars) {
            float was = -1.f;
            if (vhopt::varGet) vhopt::varGet(joaat(v), &was);
            const bool ok = vhopt::varSet(joaat(v), 0.f);
            held += ok;
            logf("blackout : %s (%.2f) %s", v, was, ok ? "a zero" : "REFUSE");
        }
    g_checkAt = now() + 8000;
    if (held) return;
    logf("blackout : ce ViceHook ne sait pas couper les lumieres proches, lumieres lointaines seulement");
    notify(T("Blackout partiel : installe le dernier ViceHook pour tout \xC3\xA9teindre.", "Partial blackout: install the latest ViceHook to kill every light."));
}
void hold() {  // le jeu peut les rallumer en chargeant un quartier
    if (!g_on) return;
    vh::invoke<void>(id::DISABLE_LODLIGHTS, TRUE);
    if (!g_checkAt || now() < g_checkAt) return;
    g_checkAt = 0;
    if (!vhopt::varGet) return;
    std::string s;
    for (const char* v : kVars) {
        float is = -1.f;
        vhopt::varGet(joaat(v), &is);
        s += fmt(" %.2f", is);
    }
    logf("blackout : relu apres 8 s (0 = eteint) :%s", s.c_str());
}
void recover() {
    wchar_t v[4] = {};
    if (!GetEnvironmentVariableW(kFlag, v, 4)) return;
    SetEnvironmentVariableW(kFlag, nullptr);
    vh::invoke<void>(id::DISABLE_LODLIGHTS, FALSE);
    clearVars();
    logf("blackout coupe par le rechargement : lumieres rendues");
}
}  // namespace blackout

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

// ---------------------------------------------------------------------------------------------------------------
// Introduction : la camera descend du ciel, passe devant le joueur, fait le tour de la zone et revient (intro.h).
// Le temps passe dans le ciel cache le chargement. Le mod ne passe que 20 a 40 fois par seconde : a chaque passage on
// donne au jeu la position 150 ms plus tard et c'est lui qui deplace la camera a chaque image.
// ---------------------------------------------------------------------------------------------------------------
namespace cine {
enum Step { S_OFF, S_SKY, S_DIVE, S_TOUR };
constexpr float kAhead = 0.15f;      // s d'avance donnee au jeu
constexpr float kSkyMin = 2.2f;      // s dans le ciel au moins
constexpr int kCurves[] = {0, 21};   // courbes de deplacement : 0 = lineaire, 21 = celle des scripts du jeu
const wchar_t* const kFlag = L"LEONIDA_UNDEAD_INTRO";  // camera en cours, retrouvee apres un rechargement (Inser)

Step g_step = S_OFF;
intro::Path g_path;
int g_id = 0;
int g_mode = 0;             // 0 et 1 : les deux courbes ; 2 : camera posee a chaque passage. Garde d'une partie a l'autre.
int g_late = 0;             // passages de suite ou la camera affichee n'est pas la ou elle devrait
uint64_t g_began = 0, g_checkAt = 0, g_from = 0, g_cutAt = 0, g_openAt = 0;
float g_skyT = 0.f;         // temps passe dans le ciel
bool g_ready = false;       // la zone est chargee : la plongee peut commencer
bool g_hurry = false;       // passer l'introduction

bool on() { return g_step != S_OFF; }
float secs(uint64_t from, uint64_t to) { return float(int64_t(to - from)) / 1000.f; }
intro::V3 in(Vector3 v) { return {v.x, v.y, v.z}; }
Vector3 out(intro::V3 v) {
    Vector3 o;
    o.x = v.x, o.y = v.y, o.z = v.z;
    return o;
}

void place(const intro::Pose& p, float s) {
    const Vector3 pos = out(p.pos), rot = out(intro::angles(p));
    if (g_mode < 2 && s > 0.f) {
        const int curve = kCurves[g_mode];
        vh::invoke<void>(id::SET_CAM_PARAMS, g_id, pos, rot, p.fov, int(s * 1000.f), curve, curve, 2, TRUE, FALSE);
        return;
    }
    vh::invoke<void>(id::SET_CAM_COORD, g_id, pos, FALSE);
    vh::invoke<void>(id::SET_CAM_ROT, g_id, rot, 2, FALSE);
    vh::invoke<void>(id::SET_CAM_FOV, g_id, p.fov);
}

intro::Pose gameCam() {
    intro::Pose p;
    p.pos = in(vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_COORD));
    const intro::V3 rot = in(vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_ROT, 2));
    p.dir = intro::direction(rot);
    p.roll = rot.y;
    p.fov = vh::invoke<float>(id::GET_GAMEPLAY_CAM_FOV);
    if (!std::isfinite(p.fov) || p.fov < 10.f || p.fov > 130.f) p.fov = 50.f;
    const float gap = intro::length(p.pos - g_path.head);
    if (!std::isfinite(gap) || gap > 30.f || !std::isfinite(intro::length(p.dir)) || !std::isfinite(p.roll)) {
        // camera du jeu inconnue : juste derriere le joueur
        p.pos = g_path.around(g_path.front + intro::kPi, 3.5f, 0.4f);
        p.dir = intro::unit(g_path.head - p.pos);
        p.roll = 0.f;
    }
    return p;
}

void stop(const char* why) {
    if (!on()) return;
    vh::invoke<void>(id::RENDER_SCRIPT_CAMS, FALSE, FALSE, 0, TRUE, FALSE, 0);
    vh::invoke<void>(id::DESTROY_CAM, g_id, FALSE);
    SetEnvironmentVariableW(kFlag, nullptr);
    g_step = S_OFF;
    g_id = 0;
    logf("intro : %s apres %.1f s (methode %d)", why, secs(g_began, now()), g_mode);
}

// Avant la teleportation. Sans camera, l'ecran de chargement revient tout seul.
void begin(const Zone& z) {
    if (on()) return;
    g_id = vh::invoke<int>(id::CREATE_CAMERA, 0x19286A9u, FALSE);  // DEFAULT_SCRIPTED_CAMERA
    if (g_id == 0 || g_id == -1) {
        logf("intro : camera impossible a creer, ecran de chargement garde");
        return;
    }
    wchar_t num[16];
    swprintf_s(num, L"%d", g_id);
    SetEnvironmentVariableW(kFlag, num);
    g_path = intro::start({z.pos.x, z.pos.y, z.pos.z + 0.65f}, z.heading, z.radius);
    g_step = S_SKY;
    g_began = g_checkAt = g_from = now();
    g_cutAt = g_openAt = 0;
    g_late = 0;
    g_ready = g_hurry = false;
    place(intro::sky(g_path, 0.f), 0.f);
    vh::invoke<void>(id::SET_CAM_ACTIVE, g_id, TRUE);
    vh::invoke<void>(id::RENDER_SCRIPT_CAMS, TRUE, FALSE, 0, TRUE, FALSE, 0);
    logf("intro : camera %d", g_id);
}

// La zone est chargee : position exacte du joueur, gros plan degage, hauteur des toits autour (fibre de travail).
void survey(const Ped& p, const Zone& z) {
    Vector3 c = coords(p);
    c.z += 0.65f;
    intro::Path path = intro::start(in(c), vh::invoke<float>(id::GET_ENTITY_HEADING, p), z.radius);
    const float front = path.front;
    for (const float turn : {0.f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f, 3.14f}) {  // pas dans un mur
        const intro::V3 at = path.around(front + turn, intro::kFaceD, 2.5f);
        float g = 0.f;
        path.front = front + turn;
        if (!groundZ(at.x, at.y, at.z, &g) || g < c.z - 0.9f) break;
        path.front = front;
    }
    float top[intro::kSamples];
    for (int i = 0; i < intro::kSamples; ++i) {
        top[i] = 0.f;
        const float a = 2.f * intro::kPi * float(i) / float(intro::kSamples);
        for (const float k : {1.f, 0.7f, 0.4f}) {
            const intro::V3 at = path.around(a, path.radius * k, 130.f);
            float g = 0.f;
            if (groundZ(at.x, at.y, at.z, &g)) top[i] = std::max(top[i], g - c.z);
        }
        if (i % 8 == 7) WAIT(0);
    }
    intro::clear(path, top);
    logf("intro : tour de %.0f m, hauteur %.0f a %.0f m", path.radius, *std::min_element(path.height, path.height + intro::kSamples),
         *std::max_element(path.height, path.height + intro::kSamples));
    g_path = path;
}

// Dans le ciel la camera va lentement : si celle affichee n'est pas ou on l'attend, la methode ne marche pas.
void check(uint64_t t) {
    if (g_mode >= 2 || !g_cam.ok || t - g_checkAt < 450) return;
    const float gap = intro::length(in(g_cam.pos) - intro::sky(g_path, secs(g_from, t)).pos);
    g_late = gap > 6.f ? g_late + 1 : 0;
    if (g_late < 4) return;
    logf("intro : methode %d, camera affichee a %.0f m de sa place", g_mode, gap);
    g_late = 0;
    g_checkAt = t;
    ++g_mode;
}

void tick(uint64_t t) {
    if (!on()) return;
    if (g_hurry && g_ready && !g_cutAt) g_cutAt = t;
    if (g_cutAt && t - g_cutAt >= 250) {
        g_openAt = t;
        stop("passee");
        return;
    }
    if (g_step == S_SKY) check(t);
    const uint64_t at = g_mode < 2 ? t + uint64_t(kAhead * 1000.f) : t;  // instant vise
    if (g_step == S_SKY && g_ready && secs(g_from, at) >= kSkyMin) {
        g_skyT = secs(g_from, at);
        g_from = at;
        g_step = S_DIVE;
    }
    if (g_step == S_DIVE && secs(g_from, at) >= intro::kDive) {
        g_from += uint64_t(intro::kDive * 1000.f);
        g_step = S_TOUR;
        intro::aim(g_path, gameCam().pos, true);
    }
    const float s = std::max(0.f, secs(g_from, at));
    if (g_step == S_SKY) {
        place(intro::sky(g_path, s), kAhead);
    } else if (g_step == S_DIVE) {
        place(intro::dive(g_path, g_skyT, s), kAhead);
    } else {
        if (secs(g_from, t) >= intro::kTour) {
            stop("finie");
            return;
        }
        const intro::Pose game = gameCam();
        intro::aim(g_path, game.pos, false);
        place(intro::tour(g_path, game, s), kAhead);
    }
}

// Rechargement du mod (Inser) en pleine introduction : rendre l'ecran et le personnage.
void recover() {
    wchar_t num[16] = {};
    if (!GetEnvironmentVariableW(kFlag, num, 16)) return;
    vh::invoke<void>(id::RENDER_SCRIPT_CAMS, FALSE, FALSE, 0, TRUE, FALSE, 0);
    vh::invoke<void>(id::DESTROY_CAM, _wtoi(num), FALSE);
    const Ped p = me();
    if (exists(p)) vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, FALSE);
    SetEnvironmentVariableW(kFlag, nullptr);
    logf("intro coupee par le rechargement : camera rendue au jeu");
}
}  // namespace cine

// Arme de depart, sur toutes les cartes : Klose K17, sinon Girardi ES9.
bool giveStartGun(const Ped& p) {
    for (const uint32_t gun : {0x5875B5DCu, 0x362C337Eu}) {
        const bool ok = weaponValid(gun) && giveWeapon(p, gun, true);
        logf("pistolet de depart (%08X) : %s", gun, ok ? "donne" : "echec");
        if (ok) return g_owned.push_back(gun), true;
    }
    return false;
}

// ---- a-coups ----
// Les 20 premieres secondes de jeu : combien d'images de plus de 60 ms, et quand. Ecrit une fois dans le journal.
// Ce que le mod coute au jeu : une ligne par minute de partie.
namespace cost {
double g_sum = 0, g_worst = 0, g_frameWorst = 0;
int g_n = 0, g_slow = 0;
LONGLONG g_start = 0;
uint64_t g_since = 0;
double ms(LONGLONG a, LONGLONG b) {
    static const LONGLONG f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q.QuadPart; }();
    return double(b - a) * 1000.0 / double(f);
}
LONGLONG tick() { LARGE_INTEGER q; QueryPerformanceCounter(&q); return q.QuadPart; }
void begin() {
    const LONGLONG q = tick();
    if (g_start) g_frameWorst = std::max(g_frameWorst, ms(g_start, q));
    g_start = q;
}
void end(uint64_t t) {
    if (!playing()) { g_since = 0, g_n = g_slow = 0, g_sum = g_worst = g_frameWorst = 0; return; }
    if (!g_since) g_since = t;
    const double d = ms(g_start, tick());
    g_sum += d, ++g_n, g_slow += d > 5.0, g_worst = std::max(g_worst, d);
    if (t - g_since < 60000) return;
    logf("temps du mod : %.2f ms par image, le pire %.1f ms, %d images sur %d au-dessus de 5 ms ; %.0f images/s, la plus longue %.0f ms",
         g_sum / g_n, g_worst, g_slow, g_n, g_n * 1000.0 / double(t - g_since), g_frameWorst);
    g_since = t, g_n = g_slow = 0, g_sum = g_worst = g_frameWorst = 0;
}
}  // namespace cost

namespace hitch {
uint64_t g_from = 0;
LONGLONG g_last = 0;
int g_n = 0;
double g_worst = 0;
std::string g_when;
void start() { g_from = now(), g_last = 0, g_n = 0, g_worst = 0, g_when.clear(); }
void frame(uint64_t t) {  // fibre principale
    if (!g_from) return;
    LARGE_INTEGER f, q;
    QueryPerformanceFrequency(&f), QueryPerformanceCounter(&q);
    const double ms = g_last ? double(q.QuadPart - g_last) * 1000.0 / double(f.QuadPart) : 0.0;
    g_last = q.QuadPart;
    if (ms > 60.0) {
        if (++g_n <= 12) g_when += fmt(" %.1fs:%.0fms", double(t - g_from) / 1000.0, ms);
        g_worst = std::max(g_worst, ms);
    }
    if (t - g_from < 20000 && playing()) return;
    logf("a-coups des 20 premieres secondes : %d, le pire %.0f ms%s", g_n, g_worst, g_when.c_str());
    g_from = 0;
}
}  // namespace hitch

// ---- fin du chargement ----
// Les machines et les armes 3D arrivent une par une, chacune avec un a-coup. Tout cela finit derriere l'ecran de chargement,
// puis on attend que les images redeviennent regulieres. Le menu et l'arret restent possibles : ce travail se remet dans la file.
struct Prep { uint64_t startedAt = 0, loadedAt = 0, calmAt = 0; LONGLONG last = 0; double mean = 0; bool toured = false; };
Prep g_prep;
double frameMs() {  // duree de l'image precedente
    LARGE_INTEGER f, q;
    QueryPerformanceFrequency(&f), QueryPerformanceCounter(&q);
    const double ms = g_prep.last ? double(q.QuadPart - g_prep.last) * 1000.0 / double(f.QuadPart) : 0.0;
    g_prep.last = q.QuadPart;
    return ms;
}
bool settled(double ms, uint64_t t) {  // vrai : plus d'a-coups depuis 2 s, ou 12 s passees
    Prep& s = g_prep;
    if (!s.loadedAt) s.loadedAt = s.calmAt = t, s.mean = 0;
    if (ms > 0 && s.mean > 0 && ms > 45.0 && ms > s.mean * 2.2) s.calmAt = t;
    if (ms > 0) s.mean = s.mean > 0 ? s.mean * 0.95 + std::min(ms, s.mean * 2.0) * 0.05 : ms;
    return t - s.calmAt >= 2000 || t - s.loadedAt >= 12000;
}
void finishStart(uint64_t startedAt);
// Derriere l'ecran de chargement, une camera regarde chaque salle dans les quatre directions : textures et materiaux se chargent
// maintenant, pas la premiere fois qu'on y entre.
void tour(uint64_t startedAt) {
    const std::vector<Vector3> at = sky::views();
    const int cam = at.empty() ? 0 : vh::invoke<int>(id::CREATE_CAMERA, 0x19286A9u, FALSE);  // DEFAULT_SCRIPTED_CAMERA
    if (!cam) return;
    const uint64_t from = now();
    int seen_ = 0;
    vh::invoke<void>(id::SET_CAM_FOV, cam, 90.f);
    for (const Vector3& v : at)
        for (int w = 0; w < 4 && g_phase == Phase::Preparing && g_prep.startedAt == startedAt && now() - from < 15000; ++w) {
            vh::invoke<void>(id::SET_CAM_COORD, cam, v, FALSE);
            vh::invoke<void>(id::SET_CAM_ROT, cam, Vector3{0, 0, float(w) * 1.5707963f}, 2, FALSE);
            if (!seen_++) {
                vh::invoke<void>(id::SET_CAM_ACTIVE, cam, TRUE);
                vh::invoke<void>(id::RENDER_SCRIPT_CAMS, TRUE, FALSE, 0, TRUE, FALSE, 0);
            }
            progress::set(progress::VIEWS, size_t(seen_ - 1), at.size() * 4, T("Textures de la carte, vue", "Map textures, view"));
            const uint64_t t = now();
            for (int f = 0; f < 3 || now() - t < 90; ++f) WAIT(0);
        }
    vh::invoke<void>(id::RENDER_SCRIPT_CAMS, FALSE, FALSE, 0, TRUE, FALSE, 0);
    vh::invoke<void>(id::DESTROY_CAM, cam, FALSE);
    logf("chargement : %d vues de la carte en %.1f s", seen_, double(now() - from) / 1000.0);
}
void noMap() {
    notify(T("Cette carte perso ne peut pas \xC3\xAAtre lue. V\xC3\xA9rifie ses fichiers dans ZombieMode\\custom map.", "This custom map can't be read. Check its files in ZombieMode\\custom map."));
}
void loadRest(uint64_t startedAt) {
    if (g_prep.startedAt != startedAt) return;  // une autre partie a ete lancee depuis
    const Ped p = me();
    if (g_phase != Phase::Preparing) {  // arrete : stopMode remet tout en place
        if (g_phase != Phase::Stopping) g_loading = false;
        if (cine::on()) {
            cine::stop("arretee");
            if (exists(p)) vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, FALSE);
        }
        return;
    }
    const uint64_t t = now();
    const double ms = frameMs();
    const bool busy = (boxw::loading() || perks::loading()) && t - startedAt < 90000;
    if (!cine::on() && !g_loading) {
        g_loading = true;
        if (exists(p)) vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, TRUE);
    }
    if (busy) {
        post([startedAt] { loadRest(startedAt); });
        return;
    }
    if (cine::on()) {  // tout est la : la camera peut plonger, puis on joue, sans second chargement
        cine::g_ready = true;
        logf("chargement : tout est en place, la camera plonge");
        return finishStart(startedAt);
    }
    if (sky::on() && !g_prep.toured) {
        g_prep.toured = true;
        tour(startedAt);
        g_prep.last = 0;
    }
    const bool calm = settled(ms, t);
    // La derniere demi-seconde montre 100 %.
    progress::set(progress::CALM, std::max(float(t - g_prep.calmAt) / 1500.f, float(t - g_prep.loadedAt) / 11500.f), T("Stabilisation des images", "Smoothing the frame rate"));
    if (g_phase != Phase::Preparing || !calm) {
        post([startedAt] { loadRest(startedAt); });
        return;
    }
    logf("chargement : tout est en place, images regulieres apres %.1f s (%.0f ms en moyenne)", double(t - g_prep.loadedAt) / 1000.0, g_prep.mean);
    finishStart(startedAt);
}

void startMode(int zone) {
    if (g_phase != Phase::Off || zone < 0 || zone >= int(g_zones.size())) return;
    if (!theatre::prepare(g_zones[size_t(zone)])) return noMap();
    g_phase = Phase::Preparing;
    g_zone = zone;
    progress::reset();
    g_outSince = 0;
    g_overWhy.clear();
    boxw::reset();
    punch::reset();
    perks::reset();
    sky::reset(g_zones[size_t(zone)]);
    theatre::shopReset();
    g_cover = g_loading = sky::is(g_zones[size_t(zone)]);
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
        const Vector3 off = coop::startOffset();
        const uint64_t startedAt = now();
        if (!sky::is(z)) cine::begin(z);  // rien a survoler autour de la carte du ciel
        g_cover = !cine::on();
        const theatre::Ambience air = theatre::ambience(z.map);
        g_mapHour = air.hour, g_mapWeather = air.weather;
        if (g_mapHour >= 7 && g_mapHour <= 19) g_blackout = false;  // carte de jour : tout reste allume
        if (g_mapHour >= 0) logf("carte : %02d:00 et meteo %s, demandes par map.ini", g_mapHour, g_mapWeather.empty() ? "du jeu" : g_mapWeather.c_str());
        setNight(true);  // pendant le noir du debut : l'heure ne change pas a l'ecran
        logf("blackout : %s", g_blackout ? "demande" : "non demande (option BLACKOUT du menu sur Non)");
        blackout::set(g_blackout);
        ally::begin();
        ally::against(p);
        paths::reset();
        teleportTo(Vector3{z.pos.x + off.x, z.pos.y + off.y, z.pos.z}, z.heading);
        p = me();
        coop::g_down = false;
        if (cine::on()) {  // la camera reste dans le ciel : elle plonge quand tout est charge (loadRest)
            cine::survey(p, z);
            vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, TRUE);  // rendu par finishStart
        }
        g_money = C.startMoney;
        g_round = 0;
        g_kills = 0;
        g_special = false;
        g_queue.clear();
        resetBonuses();
        loadBoxTextures();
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
        loadOwnModels(8000);
        const bool own = ownReady();
        for (size_t i = kOwnModels; i < std::size(g_models); ++i) {  // les anciens : seulement s'il n'y a aucun zombie du mod
            ZModel& m = g_models[i];
            m.ok = false;
            if (own) continue;
            progress::set(progress::ENEMIES, i - kOwnModels, std::size(g_models) - kOwnModels, T("Mod\xC3\xA8les des zombies", "Zombie models"));
            m.ok = loadModel(m.key, 5000);
            logf("modele %s (0x%016llX) : %s", m.name, (unsigned long long)m.key, m.ok ? "charge" : "PAS charge");
        }
        bool any = false;
        for (const ZModel& m : g_models) any = any || m.ok;
        if (!any) {
            useOldModels();  // on tentera quand meme la creation
            logf("aucun modele n'a dit charge : on essaie quand meme");
        }
        for (int i = 0; i < 3; ++i) {
            progress::set(progress::CLEAN, float(i) / 3.f, T("Nettoyage de la zone", "Clearing the zone"));
            const SweepResult r = sweep(C.clearRadius, C.vehicleRadius, 40);
            logf("nettoyage de depart %d : %d PNJ, %d vehicules retires", i, r.peds, r.vehs);
            WAIT(150);
        }
        progress::set(progress::BOX, 0.f, T("Bo\xC3\xAEte myst\xC3\xA8re", "Mystery box"));
        boxw::begin();
        zanim::begin();
        progress::set(progress::PUNCH, 0.f, "Pack a Punch");
        punch::begin();
        progress::set(progress::SPOTS, 0.f, T("Places des machines \xC3\xA0 atouts", "Perk machine places"));
        perks::begin();
        drops::begin();
        progress::set(progress::GUNS, 0.f, T("Tes armes", "Your weapons"));
        p = me();
        saveWeapons(p);
        stripAll(p);
        if (!giveStartGun(p)) notify(T("Mode zombie : le pistolet n'a pas pu \xC3\xAAtre donn\xC3\xA9 (voir ZombieMode.log)", "Zombie mode: the pistol could not be given (see ZombieMode.log)"));
        setHealth(p, maxHealth(p));
        logf("preparation finie en %.1f s", cine::secs(startedAt, now()));
        g_prep = Prep{startedAt};
        if (!cine::on()) {
            g_loading = true;  // l'ecran de chargement reste jusqu'au bout
            vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, TRUE);
        }
        loadRest(startedAt);
    });
}
void finishStart(uint64_t startedAt) {  // worker
        const Ped p = me();
        const bool shown = cine::g_began >= startedAt;
        g_cover = false;
        if (g_loading) {
            vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, FALSE);
            g_loading = false;
        }
        if (cine::on()) {
            vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, TRUE);
            while (cine::on() && g_phase == Phase::Preparing) {
                if (coop::waveWaiting()) cine::g_hurry = true;
                WAIT(0);
            }
            cine::stop("arretee");
            vh::invoke<void>(id::FREEZE_ENTITY_POSITION, p, FALSE);
        }
        if (g_phase != Phase::Preparing) return;  // arrete entre-temps
        g_phase = Phase::Intermission;
        // Solo : la manche commence des que la camera est revenue. Coop : le temps que tout le monde arrive.
        const uint64_t spent = now() - startedAt;
        g_phaseUntil = now() + (coop::inGame() ? (spent < 12000 ? 18000 - spent : 6000) : shown ? 300 : 6000);
        if (coop::inGame() || !shown) {
            g_banner = T("SURVIS", "SURVIVE");
            g_bannerUntil = now() + 3000;
        }
        g_popups.clear();
        dmg::g_nums.clear();
        g_overAt = g_endFxAt = g_roundFxAt = 0;
        notify(g_zones[size_t(g_zone)].map ? T("Survis le plus longtemps possible. Les armes sont aux murs.", "Survive as long as you can. The weapons are on the walls.")
                                           : fmt(T("Survis le plus longtemps possible. %s : boutique.", "Survive as long as you can. %s: shop."), keyName(C.openKey).c_str()));
        if (coop::hostGame()) coop::phaseChanged();
        if (coop::guestGame()) coop::prepared();
        logf("debut de la partie, %.1f s apres le lancement", double(now() - startedAt) / 1000.0);
        hitch::start();
}

void stopMode(const char* why) {
    if (g_phase == Phase::Off || g_phase == Phase::Stopping) return;
    logf("=== arret du mode zombie (%s) : manche %d, %d tues ===", why, g_round, g_kills);
    if (coop::hostGame() && g_phase != Phase::GameOver) coop::sendStop(false);
    coop::endGame();
    g_cover = false;
    g_phase = Phase::Stopping;
    releaseBoxTextures();
    for (Zombie& z : g_z)
        if (z.frozen && exists(z.ped)) vh::invoke<void>(id::FREEZE_ENTITY_POSITION, z.ped, FALSE), z.frozen = false;
    g_paused = false;
    post([] {
        boxw::end();
        punch::end();
        perks::end();
        drops::end();
        zanim::end();
        deleteAllZombies();
        for (const ZModel& m : g_models) vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, m.key);
        vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, g_species[kHound].key);
        Ped p = me();
        for (int i = 0; i < 200 && (!exists(p) || isDead(p)); ++i) {  // attendre la reapparition apres une mort
            WAIT(100);
            p = me();
        }
        WAIT(1500);
        p = me();
        releaseWorld(p);
        if (g_fast) vh::invoke<void>(id::SET_PED_MOVE_RATE_OVERRIDE, p, 1.0f);
        if (g_origMaxHp > 0 && maxHealth(p) > g_origMaxHp) {
            vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, g_origMaxHp);
            if (health(p) > g_origMaxHp) setHealth(p, g_origMaxHp);
        }
        setNight(false);
        blackout::set(false);
        paths::reset();
        ally::end();
        if (g_haveReturn) {
            teleportTo(g_returnPos, g_returnHeading);  // retour la ou la partie a ete lancee
            g_haveReturn = false;
            p = me();
        }
        sky::end();
        restoreWeapons(p);
        temper::unlock();
        boxw::release();
        punch::release();
        perks::release();
        drops::release();
        zanim::release();
        g_loading = false;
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

// Grande carte : les armes s'achetent aux murs, pas de boutique dans le menu.
bool shopClosed() { return g_zone >= 0 && g_zone < int(g_zones.size()) && g_zones[size_t(g_zone)].map != 0; }

void buy(ShopItem& it) {
    if (shopClosed()) return;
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
            ++g_hpUpgrades;
            perks::holdHealth(p, true);
            const int mx = maxHealth(p);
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
int g_page = 0;  // voir enum Page
bool g_typing = false;  // saisie au clavier (code, pseudo)
std::string g_typed;
enum Page { P_MAIN = 0, P_SHOP = 1, P_MAP = 2, P_LOBBY = 6, P_JOIN = 7, P_SETTINGS = 8, P_NICK = 9, P_CUSTOM = 10 };
enum TypeFor { TY_NONE, TY_CODE, TY_NICK };
int g_typeFor = TY_NONE;
int g_scroll = 0;
bool g_nickFirst = false;  // pseudo demande a la premiere ouverture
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
    std::string help;                 // ligne d.aide sous la liste quand la ligne est choisie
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
constexpr float kTierLight[4][3] = {{0.86f, 0.9f, 0.95f}, {0.5f, 0.86f, 1.f}, {0.74f, 0.5f, 1.f}, {1.f, 0.26f, 0.16f}};
constexpr uint32_t kTierText[] = {0xC9C4B8FFu, 0x7FC4DDFFu, 0xA98AD8FFu, 0xD2463AFFu};

// Images des armes (ZombieMode\boite, faites par tools\box-render), montrees a la place d'une arme 3D absente :
// chargees au debut d'une partie, liberees a la fin.
struct BoxTex {
    int wep[kBoxModels], lum[kBoxModels];
    bool made = false, ok = false;
} g_btex;
std::vector<int> boxTextures() {
    std::vector<int> v;
    auto add = [&](const int* a, int n) { v.insert(v.end(), a, a + n); };
    add(g_btex.wep, kBoxModels), add(g_btex.lum, kBoxModels);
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
        registerBoxWeapons();
        int missing = 0;
        for (int id : boxTextures()) missing += id < 0;
        g_btex.ok = missing == 0;
        if (!g_btex.ok) logf("boite mystere : %d images manquantes dans ZombieMode\\boite (armes 3D seulement)", missing);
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
    if (!process || boxw::rolling() || WaitForSingleObject(process, 0) != WAIT_OBJECT_0) return;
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
    showNotification(T("Bo\xC3\xAEte myst\xC3\xA8re : les vrais mod\xC3\xA8les des armes sont pr\xC3\xAAts", "Mystery box: the real weapon models are ready"));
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

int drawPick(bool mine) {  // tirage pondere par rarete ; mine : une arme deja possedee est retiree une fois
    float total = 0;
    for (const BoxWeapon& w : kBox) total += kTierWeight[w.tier];
    int pick = 0;
    for (int tries = 0; tries < 2; ++tries) {
        float r = frand(0.f, total);
        pick = 0;
        for (int i = 0; i < int(std::size(kBox)); ++i) {
            r -= kTierWeight[kBox[i].tier];
            if (r <= 0.f) {
                pick = i;
                break;
            }
        }
        if (!mine || !owns(kBox[pick].hash)) break;
    }
    return pick;
}

void copyText(const std::string& s, const char* what) {
    bool ok = false;
    if (!s.empty() && OpenClipboard(nullptr)) {
        EmptyClipboard();
        if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1)) {
            memcpy(GlobalLock(g), s.c_str(), s.size() + 1);
            GlobalUnlock(g);
            ok = SetClipboardData(CF_TEXT, g) != nullptr;
            if (!ok) GlobalFree(g);
        }
        CloseClipboard();
    }
    notify(ok ? fmt(T("%s copi\xC3\xA9 : %s", "%s copied: %s"), what, s.c_str()) : std::string(T("Presse-papier indisponible.", "Clipboard unavailable.")));
}

// Page de soutien : s'ouvre dans le navigateur, sur un fil a part pour ne pas figer le jeu.
void openSupport() {
    g_menuOpen = false;
    notify(T("Merci ! La page s'ouvre dans ton navigateur : ko-fi.com/ssyst3m", "Thank you! The page opens in your browser: ko-fi.com/ssyst3m"));
    AllowSetForegroundWindow(ASFW_ANY);
    const HANDLE th = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
        const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        ShellExecuteW(nullptr, L"open", L"https://ko-fi.com/ssyst3m", nullptr, nullptr, SW_SHOWNORMAL);
        if (SUCCEEDED(co)) CoUninitialize();
        return 0;
    }, nullptr, 0, nullptr);
    if (th) CloseHandle(th);
}

std::string pasteText() {
    std::string out;
    if (!OpenClipboard(nullptr)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* w = static_cast<const wchar_t*>(GlobalLock(h))) {
            out = wideToUtf8(w);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    for (char& c : out)
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
    return trimmed(out);
}

void startTyping(int what, const std::string& start) {
    g_typing = true;
    g_typeFor = what;
    g_typed = start;
}

void go(int page) {
    g_page = page;
    g_sel = 0;
    g_scroll = 0;
}

bool isCustom(const Zone& z) { return z.map && !z.ours; }
// Zones de cette page, par numero : les cartes du mod, ou celles du dossier « custom map ».
std::vector<int> mapsOn(int page) {
    std::vector<int> r;
    for (size_t i = 0; i < g_zones.size(); ++i) if (isCustom(g_zones[i]) == (page == P_CUSTOM)) r.push_back(int(i));
    return r;
}
bool isCustom(uint32_t map) {  // carte d'un hote : perso, sauf si c'est une de celles du mod
    const int i = theatre::find(map);
    return map && (i < 0 || isCustom(g_zones[size_t(i)]));
}

std::vector<Row> rows() {
    std::vector<Row> r;
    if (g_page == P_SHOP && shopClosed()) go(P_MAIN);  // page restee ouverte d'une partie precedente
    const bool guest = coop::isGuest(), host = coop::isHost();
    if (g_page == P_MAIN) {
        if (!running()) {
            const bool zones = !g_zones.empty();
            if (!guest)
                r.push_back({T("LANCER", "START"), "", zones, [] { coop::startGame(); g_menuOpen = false; }, nullptr,
                             host ? T("Tout le lobby part sur la carte choisie.", "Everyone in the lobby goes to the chosen map.")
                                  : T("En solo sur la carte choisie. Charge et tire, c'est parti.", "Solo on the chosen map. Lock & load, it's time to play.")});
            std::string map = guest ? (coop::g_mapName.empty() ? std::string("\xE2\x80\x94") : zoneName(coop::g_mapName))
                                    : (zones ? zoneName(g_zones[size_t(std::clamp(coop::g_map, 0, int(g_zones.size()) - 1))].name) : std::string(T("aucune", "none")));
            const bool custom = guest ? isCustom(coop::g_mapHash) : zones && isCustom(g_zones[size_t(std::clamp(coop::g_map, 0, int(g_zones.size()) - 1))]);
            r.push_back({T("CARTE", "MAP"), custom ? std::string("\xE2\x80\x94") : map, !guest && zones, [] { go(P_MAP); }, nullptr,
                         guest ? T("C'est l'h\xC3\xB4te qui choisit la carte.", "The host picks the map.")
                               : T("Choisis o\xC3\xB9 vous allez survivre (zones.txt).", "Choose where you will survive (zones.txt).")});
            if (custom || !mapsOn(P_CUSTOM).empty() || !theatre::broken().empty())  // rien dans le dossier : pas de ligne
                r.push_back({T("CARTE PERSO", "CUSTOM MAP"), custom ? map : std::string("\xE2\x80\x94"), !guest, [] { go(P_CUSTOM); }, nullptr,
                             guest ? T("C'est l'h\xC3\xB4te qui choisit la carte.", "The host picks the map.")
                                   : T("Les cartes que tu as mises dans ZombieMode\\custom map.", "The maps you put in ZombieMode\\custom map.")});
            const bool dark = guest ? coop::g_mapDark : C.blackout;
            r.push_back({T("BLACKOUT", "BLACKOUT"), dark ? T("Oui", "On") : T("Non", "Off"), !guest, [] { coop::toggleBlackout(); },
                         guest ? std::function<void(int)>() : [](int) { coop::toggleBlackout(); },
                         guest              ? T("C'est l'h\xC3\xB4te qui choisit.", "The host decides.")
                         : blackout::full() ? T("Toutes les lumi\xC3\xA8res de la carte sont coup\xC3\xA9" "es.", "Every light on the map is out.")
                                            : T("Partiel : il faut le dernier ViceHook pour tout \xC3\xA9teindre.", "Partial: you need the latest ViceHook to kill every light.")});
            r.push_back({T("PARAM\xC3\x88TRES DU LOBBY", "LOBBY SETTINGS"), "", true, [] { go(P_LOBBY); }, nullptr,
                         host    ? T("Ton code d'invitation, fermer le lobby.", "Your invite code, close the lobby.")
                         : guest ? T("Quitter le lobby.", "Leave the lobby.")
                                 : T("Cr\xC3\xA9" "er une partie pour tes amis ou en rejoindre une.", "Create a game for your friends or join one.")});
        } else {
            if (shopClosed())
                r.push_back({T("BOUTIQUE", "SHOP"), "\xE2\x80\x94", false, nullptr, nullptr,
                             T("Pas de boutique sur cette carte : ach\xC3\xA8te les armes aux murs.", "No shop on this map: buy the weapons on the walls.")});
            else r.push_back({T("BOUTIQUE", "SHOP"), "", true, [] { go(P_SHOP); }, nullptr, T("Armes, munitions, soins.", "Weapons, ammo, healing.")});
            if (playing()) {
                if (boxw::inWorld())  // la boite est dans la zone : la ligne ne fait qu'informer
                    r.push_back({T("BO\xC3\x8ETE MYST\xC3\x88RE", "MYSTERY BOX"),
                                 boxw::menuValue(), false, nullptr, nullptr, box3d::menuHelp()});
                else r.push_back({T("BO\xC3\x8ETE MYST\xC3\x88RE", "MYSTERY BOX"), "\xE2\x80\x94", false, nullptr, nullptr,
                             T("Pas de bo\xC3\xAEte sur cette carte.", "No box on this map.")});
                if (punch::inWorld())
                    r.push_back({"PACK A PUNCH", punch::menuValue(), false, nullptr, nullptr, punch::menuHelp()});
                if (perks::inWorld())
                    r.push_back({T("ATOUTS", "PERKS"), perks::menuValue(), false, nullptr, nullptr, perks::menuHelp()});
                if (sky::on())
                    r.push_back({T("LUMI\xC3\x88RE DE LA SALLE", "ROOM LIGHT"), sky::lightValue(), true, [] { sky::nextLight(); }, nullptr,
                                 T("Choisis la luminosit\xC3\xA9 qui te va.", "Pick the brightness you like.")});
            }
            if (g_phase == Phase::Preparing) r.push_back({T("PR\xC3\x89PARATION\xE2\x80\xA6", "PREPARING\xE2\x80\xA6"), "", false, nullptr});
            if (g_phase != Phase::Stopping && g_phase != Phase::Preparing) {
                if (guest)
                    r.push_back({T("QUITTER LA PARTIE", "LEAVE GAME"), "", true, [] { coop::leaveLobby(); g_menuOpen = false; }, nullptr,
                                 T("Tu quittes la partie et le lobby. Tes armes te sont rendues.", "You leave the game and the lobby. Your weapons are given back.")});
                else
                    r.push_back({T("ARR\xC3\x8ATER LA PARTIE", "STOP GAME"), "", true, [] { stopMode("menu"); g_menuOpen = false; }, nullptr,
                                 host ? T("Fin de la partie pour tout le monde, retour au lobby.", "Ends the game for everyone, back to the lobby.")
                                      : T("Fin de la partie. Tes armes te sont rendues.", "Ends the game. Your weapons are given back.")});
            }
        }
        r.push_back({T("PARAM\xC3\x88TRES", "SETTINGS"), "", true, [] { go(P_SETTINGS); }, nullptr, T("Pseudo, personnage, langue.", "Nickname, character, language.")});
        r.push_back({T("ME SOUTENIR", "SUPPORT ME"), T("PAIE-MOI UN CAF\xC3\x89", "BUY ME A COFFEE"), true, [] { openSupport(); }, nullptr,
                     T("Ouvre ko-fi.com/ssyst3m dans ton navigateur.", "Opens ko-fi.com/ssyst3m in your browser.")});
        r.push_back({T("FERMER", "CLOSE"), "", true, [] { g_menuOpen = false; }});
    } else if (g_page == P_LOBBY) {
        if (host) {
            r.push_back({T("CODE D'INVITATION", "INVITE CODE"), coop::g_code.empty() ? std::string(coop::g_upnp.state == net::Upnp::State::Working ? "\xE2\x80\xA6" : "\xE2\x80\x94") : coop::g_code,
                         !coop::g_code.empty(), [] { copyText(coop::g_code, T("Code", "Code")); }, nullptr,
                         T("Entr\xC3\xA9" "e : copier. Tes amis le tapent dans Rejoindre une partie.", "Enter: copy. Your friends type it in Join lobby.")});
            if (!coop::g_vpnCode.empty())
                r.push_back({T("CODE RADMIN", "RADMIN CODE"), coop::g_vpnCode, true, [] { copyText(coop::g_vpnCode, "Code Radmin VPN"); }, nullptr,
                             T("Tes amis rejoignent ton r\xC3\xA9seau Radmin VPN, puis tapent ce code. Aucun port \xC3\xA0 ouvrir.",
                               "Your friends join your Radmin VPN network, then type this code. No port to open.")});
            r.push_back({T("CODE R\xC3\x89SEAU LOCAL", "LOCAL CODE"), coop::g_localCode.empty() ? std::string("\xE2\x80\x94") : coop::g_localCode,
                         !coop::g_localCode.empty(), [] { copyText(coop::g_localCode, T("Code local", "Local code")); }, nullptr,
                         T("M\xC3\xAAme maison (m\xC3\xAAme box) : marche sans ouvrir de port.", "Same home (same router): works without opening a port.")});
            r.push_back({T("FERMER LE LOBBY", "CLOSE LOBBY"), "", !running(), [] { coop::leaveLobby(); go(P_MAIN); }, nullptr,
                         T("Renvoie tout le monde et referme le port.", "Sends everyone away and closes the port.")});
        } else if (guest) {
            r.push_back({T("QUITTER LE LOBBY", "LEAVE LOBBY"), "", true, [] { coop::leaveLobby(); go(P_MAIN); }});
        } else {
            r.push_back({T("CR\xC3\x89" "ER UNE PARTIE", "CREATE LOBBY"), "", !running(), [] { coop::createLobby(); }, nullptr,
                         T("Tu deviens l'h\xC3\xB4te. Un code \xC3\xA0 donner \xC3\xA0 tes amis (3 max).", "You become the host. A code to give to your friends (3 max).")});
            r.push_back({T("REJOINDRE UNE PARTIE", "JOIN LOBBY"), "", !running(), [] { go(P_JOIN); startTyping(TY_CODE, ""); }, nullptr,
                         T("Tape ou colle (Ctrl+V) le code de ton ami.", "Type or paste (Ctrl+V) your friend's code.")});
        }
        r.push_back({T("RETOUR", "BACK"), "", true, [] { go(P_MAIN); }});
    } else if (g_page == P_JOIN) {
        r.push_back({g_typed + ((GetTickCount() / 450) % 2 ? "_" : " "), "", true, nullptr, nullptr,
                     T("Entr\xC3\xA9" "e : rejoindre    Ctrl+V : coller    \xC3\x89" "chap : annuler", "Enter: join    Ctrl+V: paste    Esc: cancel")});
    } else if (g_page == P_NICK) {
        r.push_back({g_typed + ((GetTickCount() / 450) % 2 ? "_" : " "), "", true, nullptr, nullptr,
                     T("Ton pseudo, vu par les autres joueurs. Entr\xC3\xA9" "e : valider.", "Your nickname, seen by the other players. Enter: confirm.")});
    } else if (g_page == P_SETTINGS) {
        r.push_back({T("PSEUDO", "NICKNAME"), g_nick, true, [] { go(P_NICK); startTyping(TY_NICK, g_nick); }, nullptr,
                     T("Enregistr\xC3\xA9 sur ce PC.", "Saved on this PC.")});
        auto toggleLead = [](int) {
            g_lead = 1 - g_lead;
            savePlayer();
            coop::sendInfo();
        };
        r.push_back({T("PERSONNAGE", "CHARACTER"), g_lead ? "Jason" : "Lucia", !running(), [toggleLead] { toggleLead(1); }, toggleLead,
                     T("Le corps que les autres voient en coop.", "The body the other players see in co-op.")});
        r.push_back({T("LANGUE", "LANGUAGE"), languageName(), true, [] { nextLanguage(1); }, [](int d) { nextLanguage(d < 0 ? -1 : 1); },
                     T("Pour en ajouter une : ZombieMode\\lang.", "To add one: ZombieMode\\lang.")});
        r.push_back({T("D\xC3\x89G\xC3\x82TS AFFICH\xC3\x89S", "DAMAGE NUMBERS"), C.damageNumbers ? T("Oui", "On") : T("Non", "Off"), true,
                     [] { toggleDamageNumbers(); }, [](int) { toggleDamageNumbers(); },
                     T("Les d\xC3\xA9g\xC3\xA2ts \xC3\xA0 c\xC3\xB4t\xC3\xA9 du zombie touch\xC3\xA9.", "The damage you deal, next to the zombie you hit.")});
        r.push_back({T("COPIER MA POSITION", "COPY MY POSITION"), "", true, [] { copyPosition(); }, nullptr,
                     T("Pour ajouter une zone dans zones.txt.", "To add a zone to zones.txt.")});
        r.push_back({T("RETOUR", "BACK"), "", true, [] { go(P_MAIN); }});
    } else if (g_page == P_CUSTOM) {
        for (const int i : mapsOn(P_CUSTOM))
            r.push_back({g_zones[size_t(i)].name, "", !running() && !guest, [i] {
                             coop::setMap(i);
                             go(P_MAIN);
                         }, nullptr, T("\xC3\x80 plusieurs, chaque joueur doit avoir la m\xC3\xAAme carte.", "In co-op, every player needs the same map.")});
        for (const std::string& n : theatre::broken())
            r.push_back({n, T("incompl\xC3\xA8te", "incomplete"), false, nullptr, nullptr, T("Il manque des fichiers, ou le .dat est illisible.", "Some files are missing, or the .dat can't be read.")});
        if (r.empty()) r.push_back({T("Aucune carte perso", "No custom maps"), "", false, nullptr});
        r.push_back({T("RETOUR", "BACK"), "", true, [] { go(P_MAIN); }});
    } else if (g_page == P_MAP) {
        for (const int i : mapsOn(P_MAP))
            r.push_back({zoneName(g_zones[i].name), g_zones[i].map ? std::string(diffName(g_zones[i].diff)) : fmt("%s  \xC2\xB7  %.0f m", diffName(g_zones[i].diff), g_zones[i].radius), !running() && !guest, [i] {
                             coop::setMap(int(i));
                             go(P_MAIN);
                         }, nullptr,
                         g_zones[i].map ? T("Difficile : portes \xC3\xA0 acheter, armes aux murs, Pack a Punch. Pas de boutique.", "Hard: doors to buy, weapons on the walls, Pack a Punch. No shop.")
                         : g_zones[i].diff > 0 ? T("Moyen : les zombies apparaissent plus pr\xC3\xA8s de toi.", "Medium: zombies spawn closer to you.")
                                             : T("Facile : les zombies arrivent de plus loin.", "Easy: zombies come from further away.")});
        if (g_zones.empty()) r.push_back({T("Aucune zone (zones.txt)", "No zones (zones.txt)"), "", false, nullptr});
        r.push_back({T("RETOUR", "BACK"), "", true, [] { go(P_MAIN); }});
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
        r.push_back({T("RETOUR", "BACK"), "", true, [] { go(P_MAIN); }});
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

// Largeur approchee d'un texte (pas de mesure dans ViceHook) : pour le cadre de la ligne choisie.
float textWidth(const std::string& s, float size, float perChar) {
    int n = 0;
    for (unsigned char c : s) n += (c & 0xC0) != 0x80;
    return float(n) * size * perChar;
}

// Cadre a coins (comme les menus de lobby des modes zombie) autour de la ligne choisie.
void bracket(float x, float y, float w, float h, uint32_t c) {
    const float t = 0.0022f, arm = 0.012f, ty = t * 1.78f;
    drawRect(x, y, t, h, c);
    drawRect(x + w - t, y, t, h, c);
    drawRect(x, y, arm, ty, c);
    drawRect(x, y + h - ty, arm, ty, c);
    drawRect(x + w - arm, y, arm, ty, c);
    drawRect(x + w - arm, y + h - ty, arm, ty, c);
}

// ---------------------------------------------------------------------------------------------------------------
// Interface : images fabriquees par tools\uibake.cpp (ZombieMode\ui), texte avec espacement des lettres. Trois cas :
//  - ViceHook officiel (createFont, getTextWidthFont) : le mod cree ses polices et place lui-meme chaque lettre ;
//  - ancien ViceHook.dll livre avec le mod jusqu'a la 1.5 (drawTextEx, measureText) : il sait tout faire ;
//  - ni l'un ni l'autre (VISE) : les polices de base, sans espacement.
// ---------------------------------------------------------------------------------------------------------------
namespace ui {
enum Tex { BG, LOGO, BRUSH, BRUSH_DARK, BAND, EMBER, GRAD_H, GRAD_V, GRAD_UP, VIGNETTE, BLOOD, MAP, PANEL, GO_EN, GO_FR,
           ICON0, ICON1, ICON2, ICON3, PERK0, PERK3 = PERK0 + 3, DIGIT0, DIGIT_O0 = DIGIT0 + 10, DMG0 = DIGIT_O0 + 10, DMG_C0 = DMG0 + 10, HALO = DMG_C0 + 10, TEX_COUNT };
int g_tex[TEX_COUNT];
bool g_loaded = false;
// fonts : 6 Bahnschrift light condensed, 7 semi-bold condensed, 8 Segoe UI black, 9 Ink Free, 10 regular condensed
enum { F_LCOND = 6, F_SBCOND = 7, F_BLACK = 8, F_INK = 9, F_RCOND = 10 };
constexpr float kAsp = 9.f / 16.f;  // hauteur -> largeur sur un ecran 16:9

using TextExFn = void (*)(const char*, float, float, float, uint32_t, int, int, float);
using MeasureFn = float (*)(const char*, float, int, float);
TextExFn g_textEx = nullptr;
MeasureFn g_measure = nullptr;
using CreateFontFn = int (*)(const char*, int, BOOL);
using WidthFontFn = float (*)(const char*, float, int);
CreateFontFn g_createFont = nullptr;
WidthFontFn g_widthFont = nullptr;
int g_font[F_RCOND + 1] = {0, 1, 2, 3, 4, 5, -1, -1, -1, -1, -1};  // numeros chez ViceHook : 0 a 5 sont les siens

// Nos polices, par leur nom Windows ; a defaut (police absente), la plus proche de celles de ViceHook.
void makeFonts() {
    static constexpr struct {
        int font;
        const char* family;
        int weight, fallback;
    } kOurs[] = {{F_LCOND, "Bahnschrift SemiLight Condensed", 350, 4}, {F_SBCOND, "Bahnschrift SemiBold Condensed", 600, 2},
                 {F_BLACK, "Segoe UI Black", 900, 0}, {F_INK, "Ink Free", 400, 0}, {F_RCOND, "Bahnschrift Condensed", 400, 3}};
    for (const auto& f : kOurs) {
        g_font[f.font] = g_createFont ? g_createFont(f.family, f.weight, FALSE) : -1;
        if (g_font[f.font] < 0) g_font[f.font] = f.fallback;
    }
}

void bindText(HMODULE vh) {
    g_textEx = reinterpret_cast<TextExFn>(GetProcAddress(vh, "drawTextEx"));
    g_measure = reinterpret_cast<MeasureFn>(GetProcAddress(vh, "measureText"));
    if (g_textEx && g_measure) return;
    g_textEx = nullptr, g_measure = nullptr;
    g_createFont = reinterpret_cast<CreateFontFn>(GetProcAddress(vh, "createFont"));
    g_widthFont = reinterpret_cast<WidthFontFn>(GetProcAddress(vh, "getTextWidthFont"));
    if (!g_createFont || !g_widthFont) g_createFont = nullptr, g_widthFont = nullptr;
}

void load() {
    if (g_loaded) return;
    g_loaded = true;
    if (HMODULE vh = GetModuleHandleW(L"ViceHook.dll")) bindText(vh);
    if (!g_textEx) makeFonts();
    const char* names[] = {"bg_lobby", "logo", "brush_sel", "brush_dark", "brush_band", "ember", "grad_h", "grad_v", "grad_up", "vignette",
                           "blood_edge", "map_card", "panel", "gameover_en", "gameover_fr", "icon_instakill", "icon_double",
                           "icon_ammo", "icon_nuke", "perk_juggernog", "perk_speedcola", "perk_doubletap", "perk_quickrevive"};
    for (int i = 0; i < PERK3 + 1; ++i) g_tex[i] = createTexture(fmt("ZombieMode\\ui\\%s.png", names[i]).c_str());
    for (int d = 0; d < 10; ++d) {
        g_tex[DIGIT0 + d] = createTexture(fmt("ZombieMode\\ui\\digit_%d.png", d).c_str());
        g_tex[DIGIT_O0 + d] = createTexture(fmt("ZombieMode\\ui\\digit_o_%d.png", d).c_str());
        g_tex[DMG0 + d] = createTexture(fmt("ZombieMode\\ui\\dmg_%d.png", d).c_str());
        g_tex[DMG_C0 + d] = createTexture(fmt("ZombieMode\\ui\\dmg_c_%d.png", d).c_str());
    }
    g_tex[HALO] = createTexture("ZombieMode\\ui\\halo.png");
    preloadTex(g_tex, TEX_COUNT);
    logf("interface : %s, textes %s", g_tex[BG] >= 0 ? "images chargees" : "IMAGES ABSENTES (ZombieMode\\ui)",
         g_textEx ? "avec espacement (ancien ViceHook du mod)" : g_widthFont ? "avec espacement" : "sans espacement (VISE ou ViceHook ancien)");
}
void img(int t, float x, float y, float w, float h, float a = 1.f) {
    if (g_tex[t] >= 0 && a > 0.003f) drawImage(g_tex[t], x, y, w, h, std::min(1.f, a));
}
// Avance d'un caractere : part de la largeur de l'ecran, pour une taille de 1. Mesuree une fois par police et caractere ;
// tout est refait si la forme de la fenetre change. 0 tant que ViceHook ne sait pas mesurer (pas encore de fenetre).
std::unordered_map<uint64_t, float> g_adv;
float windowAspect() {  // hauteur / largeur de la fenetre du jeu
    static uint64_t checkAt = 0;
    static float a = kAsp;
    if (const uint64_t t = now(); t >= checkAt) {
        checkAt = t + 500;
        const HWND w = GetForegroundWindow();
        DWORD pid = 0;
        RECT r;
        if (w && GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId() && GetClientRect(w, &r) && r.right > 0 && r.bottom > 0)
            a = float(r.bottom) / float(r.right);
    }
    return a;
}
float (*g_aspect)() = windowAspect;
float probe(const char* s, int font) { return g_widthFont(s, 0.1f, font) * 10.f; }
float advance(uint32_t cp, const char* ch, int len, int font) {
    static uint64_t checkAt = 0;
    static float shape = 0.f;
    if (const uint64_t t = now(); t >= checkAt) {
        checkAt = t + 500;
        const float m = probe("MMMM", g_font[F_SBCOND]);
        if (std::fabs(m - shape) > 1e-5f) g_adv.clear(), shape = m;
    }
    const uint64_t key = uint64_t(uint32_t(font)) << 32 | cp;
    if (const auto it = g_adv.find(key); it != g_adv.end()) return it->second;
    char b[8] = {'|'};
    memcpy(b + 1, ch, size_t(len));
    b[len + 1] = '|';  // entre deux barres : une espace compte aussi
    const float w = probe(b, font), bars = probe("||", font);
    if (w <= 0.f || bars <= 0.f) return 0.f;
    return g_adv[key] = std::max(0.f, w - bars);
}
struct Glyph {
    char s[5];
    float adv;
};
// Les lettres d'un texte et sa largeur (sans l'espacement) pour une taille de 1 ; vide si on ne sait pas mesurer.
float glyphs(const std::string& s, int font, std::vector<Glyph>& out) {
    out.clear();
    float total = 0.f;
    for (size_t i = 0; i < s.size();) {
        const uint8_t c = uint8_t(s[i]);
        const int len = int(std::min(s.size() - i, size_t(c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4)));
        uint32_t cp = 0;
        for (int k = 0; k < len; ++k) cp = cp << 8 | uint8_t(s[i + size_t(k)]);
        Glyph g{};
        memcpy(g.s, s.data() + i, size_t(len));
        g.adv = advance(cp, g.s, len, font);
        if (g.adv <= 0.f) {
            out.clear();
            return 0.f;
        }
        total += g.adv;
        out.push_back(g);
        i += size_t(len);
    }
    return total;
}
// Texte avec espacement (en em), ombre douce en option.
void text(const std::string& s, float x, float y, float size, uint32_t c, int align, int font, float track = 0.f, bool shadow = false) {
    if (s.empty() || !(c & 0xFF)) return;
    const int f = g_font[font];
    static std::vector<Glyph> g;
    g.clear();
    float left = x, gap = 0.f;
    if (!g_textEx && g_widthFont && track != 0.f) {  // le ViceHook officiel n'a pas d'espacement libre : une lettre a la fois
        const float w = glyphs(s, f, g) * size;
        gap = track * size * g_aspect();
        const float full = w + gap * float(g.size() - (g.empty() ? 0 : 1));
        if (align == 1) left -= full * 0.5f;
        else if (align == 2) left -= full;
    }
    auto one = [&](float dx, float dy, uint32_t col) {
        if (g_textEx) return g_textEx(s.c_str(), x + dx, y + dy, size, col, align, font, track);
        if (g.empty()) return drawTextF(s.c_str(), x + dx, y + dy, size, col, align, f);
        float at = left + dx;
        for (const Glyph& ch : g) {
            if (ch.s[0] != ' ') drawTextF(ch.s, at, y + dy, size, col, 0, f);
            at += ch.adv * size + gap;
        }
    };
    if (shadow) one(size * 0.05f * kAsp, size * 0.07f, withAlpha(0x000000C0, float(c & 0xFF) / 255.f));
    one(0, 0, c);
}
float width(const std::string& s, float size, int font, float track = 0.f) {
    if (g_measure) return g_measure(s.c_str(), size, font, track);
    static std::vector<Glyph> g;
    if (g_widthFont && !s.empty())
        if (const float w = glyphs(s, g_font[font], g); w > 0.f) return w * size + track * size * g_aspect() * float(g.size() - 1);
    int n = 0;
    for (unsigned char ch : s) n += (ch & 0xC0) != 0x80;
    return float(n) * size * kAsp * (0.48f + track);
}
std::string upper(const std::string& s) { return lang::upper(s); }
bool g_still = false;  // captures hors du jeu : animations finies
float ease(float t) {
    if (g_still) return 1.f;
    return 1.f - std::pow(1.f - std::clamp(t, 0.f, 1.f), 3.f);
}
// Ligne fine
void hline(float x, float y, float w, uint32_t c, float th = 0.0016f) { drawRect(x, y, w, th, c); }
void vline(float x, float y, float h, uint32_t c, float th = 0.0011f) { drawRect(x, y, th, h, c); }
// Cadre a coins (seulement les angles)
void corners(float x, float y, float w, float h, uint32_t c, float arm = 0.012f) {
    const float t = 0.0016f, tx = t * kAsp * 1.05f, ax = arm * kAsp * 1.4f;
    drawRect(x, y, ax, t, c), drawRect(x, y, tx, arm, c);
    drawRect(x + w - ax, y, ax, t, c), drawRect(x + w - tx, y, tx, arm, c);
    drawRect(x, y + h - t, ax, t, c), drawRect(x, y + h - arm, tx, arm, c);
    drawRect(x + w - ax, y + h - t, ax, t, c), drawRect(x + w - tx, y + h - arm, tx, arm, c);
}
// Touche dessinee (« ENTRÉE », « ÉCHAP »…) suivie de son action.
float keycap(float x, float y, const std::string& key, const std::string& what, float a = 1.f) {
    const float size = 0.017f, kw = width(key, size, F_SBCOND, 0.08f) + 0.012f, kh = 0.03f;
    const float pts[] = {x + 0.003f, y, x + kw - 0.003f, y, x + kw, y + 0.005f, x + kw, y + kh - 0.005f, x + kw - 0.003f, y + kh,
                         x + 0.003f, y + kh, x, y + kh - 0.005f, x, y + 0.005f};
    drawPoly(pts, 8, withAlpha(0xE9E2D0FF, 0.92f * a));
    text(key, x + kw * 0.5f, y + 0.0055f, size, withAlpha(0x0A0708FF, a), 1, F_SBCOND, 0.08f);
    text(what, x + kw + 0.008f, y + 0.0045f, 0.019f, withAlpha(0xD8D0C0FF, a), 0, F_RCOND, 0.04f, true);
    return x + kw + 0.016f + width(what, 0.019f, F_RCOND, 0.04f) + 0.022f;
}
// Braises qui montent (positions tirees du temps, rien a garder en memoire).
void embers(uint64_t t, int n, float alpha) {
    for (int i = 0; i < n; ++i) {
        const float h1 = float((i * 7919) % 1000) / 1000.f, h2 = float((i * 104729) % 1000) / 1000.f, h3 = float((i * 15485863) % 1000) / 1000.f;
        const float period = 7000.f + 9000.f * h2;
        const float ph = std::fmod(float(t) / period + h3, 1.f);
        const float x = 0.08f + 0.9f * h1 + 0.03f * std::sin(ph * 9.f + h2 * 20.f) + 0.04f * ph;
        const float y = 1.04f - ph * 0.85f;
        const float s = (0.004f + 0.006f * h3) * (1.f - ph * 0.5f);
        const float fl = 0.6f + 0.4f * std::sin(float(t) / (90.f + 60.f * h1) + h2 * 30.f);
        const float a = alpha * fl * std::min(1.f, ph * 6.f) * std::min(1.f, (1.f - ph) * 3.f);
        img(EMBER, x - s * kAsp, y - s, s * 2.f * kAsp, s * 2.f, a);
    }
}
// Fond d'ecran du menu : l'image hors partie ; en partie le jeu reste visible, assombri (la minimap toujours cachee).
void backdrop(bool live, float a) {
    if (!live) {
        img(BG, 0, 0, 1, 1, 1);
        img(GRAD_H, 0, 0, 0.72f, 1, 0.92f);
        img(GRAD_UP, 0, 0.55f, 1, 0.45f, 0.85f);
        img(GRAD_V, 0, 0, 1, 0.3f, 0.55f);
        img(VIGNETTE, 0, 0, 1, 1, 0.8f);
    } else {
        drawRect(0, 0, 1, 1, withAlpha(0x070405FF, 0.62f * a));
        img(GRAD_H, 0, 0, 0.75f, 1, a);
        img(GRAD_H, 0, 0, 0.42f, 1, a);  // deux fois : la minimap disparait
        img(GRAD_UP, 0, 0.6f, 1, 0.4f, 0.8f * a);
        img(VIGNETTE, 0, 0, 1, 1, 0.9f * a);
    }
}
// Grand nombre fait des chiffres peints (manche). y = haut des chiffres, h = leur hauteur (les coulures depassent
// dessous d'environ la moitie). Renvoie la largeur.
float bigNumber(int v, float x, float y, float h, bool orange, int align, float a = 1.f) {
    const std::string s = std::to_string(std::max(0, v));
    // toile 200 x 334 : chiffre de 0.275 a 0.725 en largeur, de 0.21 a 0.70 en hauteur
    const float ch = h / 0.49f, cw = ch * (200.f / 334.f) * kAsp, adv = cw * 0.5f;
    const float total = adv * float(s.size() - 1) + cw * 0.45f;
    float gx = align == 1 ? x - total * 0.5f : align == 2 ? x - total : x;
    for (char c : s) {
        img((orange ? DIGIT_O0 : DIGIT0) + (c - '0'), gx - cw * 0.275f, y - ch * 0.21f, cw, ch, a);
        gx += adv;
    }
    return total;
}
// Nombre de degats (images de uibake « damage ») : x = bord gauche, y = milieu, h = hauteur des chiffres.
void damageNumber(int v, float x, float y, float h, bool gold, float a) {
    const std::string s = std::to_string(std::max(0, v));
    const int base = gold ? DMG_C0 : DMG0;
    if (g_tex[base] < 0) {  // images absentes : texte simple
        text(s, x, y - h * 0.7f, h * 1.3f, withAlpha(gold ? 0xFFD21EFF : 0xFFFFFFFF, a), 0, F_BLACK, 0.f, true);
        return;
    }
    static constexpr float kDmgW[10] = {71, 52, 69, 71, 75, 72, 72, 58, 72, 72};  // encre de chaque chiffre, toile 136 x 176
    const float px = h / 124.f, w = 136.f * px * kAsp, ih = 176.f * px;
    for (char c : s) {
        const float ink = kDmgW[c - '0'] * px * kAsp;
        img(base + (c - '0'), x + ink * 0.5f - w * 0.5f, y - ih * 0.5f, w, ih, a);
        x += ink + 13.f * px * kAsp;
    }
}
}  // namespace ui

// Les degats a cote des ennemis touches : ils eclatent, montent un peu, puis s'effacent.
void drawDamage(uint64_t t) {
    using namespace dmg;
    g_nums.erase(std::remove_if(g_nums.begin(), g_nums.end(), [&](const Num& n) { return t - n.t >= kLife; }), g_nums.end());
    for (Num& n : g_nums) {
        n.shown += (n.lift - n.shown) * 0.4f;
        float x, y;
        if (!g_toScreen(n.at, &x, &y)) continue;
        const float age = float(t - n.t), f = age / float(kLife);
        const float pop = age < 70.f ? 0.7f + 0.85f * age / 70.f : age < 190.f ? 1.55f - 0.55f * (age - 70.f) / 120.f : 1.f;
        const float h = (n.kill ? 0.046f : n.gold ? 0.041f : 0.031f) * pop;
        const float up = 0.055f * (1.f - (1.f - f) * (1.f - f));
        ui::damageNumber(n.value, x + 0.008f, y - n.shown - up, h, n.gold, f < 0.65f ? 1.f : (1.f - f) / 0.35f);
    }
}

// Couleurs des joueurs (liste, HUD d'equipe)
constexpr uint32_t kSlotCol[4] = {0xD9222AFF, 0x4FB3A9FF, 0xE8A93AFF, 0x9C7BD8FF};

int g_lastSel = -1, g_lastPage = -1;
uint64_t g_selAt = 0, g_pageAt = 0, g_menuAt = 0;

// Menu F4 en plein ecran.
void drawMenu() {
    ui::load();
    using namespace ui;
    const std::vector<Row> r = rows();
    if (g_sel >= int(r.size())) g_sel = int(r.size()) - 1;
    if (g_sel < 0) g_sel = 0;
    const uint64_t t = now();
    if (g_page != g_lastPage) g_lastPage = g_page, g_pageAt = t, g_lastSel = -1;
    if (g_sel != g_lastSel) g_lastSel = g_sel, g_selAt = t;
    const bool guest = coop::isGuest(), host = coop::isHost(), lobby = guest || host;
    const bool live = running();
    const float open = ease(float(t - g_menuAt) / 260.f), pageIn = ease(float(t - g_pageAt) / 220.f);

    backdrop(live, open);
    embers(t / 33 * 33, live ? 10 : 26, (live ? 0.5f : 0.9f) * open);  // 30 images/s suffisent

    // ---- en-tete ----
    const float L = 0.055f;
    img(LOGO, L - 0.008f, 0.026f + (1.f - open) * -0.02f, 0.17f, 0, open);
    // joueur, en haut a droite
    {
        const float rx = 0.945f;
        const std::string nick = g_nick.empty() ? std::string(T("JOUEUR", "PLAYER")) : upper(g_nick);
        text(nick, rx, 0.05f, 0.03f, withAlpha(kBone, open), 2, F_SBCOND, 0.05f, true);
        text(std::string(g_lead ? "JASON" : "LUCIA") + "   \xC2\xB7   " + (host ? T("H\xC3\x94TE", "HOST") : guest ? T("INVIT\xC3\x89", "GUEST") : T("SOLO", "SOLO")),
             rx, 0.086f, 0.016f, withAlpha(0xC9A79FFF, 0.85f * open), 2, F_RCOND, 0.18f);
        text(fmt("v%s", kVersion), rx, 0.112f, 0.013f, withAlpha(0x8A8378FF, open), 2, F_LCOND, 0.12f);
        vline(rx + 0.008f, 0.05f, 0.075f, withAlpha(kBlood, open), 0.0018f);
    }

    // ---- titre de la page ----
    const char* page = g_page == P_SHOP       ? T("BOUTIQUE", "SHOP")
                       : g_page == P_MAP      ? T("CARTE", "MAP SELECT")
                       : g_page == P_CUSTOM   ? T("CARTE PERSO", "CUSTOM MAP")
                       : g_page == P_LOBBY    ? T("PARAM\xC3\x88TRES DU LOBBY", "LOBBY SETTINGS")
                       : g_page == P_JOIN     ? T("REJOINDRE UNE PARTIE", "JOIN A LOBBY")
                       : g_page == P_SETTINGS ? T("PARAM\xC3\x88TRES", "SETTINGS")
                       : g_page == P_NICK     ? T("TON PSEUDO", "YOUR NICKNAME")
                       : live                 ? T("EN PARTIE", "IN GAME")
                       : host                 ? T("LOBBY \xC2\xB7 H\xC3\x94TE", "LOBBY \xC2\xB7 HOST")
                       : guest                ? T("LOBBY \xC2\xB7 INVIT\xC3\x89", "LOBBY \xC2\xB7 GUEST")
                                              : T("SURVIE \xC2\xB7 SOLO", "SURVIVAL \xC2\xB7 SOLO");
    const float ty = 0.245f;
    drawRect(L, ty + 0.006f, 0.006f * kAsp * 1.6f, 0.012f, kRed);
    text(page, L + 0.014f, ty, 0.021f, withAlpha(0xE04A4AFF, pageIn), 0, F_SBCOND, 0.22f);
    hline(L, ty + 0.034f, 0.31f * pageIn, withAlpha(0xE9E2D0FF, 0.16f));

    // ---- liste ----
    const bool typing = g_page == P_JOIN || g_page == P_NICK;
    const bool eight = g_page == P_MAIN && r.size() == 8;  // avec CARTE PERSO : assez serrees pour que la carte garde sa place
    const bool dense = r.size() > 7 && !eight, six = !dense && !eight && r.size() > 5;  // 6 ou 7 lignes : un peu plus serrees
    const float rowH = dense ? 0.041f : eight ? 0.035f : six ? 0.0455f : 0.056f, size = dense ? 0.026f : eight ? 0.026f : six ? 0.031f : 0.036f, top = 0.3f, maxH = 0.62f - top;
    const int vis = std::max(1, int(maxH / rowH));
    if (g_sel < g_scroll) g_scroll = g_sel;
    if (g_sel >= g_scroll + vis) g_scroll = g_sel - vis + 1;
    g_scroll = std::clamp(g_scroll, 0, std::max(0, int(r.size()) - vis));
    float y = top;
    if (typing) {
        // champ de saisie
        const float fw = 0.33f, fh = 0.072f;
        img(PANEL, L, y, fw, fh, 0.95f);
        hline(L, y + fh - 0.002f, fw, kRed, 0.003f);
        const std::string label = g_page == P_JOIN ? T("CODE D'INVITATION OU IP:PORT", "INVITE CODE OR IP:PORT") : T("PSEUDO", "NICKNAME");
        text(label, L + 0.012f, y + 0.008f, 0.014f, 0xB89A92FFu, 0, F_RCOND, 0.2f);
        const std::string& v = g_typed;
        text(v, L + 0.012f, y + 0.026f, 0.034f, kBone, 0, g_page == P_JOIN ? F_RCOND : F_SBCOND, g_page == P_JOIN ? 0.12f : 0.03f);
        const float cw = width(v, 0.034f, g_page == P_JOIN ? F_RCOND : F_SBCOND, g_page == P_JOIN ? 0.12f : 0.03f);
        if ((t / 500) % 2) drawRect(L + 0.014f + cw, y + 0.03f, 0.0018f, 0.032f, kRed);
        y += fh + 0.02f;
        y += 0.04f;
    } else {
        for (int i = g_scroll; i < int(r.size()) && i < g_scroll + vis; ++i) {
            const bool sel = i == g_sel;
            const float stagger = ease(float(int64_t(t - g_pageAt) - int64_t(i - g_scroll) * 35) / 200.f);
            const float ox = (1.f - stagger) * -0.02f;
            const std::string label = upper(r[size_t(i)].label);
            const float tw = width(label, size, F_SBCOND, 0.05f);
            if (sel) {
                const float grow = ease(float(t - g_selAt) / 150.f);
                const float bw = (tw + 0.06f) * grow;
                img(BRUSH, L - 0.018f, y - rowH * 0.06f, bw, rowH * 0.98f, 0.95f * stagger);
                drawRect(L - 0.012f, y + rowH * 0.14f, 0.0022f, rowH * 0.66f, withAlpha(0xFFFFFFFF, stagger));
            }
            const uint32_t col = !r[size_t(i)].enabled ? 0x6A635CFFu : sel ? 0xFFFFFFFFu : 0xCFC6B6FFu;
            text(label, L + ox + (sel ? 0.006f : 0.f), y + rowH * 0.16f, size, withAlpha(col, stagger), 0, F_SBCOND, 0.05f, true);
            if (!r[size_t(i)].right.empty()) {
                const std::string& rv = r[size_t(i)].right;
                const bool price = (rv[0] >= '0' && rv[0] <= '9') || rv[0] == '$';
                uint32_t rc = price ? (r[size_t(i)].enabled ? kGold : 0x9A3A3AFFu) : sel ? 0xFFFFFFFFu : 0xA9A091FFu;
                std::string shown = r[size_t(i)].adjust && sel ? "\xE2\x80\xB9  " + upper(rv) + "  \xE2\x80\xBA" : upper(rv);
                text(shown, L + 0.335f, y + rowH * (dense ? 0.22f : 0.26f), dense ? 0.02f : 0.022f, withAlpha(rc, stagger), 2, F_RCOND, 0.08f);
            }
            y += rowH;
        }
        if (g_scroll > 0) text("\xE2\x96\xB2", L + 0.345f, top - 0.004f, 0.013f, kGrey, 1, F_RCOND);
        if (g_scroll + vis < int(r.size())) text("\xE2\x96\xBC", L + 0.345f, y - 0.018f, 0.013f, kGrey, 1, F_RCOND);
        // aide de la ligne choisie
        if (g_sel >= 0 && g_sel < int(r.size()) && !r[size_t(g_sel)].help.empty()) {
            const float a = ease(float(t - g_selAt) / 200.f);
            drawRect(L, y + 0.02f, 0.0016f, 0.022f, withAlpha(kRed, a));
            text(r[size_t(g_sel)].help, L + 0.01f, y + 0.0215f, 0.0185f, withAlpha(0xB8AFA1FFu, a), 0, F_RCOND, 0.03f);
            y += 0.05f;
        }
    }

    // ---- carte de la zone (hors partie, pas pendant les longues listes) ----
    if (!live && !dense) {
        const float cx = L, cw = 0.235f, ch = cw * (520.f / 900.f) / kAsp, cy = std::max(0.648f, y + 0.03f);
        const std::vector<int> listed = g_page == P_MAP || g_page == P_CUSTOM ? mapsOn(g_page) : std::vector<int>();
        const bool browsing = g_sel >= 0 && g_sel < int(listed.size());  // liste des cartes : celle qu'on survole
        const int zi = std::clamp(browsing ? listed[size_t(g_sel)] : coop::g_map, 0, std::max(0, int(g_zones.size()) - 1));
        std::string mapName = zoneName(guest ? coop::g_mapName : (g_zones.empty() ? std::string() : g_zones[size_t(zi)].name));
        const float rad = guest ? coop::g_mapRadius : (g_zones.empty() ? 0.f : g_zones[size_t(zi)].radius);
        const int diff = guest ? coop::g_mapDiff : (g_zones.empty() ? -1 : g_zones[size_t(zi)].diff);
        if (cy + ch < 0.91f) {
            img(MAP, cx, cy, cw, ch, open);
            img(GRAD_UP, cx, cy + ch * 0.45f, cw, ch * 0.55f, 0.85f * open);
            corners(cx - 0.004f, cy - 0.007f, cw + 0.008f, ch + 0.014f, withAlpha(0xE9E2D0FF, 0.55f * open));
            text(T("ZONE DE SURVIE", "SURVIVAL ZONE"), cx + 0.012f, cy + 0.012f, 0.013f, withAlpha(0xE04A4AFF, open), 0, F_SBCOND, 0.25f);
            if (diff >= 0 && !mapName.empty())
                text(diffName(diff), cx + cw - 0.012f, cy + 0.011f, 0.016f, withAlpha(diffColor(diff), open), 2, F_SBCOND, 0.2f);
            text(mapName.empty() ? "\xE2\x80\x94" : upper(mapName), cx + 0.012f, cy + ch - 0.07f, 0.042f, withAlpha(kBone, open), 0, F_SBCOND, 0.03f, true);
            if (rad > 0.f && (guest ? coop::g_mapHash == 0 : g_zones[size_t(zi)].map == 0))
                text(fmt(T("LEONIDA  \xC2\xB7  RAYON %.0f M", "LEONIDA  \xC2\xB7  %.0f M RADIUS"), rad) + ((guest ? coop::g_mapDark : C.blackout) ? "  \xC2\xB7  BLACKOUT" : ""),
                     cx + 0.012f, cy + ch - 0.024f, 0.014f,
                     withAlpha(0xC9BFAEFFu, open), 0, F_RCOND, 0.2f);
        }
    }

    // ---- colonne de droite : escouade, ou bilan en solo pendant une partie ----
    const float rx = 0.615f, rw = 0.33f;
    int n = 0;
    for (const coop::Mate& m : coop::g_mates) n += m.used;
    if (!lobby) n = 1;
    if (lobby || !live) {
        text(T("ESCOUADE", "SQUAD"), rx, ty, 0.021f, withAlpha(0xE04A4AFF, open), 0, F_SBCOND, 0.22f);
        text(fmt("%d / 4", n), rx + rw, ty, 0.021f, withAlpha(kBone, open), 2, F_SBCOND, 0.12f);
        hline(rx, ty + 0.034f, rw, withAlpha(0xE9E2D0FF, 0.16f));
        float py = 0.3f;
        for (int i = 0; i < net::kMaxPlayers; ++i) {
            const coop::Mate& m = coop::g_mates[i];
            const bool used = lobby ? m.used : i == 0;
            const bool self = lobby ? i == coop::mySlot() : i == 0;
            const float a = ease(float(int64_t(t - g_menuAt) - i * 60) / 260.f);
            const float sh = 0.062f;
            if (used) {
                const std::string name = lobby ? m.name : (g_nick.empty() ? std::string(T("Toi", "You")) : g_nick);
                img(PANEL, rx, py, rw, sh, 0.92f * a);
                drawRect(rx, py, 0.0035f, sh, withAlpha(kSlotCol[i], a));
                if (self) hgrad(rx, py, rw * 0.6f, sh, kSlotCol[i], 0.16f * a, 0.f);
                text(std::to_string(i + 1), rx + 0.022f, py + 0.012f, 0.036f, withAlpha(kSlotCol[i], a), 1, F_LCOND);
                text(upper(name), rx + 0.044f, py + 0.008f, 0.028f, withAlpha(self ? 0xFFFFFFFFu : kBone, a), 0, F_SBCOND, 0.04f, true);
                const bool jason = self ? g_lead != 0 : m.lead != 0;
                text(std::string(jason ? "JASON" : "LUCIA") + (i == 0 && lobby ? std::string("   \xC2\xB7   ") + T("H\xC3\x94TE", "HOST") : ""),
                     rx + 0.044f, py + 0.04f, 0.0135f, withAlpha(0xB0A598FFu, a), 0, F_RCOND, 0.2f);
                if (lobby && !self && m.fresh) {
                    const char* st = m.dead ? T("\xC3\x80 TERRE", "DOWN") : T("EN JEU", "IN GAME");
                    text(st, rx + rw - 0.012f, py + 0.022f, 0.015f, withAlpha(m.dead ? kRed : 0x8FD18FFFu, a), 2, F_SBCOND, 0.15f);
                } else if (lobby && !live) {
                    text(T("PR\xC3\x8AT", "READY"), rx + rw - 0.012f, py + 0.022f, 0.015f, withAlpha(0x8FD18FFFu, a), 2, F_SBCOND, 0.15f);
                }
            } else {
                // place vide
                const uint32_t lc = withAlpha(0xE9E2D0FF, 0.14f * a);
                hline(rx, py, rw, lc, 0.0012f), hline(rx, py + sh - 0.0012f, rw, lc, 0.0012f);
                vline(rx, py, sh, lc), vline(rx + rw - 0.0011f, py, sh, lc);
                if (lobby) {
                    const int dots = int((t / 380) % 4);
                    text(std::string(T("RECHERCHE D'UN JOUEUR", "SEARCHING FOR PLAYER")) + std::string(size_t(dots), '.'), rx + 0.044f, py + 0.021f, 0.017f,
                         withAlpha(0x8A8276FFu, a), 0, F_RCOND, 0.16f);
                    for (int k = 0; k < 3; ++k) {
                        const float pulse = 0.5f + 0.5f * std::sin(float(t) / 180.f - float(k) * 0.9f);
                        drawRect(rx + 0.016f + float(k) * 0.007f, py + 0.028f, 0.0035f, 0.0062f, withAlpha(0xE8781EFFu, (0.25f + 0.75f * pulse) * a));
                    }
                } else {
                    text(T("PLACE LIBRE", "OPEN SLOT"), rx + 0.044f, py + 0.021f, 0.017f, withAlpha(0x5E574EFFu, a), 0, F_RCOND, 0.16f);
                }
            }
            py += sh + 0.01f;
        }
        // carte d'info sous l'escouade : code, connexion, ou solo
        py += 0.02f;
        const float bh = 0.115f;
        img(PANEL, rx, py, rw, bh, 0.9f * open);
        corners(rx, py, rw, bh, withAlpha(0xE9E2D0FF, 0.35f * open), 0.01f);
        if (host) {
            const bool waiting = coop::g_upnp.state.load() == net::Upnp::State::Working;
            const std::string code = !coop::g_code.empty() ? coop::g_code : coop::g_vpnCode;
            text(!coop::g_code.empty() ? T("CODE D'INVITATION", "INVITE CODE") : !code.empty() ? T("CODE RADMIN VPN", "RADMIN VPN CODE") : T("CODE D'INVITATION", "INVITE CODE"),
                 rx + 0.016f, py + 0.014f, 0.014f, withAlpha(0xE04A4AFF, open), 0, F_SBCOND, 0.25f);
            text(code.empty() ? (waiting ? std::string(T("OUVERTURE DU PORT\xE2\x80\xA6", "OPENING PORT\xE2\x80\xA6")) : std::string("\xE2\x80\x94")) : code,
                 rx + 0.016f, py + 0.035f, code.empty() ? 0.024f : 0.04f, withAlpha(kBone, open), 0, F_RCOND, code.empty() ? 0.1f : 0.14f, true);
            text(T("PARAM\xC3\x88TRES DU LOBBY  \xE2\x80\xBA  ENTR\xC3\x89" "E POUR COPIER", "LOBBY SETTINGS  \xE2\x80\xBA  ENTER TO COPY"), rx + 0.016f, py + 0.088f, 0.0125f,
                 withAlpha(0x9A9184FFu, open), 0, F_RCOND, 0.18f);
        } else if (guest) {
            text(T("CONNEXION", "CONNECTION"), rx + 0.016f, py + 0.014f, 0.014f, withAlpha(0xE04A4AFF, open), 0, F_SBCOND, 0.25f);
            text(coop::S.connected() ? (live ? T("EN PARTIE AVEC L'H\xC3\x94TE", "PLAYING WITH THE HOST") : T("EN ATTENTE DE L'H\xC3\x94TE", "WAITING FOR THE HOST"))
                                     : T("CONNEXION\xE2\x80\xA6", "CONNECTING\xE2\x80\xA6"),
                 rx + 0.016f, py + 0.038f, 0.03f, withAlpha(kBone, open), 0, F_SBCOND, 0.05f, true);
            text(T("L'H\xC3\x94TE CHOISIT LA CARTE ET LANCE LA PARTIE", "THE HOST PICKS THE MAP AND STARTS"), rx + 0.016f, py + 0.088f, 0.0125f,
                 withAlpha(0x9A9184FFu, open), 0, F_RCOND, 0.18f);
        } else {
            text(T("PARTIE SOLO", "SOLO GAME"), rx + 0.016f, py + 0.014f, 0.014f, withAlpha(0xE04A4AFF, open), 0, F_SBCOND, 0.25f);
            text(T("JOUE \xC3\x80 PLUSIEURS", "PLAY WITH FRIENDS"), rx + 0.016f, py + 0.038f, 0.03f, withAlpha(kBone, open), 0, F_SBCOND, 0.05f, true);
            text(T("PARAM\xC3\x88TRES DU LOBBY  \xE2\x80\xBA  CR\xC3\x89" "ER UNE PARTIE", "LOBBY SETTINGS  \xE2\x80\xBA  CREATE LOBBY"), rx + 0.016f, py + 0.088f, 0.0125f,
                 withAlpha(0x9A9184FFu, open), 0, F_RCOND, 0.18f);
        }
    } else {
        // solo en partie : bilan
        text(T("BILAN", "STATUS"), rx, ty, 0.021f, withAlpha(0xE04A4AFF, open), 0, F_SBCOND, 0.22f);
        hline(rx, ty + 0.034f, rw, withAlpha(0xE9E2D0FF, 0.16f));
        const float by = 0.3f;
        text(T("MANCHE", "ROUND"), rx, by, 0.016f, 0xB0A598FFu, 0, F_RCOND, 0.25f);
        bigNumber(std::max(1, g_round), rx, by + 0.035f, 0.1f, g_special, 0, open);
        auto stat = [&](float yy, const char* k, const std::string& v, uint32_t c) {
            text(k, rx + 0.14f, yy, 0.015f, 0xB0A598FFu, 0, F_RCOND, 0.25f);
            text(v, rx + 0.14f, yy + 0.02f, 0.04f, c, 0, F_SBCOND, 0.03f, true);
        };
        stat(by + 0.01f, T("ARGENT", "CASH"), money(g_money), kGold);
        stat(by + 0.09f, T("\xC3\x89LIMIN\xC3\x89S", "KILLS"), std::to_string(g_kills), kBone);
    }

    // ---- message du lobby ----
    if (!coop::g_status.empty() && t - coop::g_statusAt < 15000) {
        const float a = std::min(1.f, float(15000 - (t - coop::g_statusAt)) / 800.f) * open;
        img(BRUSH_DARK, rx - 0.03f, 0.83f, rw + 0.04f, 0.055f, 0.95f * a);
        text(coop::g_status, rx + rw, 0.845f, 0.018f, withAlpha(kBone, a), 2, F_RCOND, 0.03f);
    }

    // ---- pied de page ----
    hline(L, 0.92f, 0.89f, withAlpha(0xE9E2D0FF, 0.1f * open));
    float kx = L;
    if (typing) {
        kx = keycap(kx, 0.935f, T("ENTR\xC3\x89" "E", "ENTER"), T("Valider", "Confirm"), open);
        kx = keycap(kx, 0.935f, "CTRL+V", T("Coller", "Paste"), open);
        keycap(kx, 0.935f, T("\xC3\x89" "CHAP", "ESC"), T("Annuler", "Cancel"), open);
    } else {
        kx = keycap(kx, 0.935f, T("ENTR\xC3\x89" "E", "ENTER"), T("Choisir", "Select"), open);
        kx = keycap(kx, 0.935f, T("\xC3\x89" "CHAP", "ESC"), g_page == P_MAIN ? T("Fermer", "Close") : T("Revenir", "Back"), open);
        if (g_sel >= 0 && g_sel < int(r.size()) && r[size_t(g_sel)].adjust) keycap(kx, 0.935f, "\xE2\x86\x90 \xE2\x86\x92", T("Changer", "Change"), open);
    }
    if (host) {
        const auto st = coop::g_upnp.state.load();
        const char* nat = st == net::Upnp::State::Open ? T("UPNP : OUVERT", "UPNP: OPEN") : st == net::Upnp::State::Working ? "UPNP : \xE2\x80\xA6" : T("UPNP : FERM\xC3\x89", "UPNP: CLOSED");
        text(fmt("%s   \xC2\xB7   PORT %d", nat, C.port), 0.945f, 0.942f, 0.0145f, withAlpha(0x9A9184FFu, open), 2, F_RCOND, 0.18f);
    }
}

void drawVignette(float intensity) {
    ui::load();
    ui::img(ui::BLOOD, 0, 0, 1, 1, std::clamp(intensity, 0.f, 1.f));
}

// Introduction : bandes de cinema, nom de la carte pendant le tour, fondus au noir. Aucun message de chargement.
void drawIntro(uint64_t t) {
    using namespace ui;
    const float since = cine::secs(cine::g_began, t);
    const float tour = cine::g_step == cine::S_TOUR ? cine::secs(cine::g_from, t) : -1.f;
    const float leave = intro::smooth((tour - (intro::kTour - 0.9f)) / 0.8f);
    const float bar = 0.105f * intro::smooth(since / 0.8f) * (1.f - leave);
    if (bar > 0.f) {
        drawRect(0, 0, 1, bar, 0x000000FFu);
        drawRect(0, 1.f - bar, 1, bar, 0x000000FFu);
    }
    const float name = intro::smooth((tour - 0.9f) / 0.6f) * (1.f - intro::smooth((tour - (intro::kTour - 1.7f)) / 0.5f));
    if (name > 0.f && g_zone >= 0) {
        const Zone& z = g_zones[size_t(g_zone)];
        const float y = 0.012f * (1.f - name);  // au centre : la mini-carte du jeu est en bas a gauche
        text(diffName(z.diff), 0.5f, 0.755f + y, 0.018f, withAlpha(diffColor(z.diff), name), 1, F_SBCOND, 0.35f, true);
        text(upper(zoneName(z.name)), 0.5f, 0.775f + y, 0.08f, withAlpha(kBone, name), 1, F_SBCOND, 0.05f, true);
    }
    float black = 1.f - std::clamp((since - 0.25f) / 0.7f, 0.f, 1.f);
    if (cine::g_cutAt) black = std::max(black, std::clamp(cine::secs(cine::g_cutAt, t) / 0.22f, 0.f, 1.f));
    if (black > 0.f) drawRect(0, 0, 1, 1, withAlpha(0x000000FFu, black));
}

void drawHud() {
    if (!running()) return;
    ui::load();
    using namespace ui;
    const uint64_t t = now();
    if (cine::on()) {
        drawIntro(t);
        return;
    }
    drawDamage(t);
    const Ped pl = me();
    if (playing() && exists(pl)) {  // sang sur les bords quand la vie est basse
        const int mx = std::max(1, maxHealth(pl));
        const float ratio = float(health(pl)) / float(mx);
        if (ratio > 0.f && ratio < 0.45f)
            drawVignette((0.45f - ratio) / 0.45f * (0.75f + 0.25f * std::sin(float(t % 100000) / 180.f)));
    }

    // Manche : chiffres peints en haut a gauche
    const float x = 0.03f, y = 0.025f;
    const bool special = g_special && g_round > 0;
    if (g_round > 0) {
        float a = 1.f;
        if (g_roundFxAt && t - g_roundFxAt < 3000) a = 0.35f + 0.65f * (std::sin(float(t - g_roundFxAt) / 70.f) > 0.f ? 1.f : 0.f);
        const float h = 0.1f, nw = bigNumber(g_round, x, y + 0.012f, h, special, 0, a);
        const float lx = x + nw + 0.018f, y2 = y + 0.012f + h - (special ? 0.05f : 0.026f);
        if (g_phase == Phase::Wave) {
            const int left = g_toSpawn + aliveCount();
            drawRect(lx - 0.008f, y2 + 0.004f, 0.0018f, 0.02f, special ? kOrange : kRed);
            text(fmt(special ? T("%d B\xC3\x8A" "TE%s", "%d BEAST%s") : T("%d ZOMBIE%s", "%d ZOMBIE%s"), left, left > 1 ? "S" : ""), lx, y2, 0.022f, kBone, 0, F_SBCOND,
                 0.12f, true);
            if (special) text(upper(specialName()), lx, y2 + 0.028f, 0.016f, kOrange, 0, F_SBCOND, 0.2f, true);
        } else if (g_phase == Phase::Intermission) {
            const int s = int((g_phaseUntil > t ? g_phaseUntil - t : 0) / 1000) + 1;
            drawRect(lx - 0.008f, y2 + 0.004f, 0.0018f, 0.02f, kRed);
            text(fmt(T("PROCHAINE MANCHE  %d", "NEXT ROUND  %d"), s), lx, y2, 0.02f, kBone, 0, F_SBCOND, 0.14f, true);
        }
    } else if (g_phase == Phase::Preparing || g_phase == Phase::Intermission) {
        text(T("PR\xC3\x89PARATION", "GET READY"), x, y + 0.01f, 0.026f, kBone, 0, F_SBCOND, 0.25f, true);
    }

    // Argent : en bas a droite, sur un coup de pinceau, avec les gains qui montent
    static float shown = 0.f;
    shown += (float(g_money) - shown) * 0.18f;
    if (std::fabs(float(g_money) - shown) < 1.f) shown = float(g_money);
    const float mx = 0.97f, my = 0.862f;
    img(BRUSH_DARK, mx - 0.2f, my - 0.012f, 0.24f, 0.08f, 0.9f);
    text(T("ARGENT", "CASH"), mx, my, 0.014f, 0xE04A4AFFu, 2, F_SBCOND, 0.3f);
    text(money(int(shown + 0.5f)), mx, my + 0.016f, 0.042f, kBone, 2, F_SBCOND, 0.04f, true);
    for (const Popup& p : g_popups) {
        const uint64_t age = t - p.at;
        if (age >= 1400) continue;
        const float f = float(age) / 1400.f;
        text(p.text, mx - 0.03f + p.dx, my - 0.03f - 0.07f * f, 0.03f, withAlpha(p.color, f < 0.65f ? 1.f : (1.f - f) / 0.35f), 2, F_SBCOND, 0.04f, true);
    }
    g_popups.erase(std::remove_if(g_popups.begin(), g_popups.end(), [&](const Popup& p) { return t - p.at >= 1400; }), g_popups.end());

    if (playing()) perks::drawHud(t);

    // Bonus ramasse : annonce au centre, avec son icone
    if (const float a = fade(g_bonusFxAt, 180, 2200, 700); a > 0.f) {
        const float pop = 1.f + 0.25f * std::max(0.f, 1.f - float(t - g_bonusFxAt) / 220.f);
        const float is = 0.075f * pop;
        img(BAND, 0.33f, 0.6f, 0.34f, 0.1f, 0.95f * a);
        img(ICON0 + g_bonusFx, 0.5f - is * kAsp * 0.5f, 0.53f - (pop - 1.f) * 0.03f, is * kAsp, is, a);
        text(upper(bonusName(g_bonusFx)), 0.5f, 0.612f, 0.036f, withAlpha(kBone, a), 1, F_SBCOND, 0.06f, true);
    }
    // Bonus en cours : icones en bas au centre, qui clignotent a la fin
    {
        int n = 0;
        for (int b = 0; b < B_COUNT; ++b) n += bonusOn(BonusId(b));
        const float is = 0.062f, gap = 0.012f, iw = is * kAsp;
        float bx = 0.5f - (float(n) * iw + float(std::max(0, n - 1)) * gap) * 0.5f;
        for (int b = 0; b < B_COUNT; ++b) {
            if (!bonusOn(BonusId(b))) continue;
            const int s = int((g_bonusLeft[b] + 999.0) / 1000.0);
            const bool blink = s <= 5 && std::sin(float(t % 100000) / (s <= 2 ? 50.f : 90.f)) < 0.f;
            img(ICON0 + b, bx, 0.855f, iw, is, blink ? 0.25f : 1.f);
            text(fmt("%d", s), bx + iw * 0.5f, 0.92f, 0.017f, s <= 5 ? kRed : kBone, 1, F_SBCOND, 0.08f, true);
            bx += iw + gap;
        }
    }

    // Annonces au centre
    if (const float a = fade(g_roundFxAt, 350, 2300, 900); a > 0.f) {
        text(special ? upper(specialName()) : std::string(T("MANCHE", "ROUND")), 0.5f, 0.215f, 0.028f,
             withAlpha(special ? kOrange : kBone, a), 1, F_SBCOND, 0.5f, true);
        const float grow = 1.f + 0.12f * (1.f - ease(float(t - g_roundFxAt) / 500.f));
        bigNumber(g_round, 0.5f, 0.27f - (grow - 1.f) * 0.06f, 0.13f * grow, special, 1, a);
    } else if (const float b = fade(g_endFxAt, 300, 1900, 800); b > 0.f) {
        img(BAND, 0.27f, 0.255f, 0.46f, 0.14f, 0.9f * b);
        text(fmt(T("MANCHE %d TERMIN\xC3\x89" "E", "ROUND %d COMPLETE"), g_round), 0.5f, 0.275f, 0.05f, withAlpha(kBone, b), 1, F_SBCOND, 0.06f, true);
        text(T("PRIME  +", "REWARD  +") + money(g_endBonus), 0.5f, 0.345f, 0.022f, withAlpha(kGold, b), 1, F_SBCOND, 0.2f, true);
    } else if (t < g_bannerUntil) {
        const float c = std::min(1.f, float(g_bannerUntil - t) / 600.f);
        text(upper(g_banner), 0.5f, 0.25f, 0.11f, withAlpha(0xC8141EFFu, c), 1, F_SBCOND, 0.04f, true);
    }

    // Message en bas au centre
    if (const float a = fade(g_msgAt, 150, 3200, 600); a > 0.f && !g_msg.empty()) {
        const float w = std::min(0.8f, width(g_msg, 0.022f, F_RCOND, 0.03f) + 0.2f);
        img(BAND, 0.5f - w * 0.5f, 0.785f, w, 0.06f, 0.92f * a);
        text(g_msg, 0.5f, 0.8f, 0.022f, withAlpha(kBone, a), 1, F_RCOND, 0.03f, true);
    }

    // Fin de partie
    if (g_phase == Phase::GameOver && g_overAt) {
        const float a = std::min(1.f, float(t - g_overAt) / 1200.f), a2 = ease(float(t - g_overAt) / 900.f - 0.4f);
        drawRect(0, 0, 1, 1, withAlpha(0x060203E0, a));
        img(VIGNETTE, 0, 0, 1, 1, a);
        img(BLOOD, 0, 0, 1, 1, 0.55f * a);
        const int go = g_en ? GO_EN : GO_FR;
        const float gw = g_en ? 0.42f : 0.56f;
        const std::string over = T("PARTIE TERMIN\xC3\x89" "E", "GAME OVER");  // les images n'existent qu'en anglais et en francais
        if (over == "GAME OVER" || !g_en) img(go, 0.5f - gw * 0.5f, 0.2f - (1.f - a2) * 0.02f, gw, 0, a2);
        else text(over, 0.5f, 0.23f - (1.f - a2) * 0.02f, 0.13f, withAlpha(0xC8141EFFu, a2), 1, F_SBCOND, 0.04f, true);
        if (!g_overWhy.empty()) text(upper(g_overWhy), 0.5f, 0.43f, 0.02f, withAlpha(kOrange, a2), 1, F_SBCOND, 0.3f, true);
        // trois chiffres
        const float sy = 0.5f, cw = 0.16f;
        const std::string vals[3] = {std::to_string(g_round), std::to_string(g_kills), money(g_money)};
        const char* keys[3] = {T("MANCHE ATTEINTE", "ROUND REACHED"), T("\xC3\x89LIMIN\xC3\x89S", "KILLS"), T("ARGENT", "CASH")};
        for (int i = 0; i < 3; ++i) {
            const float b = ease(float(int64_t(t - g_overAt) - 900 - i * 150) / 400.f);
            const float cx = 0.5f + float(i - 1) * cw;
            text(vals[i], cx, sy, 0.06f, withAlpha(i == 0 ? 0xE04A4AFFu : kBone, b), 1, F_SBCOND, 0.02f, true);
            text(keys[i], cx, sy + 0.075f, 0.014f, withAlpha(0xA99F90FFu, b), 1, F_RCOND, 0.3f);
            if (i) vline(cx - cw * 0.5f, sy + 0.01f, 0.08f, withAlpha(0xE9E2D0FF, 0.18f * b));
        }
    }

    // Hors de la zone : compte a rebours
    if (playing() && g_outSince) {
        const uint64_t gone = std::min(kOutMs, t - g_outSince);
        const int left = int((kOutMs - gone + 999) / 1000);
        drawVignette(0.75f + 0.25f * std::sin(float(t % 100000) / 120.f));
        img(BAND, 0.29f, 0.22f, 0.42f, 0.075f, 0.9f);
        text(T("RETOURNE DANS LA ZONE", "GET BACK IN THE ZONE"), 0.5f, 0.233f, 0.036f, 0xFF4A50FFu, 1, F_SBCOND, 0.1f, true);
        bigNumber(left, 0.5f, 0.32f, 0.085f, left > 5, 1);
        text(T("SINON LA PARTIE EST PERDUE", "OR THE GAME IS LOST"), 0.5f, 0.47f, 0.016f, kBone, 1, F_RCOND, 0.3f, true);
    }

    // Teleportation : ecran de chargement le temps que le decor charge
    if (g_loading) {
        img(BG, 0, 0, 1, 1, 1);
        img(GRAD_UP, 0, 0.45f, 1, 0.55f, 1);
        img(VIGNETTE, 0, 0, 1, 1, 0.8f);
        embers(t, 18, 0.9f);
        img(LOGO, 0.055f, 0.06f, 0.17f, 0);
        const bool back = g_phase == Phase::Stopping;
        const bool real = g_phase == Phase::Preparing;  // lancement : vraie progression ; retour ou replacement : barre qui va et vient
        text(back ? T("RETOUR", "RETURNING") : T("CHARGEMENT DE LA ZONE", "LOADING ZONE"), 0.055f, 0.8f, 0.016f, 0xE04A4AFFu, 0, F_SBCOND, 0.35f);
        if (g_zone >= 0 && !back) {
            const Zone& z = g_zones[size_t(g_zone)];
            text(upper(zoneName(z.name)), 0.055f, 0.82f, 0.06f, kBone, 0, F_SBCOND, 0.03f, true);
            text(diffName(z.diff), 0.355f, 0.885f, 0.016f, diffColor(z.diff), 2, F_SBCOND, 0.2f);
        }
        if (real) {
            const float at = progress::drawn(t);
            hline(0.055f, 0.91f, 0.3f, 0xE9E2D022u, 0.005f);
            hline(0.055f, 0.91f, 0.3f * at, kRed, 0.005f);
            text(progress::g_what, 0.055f, 0.924f, 0.018f, kBone, 0, F_RCOND, 0.04f);
            text(fmt("%d %%", int(at * 100.f + 0.01f)), 0.355f, 0.92f, 0.024f, kBone, 2, F_SBCOND, 0.04f);
        } else {
        const float p = std::fmod(float(t) / 1400.f, 1.f) * 1.3f, s0 = std::max(0.f, p - 0.3f), s1 = std::min(1.f, p);
        hline(0.055f, 0.91f, 0.3f, 0xE9E2D022u, 0.003f);
        if (s1 > s0) hline(0.055f + 0.3f * s0, 0.91f, 0.3f * (s1 - s0), kRed, 0.003f);
        }
    }
    if (cine::g_openAt && t - cine::g_openAt < 450)  // introduction passee : retour du noir
        drawRect(0, 0, 1, 1, withAlpha(0x000000FFu, 1.f - float(t - cine::g_openAt) / 450.f));
}

void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDownBefore, BOOL isUpNow) {
    if (box3d::isUseKey(key)) g_useHeld = !isUpNow;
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
        if (cine::on()) {  // introduction : Entree / Espace / Echap (B a la manette) la passent, le reste attend
            // Pas le bouton A : VODKA l'envoie aussi pour Entree et Maj, la touche qui lance la partie passait l'intro.
            const bool skip = k == VK_RETURN || k == VK_SPACE || k == VK_ESCAPE || k == VK_GAMEPAD_B;
            if (skip && !repeat && !cine::g_hurry && now() - cine::g_began > 1500) {
                cine::g_hurry = true;
                logf("intro : passee avec la touche %lu", (unsigned long)k);
            }
            continue;
        }
        if (g_typing && g_menuOpen) {  // saisie : code d'invitation ou pseudo
            if (repeat) continue;
            const size_t maxLen = g_typeFor == TY_NICK ? 20 : 40;
            const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && !(GetAsyncKeyState(VK_RMENU) & 0x8000);
            if (k == VK_RETURN) {
                const std::string s = trimmed(g_typed);
                if (g_typeFor == TY_CODE) {
                    g_typing = false;
                    play(S_SELECT);
                    coop::joinLobby(s);
                    go(P_LOBBY);
                } else if (g_typeFor == TY_NICK) {
                    if (s.empty()) {
                        play(S_DENY);
                        continue;
                    }
                    g_typing = false;
                    g_nick = s;
                    savePlayer();
                    coop::sendInfo();
                    play(S_SELECT);
                    logf("pseudo : %s", g_nick.c_str());
                    go(g_page == P_NICK && g_nickFirst ? P_MAIN : P_SETTINGS);
                    if (g_nickFirst) g_nickFirst = false;
                }
            } else if (k == VK_ESCAPE) {
                g_typing = false;
                if (g_page == P_NICK && g_nick.empty()) g_menuOpen = false;  // redemande a la prochaine ouverture
                else go(g_page == P_JOIN ? P_LOBBY : g_page == P_NICK ? (g_nickFirst ? P_MAIN : P_SETTINGS) : P_MAIN);
            } else if (k == VK_BACK) {
                while (!g_typed.empty() && (g_typed.back() & 0xC0) == 0x80) g_typed.pop_back();
                if (!g_typed.empty()) g_typed.pop_back();
            } else if (ctrl && k == 'V') {
                g_typed += pasteText();
                if (g_typed.size() > maxLen) g_typed.resize(maxLen);
            } else if (!ctrl && g_typed.size() < maxLen) {
                BYTE ks[256] = {};
                if (GetAsyncKeyState(VK_SHIFT) & 0x8000) ks[VK_SHIFT] = 0x80;
                if (GetKeyState(VK_CAPITAL) & 1) ks[VK_CAPITAL] = 1;
                if ((GetAsyncKeyState(VK_RMENU) & 0x8000)) ks[VK_CONTROL] = ks[VK_MENU] = 0x80;  // Alt Gr
                wchar_t wc[4] = {};
                const int n = ToUnicodeEx(k, MapVirtualKeyW(k, MAPVK_VK_TO_VSC), ks, wc, 4, 4, GetKeyboardLayout(0));
                if (n == 1 && wc[0] >= 32 && !(g_typeFor == TY_NICK && wc[0] == L'|')) {
                    char u[8] = {};
                    const int len = WideCharToMultiByte(CP_UTF8, 0, wc, 1, u, sizeof(u), nullptr, nullptr);
                    g_typed.append(u, size_t(std::max(0, len)));
                }
            }
            continue;
        }
        if (int(k) == C.openKey) {
            g_menuOpen = !g_menuOpen;
            if (g_menuOpen) refreshLanguage();
            if (g_menuOpen) theatre::scan();  // une carte ajoutee pendant que le jeu tourne apparait tout de suite
            g_menuAt = now();
            play(S_MOVE);
            go(P_MAIN);
            g_typing = false;
            if (g_menuOpen && g_nick.empty()) {  // premiere ouverture : choisir un pseudo
                g_nickFirst = true;
                go(P_NICK);
                startTyping(TY_NICK, "");
            }
            continue;
        }
        if (!g_menuOpen) {
            if (!repeat && box3d::isUseKey(k) && !perks::use() && !punch::use() && !theatre::use()) boxw::use();
            continue;
        }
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
            if (g_sel < n && r[g_sel].act && (r[g_sel].enabled || g_page == P_SHOP)) play(S_SELECT), r[g_sel].act();  // en boutique, le refus explique pourquoi
        } else if (k == VK_BACK || k == VK_NUMPAD0 || k == VK_LEFT || k == VK_GAMEPAD_B || k == VK_ESCAPE) {
            if (g_page != P_MAIN) go(P_MAIN);
            else g_menuOpen = false;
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
// Pause : menu F4 ouvert pendant une partie. Zombies figes (position bloquee, taches effacees),
// aucune apparition, minuteries (entre-manches, sortie de zone, apparitions) arretees.
// ---------------------------------------------------------------------------------------------------------------
void updatePause(uint64_t t) {
    static uint64_t last = 0;
    const uint64_t dt = last ? t - last : 0;
    last = t;
    const bool want = playing() && g_menuOpen && !coop::inGame();  // en coop, pas de pause
    if (want) {
        if (g_phase == Phase::Intermission) g_phaseUntil += dt;
        if (g_outSince) g_outSince += dt;
        g_nextSpawn += dt;
        punch::shift(dt);
        perks::shift(dt);
        boxw::shift(dt);  // le menu ouvert arrete aussi le tirage et le delai pour prendre l'arme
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
                z.stall.since = 0;
                z.lastNear = z.lastMove = t;  // le temps de pause ne compte pas comme un blocage
                z.closing = {}, z.cuts = 0, z.cutSince = 0, z.suspect = false;
            }
    }
    if (want != g_paused) logf(want ? "pause : zombies figes" : "pause terminee");
    g_paused = want;
}

// ---------------------------------------------------------------------------------------------------------------
// Boite mystere : deroulement et animation
// ---------------------------------------------------------------------------------------------------------------
// Mouvement du couvercle et de la lumiere, utilises par box3d_geom.h et box3d_fx.h. La boite s'ouvre seulement dans le
// monde (box3d_game.h).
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
        while (t < float(box3d::kSpinMs) - 50.f) v.push_back(t), v.push_back(t + 160.f), t += gap, gap *= 0.86f;
        return v;
    }();
    return b;
}

void giveBoxWeapon(int pick) {
    const BoxWeapon w = kBox[pick];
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
uint32_t boxTint(const float* tint, float strength) {
    auto b = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    return b(tint[0]) << 24 | b(tint[1]) << 16 | b(tint[2]) << 8 | uint32_t(std::clamp(strength * 128.f, 0.f, 255.f));
}
void gameOver(const char*) {
    if (g_phase == Phase::GameOver) return;
    if (coop::hostGame()) coop::sendStop(true);
    g_phase = Phase::GameOver;
    g_phaseUntil = now() + 7000;
    g_overAt = now();
    g_outSince = 0;
    play(S_GAMEOVER);
}

// ---------------------------------------------------------------------------------------------------------------
// Coop (jusqu'a 4 joueurs, pair a pair, sans serveur : voir net.h)
//
// L'hote fait tourner la partie : manches, zombies (IA, PV), primes de fin de manche. Il envoie a chacun, 15 fois par
// seconde, la position de tous les joueurs et de tous les zombies. Chaque autre joueur est une « marionnette » : un
// PNJ invincible du meme personnage, pousse vers la position recue (vitesse + rattrapage, idee de LuzLink). Chez un
// invite, chaque zombie est une copie qui suit l'original ; quand l'hote dit qu'un zombie vise ce joueur et qu'il est
// tout pres, la copie attaque elle-meme (les coups font mal pour de vrai). Les tirs d'un invite sur une copie partent
// chez l'hote (« j'ai touche le zombie 12, 1 balle dans la tete »), qui retire les PV et annonce la mort a tous ; la
// prime va a celui qui a tue. Argent, boutique et bonus restent a chaque joueur ; la boite 3D est commune, un seul acheteur a la fois (la nuke passe par l'hote).
// Un joueur mort revient a la manche suivante ; la partie est perdue quand tout le monde est a terre.
// ---------------------------------------------------------------------------------------------------------------
namespace coop {

enum Msg : uint8_t { M_LOBBY = 1, M_START, M_PHASE, M_ZSPAWN, M_ZDEAD, M_ZGONE, M_HIT, M_NUKE, M_STOP, M_INFO };
enum StateMsg : uint8_t { S_PLAYER = 1, S_WORLD = 2 };
constexpr uint64_t kLeadKey[2] = {0x6B13B6B43F959856ull /* player_story000_00 : Lucia */,
                                  0xFBF1DAE41545B75Dull /* player_story000_01 : Jason */};
constexpr double kStateEvery = 1000.0 / 30.0;  // 30 par seconde

std::vector<std::vector<uint8_t>> g_pending;  // invite : phases recues pendant sa preparation
std::vector<uint16_t> g_deadEarly;            // invite : zombies morts avant que leur copie existe
uint64_t g_lobbyAt = 0, g_allDownSince = 0;
double g_nextState = 0;
sync::Clock g_hostClock;  // invite : l'heure de l'hote, pour les zombies
Vector3 g_myLast;
double g_myLastAt = 0;
Vector3 g_myVel;
bool g_reviveDue = false, g_upnpSeen = false;
bool g_reviveHere = false;  // releve par un equipier : retour la ou il est tombe, pas au depart
Vector3 g_fell;             // ou je suis tombe
float g_fellHeading = 0.f;
int g_cash = 0;  // hote : prime de la manche finie, envoyee avec la phase suivante

void status(const std::string& s) {
    g_status = s;
    g_statusAt = now();
    logf("coop : %s", s.c_str());
}

std::string needMap(const std::string& name) {
    return fmt(T("Il te manque la carte perso \xC2\xAB %s \xC2\xBB (la m\xC3\xAAme que l'h\xC3\xB4te).", "You need the custom map \"%s\" (same as the host)."), name.c_str());
}

std::string nameOf(int slot) {
    if (slot >= 0 && slot < net::kMaxPlayers && !g_mates[slot].name.empty()) return g_mates[slot].name;
    return fmt(T("Joueur %d", "Player %d"), slot + 1);
}

void sendLobby() {
    if (!isHost()) return;
    g_mates[0].used = true;
    g_mates[0].name = g_nick;
    g_mates[0].lead = uint8_t(g_lead);
    net::Writer w;
    w.u8(M_LOBBY);
    int n = 0;
    for (const Mate& m : g_mates) n += m.used;
    w.u8(uint8_t(n));
    for (int i = 0; i < net::kMaxPlayers; ++i)
        if (g_mates[i].used) w.u8(uint8_t(i)).u8(g_mates[i].lead).str(g_mates[i].name);
    const bool has = g_map >= 0 && g_map < int(g_zones.size());
    w.str(has ? g_zones[size_t(g_map)].name : std::string()).f32(has ? g_zones[size_t(g_map)].radius : 0.f).u8(g_game ? 1 : 0);
    w.u8(has ? uint8_t(g_zones[size_t(g_map)].diff) : 0);  // a la fin : un invite en 1.4 l'ignore
    w.u8(C.blackout ? 1 : 0);                              // idem pour la 1.5
    w.u32(has ? g_zones[size_t(g_map)].map : 0);
    S.sendReliable(-1, w.b);
    g_lobbyAt = now();
}

void deletePuppet(Mate& m) {
    removeBlip(m.blip);
    if (m.puppet.valid()) deleteEntity(m.puppet);
    m.puppet = Ped{};
    m.shownWeapon = 0;
    m.hidden = false;
}

// Nouvelle partie : oublier les positions et les horloges de la precedente.
void freshStart() {
    g_hostClock = {};
    g_myLastAt = 0;
    g_nextState = 0;
    for (Mate& m : g_mates) m.clock = {}, m.track.clear(), m.follow.clear(), m.stamp = 0, m.fresh = false, m.dead = false;
}

void clearMates() {
    for (Mate& m : g_mates) {
        deletePuppet(m);
        m = Mate{};
    }
}

Vector3 startOffset() {
    const int s = mySlot();
    if (!inGame() || s == 0) return Vector3{};
    const float a = 1.5708f * float(s);
    return Vector3{2.5f * std::cos(a), 2.5f * std::sin(a), 0.f};
}

bool nearest(Vector3 from, Target* out) {
    bool any = false;
    float best = 1e9f;
    const Ped p = me();
    if (!g_down && exists(p) && !isDead(p)) {
        out->ped = p;
        out->pos = coords(p);
        out->slot = mySlot();
        best = dist(from, out->pos);
        any = true;
    }
    if (!inGame()) return any;
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        Mate& m = g_mates[i];
        if (i == mySlot() || !m.used || !m.fresh || m.dead || !exists(m.puppet)) continue;
        const Vector3 c = coords(m.puppet);
        const float d = dist(from, c);
        if (d < best) best = d, out->ped = m.puppet, out->pos = c, out->slot = i, any = true;
    }
    return any;
}

bool spawnCenter(Vector3* c) {
    std::vector<Vector3> alive;
    const Ped p = me();
    if (!g_down && exists(p) && !isDead(p)) alive.push_back(coords(p));
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        const Mate& m = g_mates[i];
        if (i != mySlot() && m.used && m.fresh && !m.dead && exists(m.puppet)) alive.push_back(coords(m.puppet));
    }
    if (alive.empty()) return false;
    *c = alive[std::uniform_int_distribution<size_t>(0, alive.size() - 1)(g_rng)];
    return true;
}

// ---- lobby ----
void createLobby() {
    if (running() || S.role() != net::Session::Role::Off) return;
    std::string err;
    if (!S.host(uint16_t(C.port), g_nick, uint8_t(g_lead), &err)) {
        status(fmt(T("Impossible de cr\xC3\xA9" "er la partie : %s", "Could not create the lobby: %s"), err.c_str()));
        return;
    }
    clearMates();
    g_game = false;
    const uint32_t lip = net::localIp();
    g_localCode = lip ? net::encodeInvite({lip, uint16_t(C.port), S.token()}) : std::string();
    const uint32_t vip = net::vpnIp();
    g_vpnCode = vip ? net::encodeInvite({vip, uint16_t(C.port), S.token()}) : std::string();
    if (vip) logf("coop : adresse Radmin VPN %s", net::ipText(vip).c_str());
    g_code.clear();
    g_upnpSeen = false;
    g_upnp.start(uint16_t(C.port));
    if (g_map >= int(g_zones.size())) g_map = 0;
    sendLobby();
    status(T("Partie cr\xC3\xA9\xC3\xA9" "e. Ouverture du port sur ta box (UPnP)\xE2\x80\xA6", "Lobby created. Opening the port on your router (UPnP)\xE2\x80\xA6"));
}

void joinLobby(const std::string& code) {
    if (running()) return;
    net::Invite inv;
    if (!net::decodeInvite(code, &inv)) {
        status(T("Code invalide. Exemple : K7F2-9QXA-M3TD-04RB", "Invalid code. Example: K7F2-9QXA-M3TD-04RB"));
        play(S_DENY);
        return;
    }
    std::string err;
    if (!S.join(inv, g_nick, uint8_t(g_lead), &err)) {
        status(fmt(T("Connexion impossible : %s", "Could not connect: %s"), err.c_str()));
        return;
    }
    clearMates();
    g_game = false;
    boxw::joined();
    status(fmt(T("Connexion \xC3\xA0 %s\xE2\x80\xA6", "Connecting to %s\xE2\x80\xA6"), net::ipText(inv.ip).c_str()));
}

void leaveLobby() {
    if (running()) stopMode("quitte le lobby");
    const bool wasHost = isHost();
    S.close();
    endGame();
    clearMates();
    g_code.clear();
    g_localCode.clear();
    g_vpnCode.clear();
    if (wasHost && g_upnp.state == net::Upnp::State::Open) g_upnp.stop();  // referme le port sur la box
    status(T("Tu as quitt\xC3\xA9 le lobby.", "You left the lobby."));
}

void setMap(int i) {
    if (i < 0 || i >= int(g_zones.size())) return;
    g_map = i;
    sendLobby();
}

void startGame() {
    if (running() || g_zones.empty()) return;
    if (g_map < 0 || g_map >= int(g_zones.size())) g_map = 0;
    if (isGuest()) return;
    if (!theatre::prepare(g_zones[size_t(g_map)])) return noMap();  // avant de prevenir les autres
    if (isHost()) {
        const Zone& z = g_zones[size_t(g_map)];
        net::Writer w;
        w.u8(M_START).str(z.name).f32(z.pos.x).f32(z.pos.y).f32(z.pos.z).f32(z.heading).f32(z.radius).u8(uint8_t(z.diff)).u8(C.blackout ? 1 : 0).u32(z.map);
        S.sendReliable(-1, w.b);
        S.acceptJoins = false;
        S.refuseText = "game in progress";
        g_game = true;
        g_cash = 0;
        g_allDownSince = 0;
        freshStart();
        sendLobby();
        logf("coop : partie lancee pour %d joueurs, zone %s", S.count(), z.name.c_str());
    }
    g_blackout = C.blackout;
    startMode(g_map);
}

void toggleBlackout() {
    if (isGuest() || running()) return;
    C.blackout = !C.blackout;
    saveBlackout();
    sendLobby();
}

void sendInfo() {
    if (isHost()) {
        sendLobby();
    } else if (isGuest() && S.connected()) {
        net::Writer w;
        w.u8(M_INFO).u8(uint8_t(g_lead)).str(g_nick);
        S.sendReliable(0, w.b);
    }
}

void endGame() {
    const bool was = g_game;
    g_game = false;
    g_down = false;
    g_reviveDue = g_reviveHere = false;
    g_pending.clear();
    g_deadEarly.clear();
    freshStart();
    for (Mate& m : g_mates) {
        deletePuppet(m);
        m.fresh = false;
        m.dead = false;
    }
    if (isHost()) {
        S.acceptJoins = true;
        if (was) sendLobby();
    }
}

void sendStop(bool over) {
    net::Writer w;
    w.u8(M_STOP).u8(over ? 1 : 0);
    S.sendReliable(-1, w.b);
}

// ---- manches ----
void phaseChanged() {
    if (!hostGame()) return;
    if (g_phase == Phase::Wave) g_reviveDue = g_down;
    net::Writer w;
    w.u8(M_PHASE).u8(g_phase == Phase::Wave ? 2 : 1).i32(g_round).u8(g_special ? 1 : 0);
    w.u32(uint32_t(g_phaseUntil > now() ? g_phaseUntil - now() : 0)).i32(g_phase == Phase::Intermission ? g_cash : 0);
    g_cash = 0;
    S.sendReliable(-1, w.b);
}

void roundCash(int bonus) {
    g_money += bonus;
    popup(fmt("+%d", bonus), 0x7CE07CFF);
    g_endFxAt = now();
    g_endBonus = bonus;
    play(S_ROUND_END);
    g_cash = bonus;
    if (!g_special) return;  // manche speciale : toujours des munitions max, pour chaque joueur
    if (g_haveDeath) drops::spawn(B_AMMO, g_lastDeath);
    else useBonus(B_AMMO);
}

void applyPhase(const std::vector<uint8_t>& msg) {
    net::Reader r(msg);
    r.u8();
    const int phase = r.u8(), round = r.i32();
    r.u8();
    const uint32_t left = r.u32();
    const int cash = r.i32();
    if (r.bad || !running()) return;
    if (phase == 2) {
        deleteAllZombies();  // les corps de la manche precedente
        g_deadEarly.clear();
        startRound(round);
        g_reviveDue = g_down;
    } else {
        if (cash > 0) roundCash(cash);
        g_phase = Phase::Intermission;
        g_phaseUntil = now() + left;
    }
}

bool waveWaiting() {
    for (const auto& m : g_pending)
        if (m.size() > 1 && m[1] == 2) return true;
    return false;
}

void prepared() {
    std::vector<std::vector<uint8_t>> p;
    p.swap(g_pending);
    if (p.empty()) g_phaseUntil = now() + 15000;
    for (const auto& m : p) applyPhase(m);
}

// ---- zombies ----
Zombie* byZid(uint16_t zid) {
    for (Zombie& z : g_z)
        if (z.zid == zid) return &z;
    return nullptr;
}

void zombieSpawned(const Zombie& z, uint64_t key) {
    const Vector3 c = coords(z.ped);
    net::Writer w;
    w.u8(M_ZSPAWN).u16(z.zid).u64(key).u8(uint8_t(int8_t(z.species))).u8(z.runner ? 1 : 0);
    w.f32(c.x).f32(c.y).f32(c.z).f32(vh::invoke<float>(id::GET_ENTITY_HEADING, z.ped));
    S.sendReliable(-1, w.b);
}

void zombieKilled(const Zombie& z, int killer, int reward, bool head, bool nuke) {
    net::Writer w;
    w.u8(M_ZDEAD).u16(z.zid).u8(uint8_t(killer)).i32(reward).u8(head ? 1 : 0).u8(nuke ? 1 : 0);
    S.sendReliable(-1, w.b);
}

void zombieGone(const Zombie& z) {
    net::Writer w;
    w.u8(M_ZGONE).u16(z.zid);
    S.sendReliable(-1, w.b);
}

void sendHit(const Zombie& z, float units, bool head) {
    net::Writer w;
    w.u8(M_HIT).u16(z.zid).f32(units).u8(head ? 1 : 0).u8(bonusOn(B_DOUBLE) ? 1 : 0);
    S.sendReliable(0, w.b);
}

void sendNuke() {
    net::Writer w;
    w.u8(M_NUKE);
    S.sendReliable(0, w.b);
}

// Invite : creer la copie d'un zombie de l'hote (fibre de travail, la creation attend le jeu).
void spawnCopy(uint16_t zid, uint64_t key, int species, bool runner, Vector3 pos, float heading) {
    if (species >= int(std::size(g_species))) return;
    if (species < 0) key = copyModel(key, zid);
    else if (const int sp = usableSpecies(species); sp >= 0) key = g_species[sp].key;  // ce joueur n'a peut-etre pas notre chien
    post([=] {
        if (!guestGame() || g_phase != Phase::Wave) return;
        if (std::find(g_deadEarly.begin(), g_deadEarly.end(), zid) != g_deadEarly.end()) return;
        if (!vh::invoke<bool>(id::HAS_MODEL_LOADED, key)) loadModel(key, 3000);
        Zombie z;
        z.species = species;
        z.runner = runner;
        z.zid = zid;
        z.copy = true;
        std::string why;
        g_spawnBusy = true;
        bool made = vspawn::ped(key, pos, heading, &z.ped, &why);
        if (!made) made = spawnPed(key, pos, heading, &z.ped) && z.ped.valid();
        g_spawnBusy = false;
        if (!made || !exists(z.ped)) {
            logf("coop : copie du zombie %u pas creee (%s)", zid, why.c_str());
            return;
        }
        if (!guestGame() || g_phase != Phase::Wave) {
            deleteEntity(z.ped);
            return;
        }
        const Ped& p = z.ped;
        ally::join(p);
        ally::against(me());
        vh::invoke<void>(id::SET_ENTITY_VISIBLE, p, zanim::bury(z) ? FALSE : TRUE);
        vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, p, TRUE, TRUE);
        vh::invoke<void>(id::SET_ENTITY_MAX_HEALTH, p, kBuf);
        setHealth(p, kBuf);
        z.lastHp = health(p);
        antiKnockdown(p);
        vh::invoke<void>(id::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, p, TRUE);
        vh::invoke<void>(id::SET_PED_KEEP_TASK, p, TRUE);
        vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 7, TRUE);
        vh::invoke<void>(id::SET_PED_COMBAT_ATTRIBUTES, p, 43, TRUE);
        vh::invoke<void>(id::SET_PED_FLEE_ATTRIBUTES, p, 0, FALSE);
        z.blip = addZombieBlip(p);
        z.born = z.lastNear = now();
        z.nextVoice = z.born + uint64_t(frand(300.f, 2500.f));
        if (Zombie* old = byZid(zid)) {  // deja la (message en double) : garder une seule copie
            deleteEntity(z.ped);
            (void)old;
            return;
        }
        g_z.push_back(z);
    });
}

void killCopy(uint16_t zid, int killer, int reward, bool head, bool nuke) {
    if (killer == mySlot()) {
        ++g_kills;
        g_money += reward;
        popup(fmt("+%d", reward), head ? 0xFFD54AFF : 0xF2E6B0FF);
    }
    Zombie* z = byZid(zid);
    if (z && exists(z->ped)) {
        g_lastDeath = coords(z->ped), g_haveDeath = true;
        if (killer == mySlot() && !nuke && playing()) maybeDropBonus(g_lastDeath);
    }
    if (!z) {
        g_deadEarly.push_back(zid);
        return;
    }
    if (z->diedAt && z->dead) return;  // deja a terre (tue par le jeu ici)
    removeBlip(z->blip);
    z->dead = true;
    z->diedAt = now();
    if (exists(z->ped) && z->species >= 0) {
        hounds::burst(*z);
    } else if (exists(z->ped)) {
        if (nuke) vh::invoke<void>(id::START_ENTITY_FIRE, z->ped, 1.f, 0, 0), z->burnAt = now();
        finishOff(z->ped);
    }
}

void hostHit(int slot, uint16_t zid, float units, bool head, bool dbl) {
    int idx = 0;
    for (Zombie& z : g_z) {
        ++idx;
        if (z.zid != zid || z.copy) continue;
        if (z.dead || !exists(z.ped)) return;
        z.hp -= units;
        ++z.hits;
        z.lastHit = now();
        if (z.hp <= 0.001f) killEnemy(z, head ? "tete" : "corps", true, idx, slot, dbl);
        return;
    }
}

void hostNuke(int slot) {
    if (!playing()) return;
    const uint64_t t = now();
    int n = 0;
    for (Zombie& z : g_z) {
        if (z.dead || !exists(z.ped) || z.burnAt) continue;
        if (z.species < 0) vh::invoke<void>(id::START_ENTITY_FIRE, z.ped, 1.f, 0, 0);
        z.burnAt = t + uint64_t(frand(350.f, 2900.f));
        z.burnBy = slot;
        ++n;
    }
    g_nukeUntil = t + 4500;
    play(S_B_NUKE);
    notify(fmt(T("%s a lanc\xC3\xA9 une nuke !", "%s used a nuke!"), nameOf(slot).c_str()));
    logf("coop : nuke de %s, %d ennemis en feu", nameOf(slot).c_str(), n);
}

// ---- mouvement des corps (sync.h) ----
struct Stats {  // pour ZombieMode.log : de quoi juger la synchro apres une partie
    int frames = 0, snaps = 0, slides = 0, orders = 0;
    float sum = 0.f, worst = 0.f;
    uint64_t at = 0;
} g_stats;

sync::V3 sv(const Vector3& v) { return {v.x, v.y, v.z}; }
Vector3 gv(const sync::V3& v) { return Vector3{v.x, v.y, v.z}; }
uint32_t stampNow() { return uint32_t(uint64_t(nowMs())); }

// Un corps suit ses positions recues : il marche vers la position a montrer, avec les animations du jeu.
void follow(const Ped& p, sync::Track& track, sync::Follow& f, uint32_t delay, float baseRate) {
    const uint32_t t = stampNow();
    sync::Pose want;
    if (!track.sample(t, delay, &want)) return;
    const Vector3 cur = coords(p);
    const sync::Order o = f.step(want, sv(cur), vh::invoke<float>(id::GET_ENTITY_HEADING, p), t);
    const float off = sync::len(want.pos - sv(cur));
    ++g_stats.frames, g_stats.sum += off, g_stats.worst = std::max(g_stats.worst, off);
    g_stats.snaps += o.snap, g_stats.slides += o.slide, g_stats.orders += o.go;
    if (o.snap) {
        vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, p, gv(o.pos), FALSE, FALSE, FALSE, -1.f);
        vh::invoke<void>(id::SET_ENTITY_HEADING, p, o.heading);
        vh::invoke<void>(id::SET_ENTITY_VELOCITY, p, gv(o.vel));
        return;
    }
    if (o.slide) vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, p, gv(o.pos), TRUE, TRUE, FALSE, -1.f);
    if (o.push) vh::invoke<void>(id::SET_ENTITY_VELOCITY, p, gv(o.vel));
    if (o.go && sky::on()) sky::walkTo(p, cur, gv(o.goal), o.pace);
    else if (o.go) vh::invoke<void>(id::TASK_GO_TO_COORD_ANY_MEANS, p, gv(o.goal), o.pace, Entity{}, FALSE, 0u, 0.f);
    if (o.stand) vh::invoke<void>(id::TASK_STAND_STILL, p, 500);
    vh::invoke<void>(id::SET_PED_DESIRED_MOVE_BLEND_RATIO, p, o.gait);
    vh::invoke<void>(id::SET_PED_MOVE_RATE_OVERRIDE, p, baseRate * o.rate);
    vh::invoke<void>(id::SET_PED_DESIRED_HEADING, p, o.face);
    if (o.turn) vh::invoke<void>(id::SET_ENTITY_HEADING, p, o.heading);
}

void logStats(uint64_t t) {
    if (!g_stats.at) g_stats.at = t;
    if (t - g_stats.at < 10000) return;
    if (g_stats.frames) {
        const sync::Clock* c = &g_hostClock;
        if (isHost())
            for (const Mate& m : g_mates)
                if (m.used && m.fresh) c = &m.clock;
        logf("coop synchro : ecart moyen %.2f m, max %.1f m, %d teleportations, %d glissades, %d ordres de marche, %d images ; "
             "retard %u ms, irregularite %.0f ms, un etat toutes les %.0f ms",
             g_stats.sum / float(g_stats.frames), g_stats.worst, g_stats.snaps, g_stats.slides, g_stats.orders, g_stats.frames,
             c->delay(), c->jitter(), c->every());
    }
    g_stats = {};
    g_stats.at = t;
}

void updateCopies() {
    const Ped p = me();
    if (!exists(p)) return;
    const Vector3 c = coords(p);
    const uint64_t t = now();
    const bool alive = !g_down && !isDead(p);
    for (Zombie& z : g_z) {
        if (!z.copy || z.dead || !exists(z.ped) || z.frozen) continue;
        const Vector3 zp = coords(z.ped);
        const float d = dist(zp, c);
        // Au corps a corps, la copie se bat elle-meme ; deux distances, pour ne pas changer d'avis a chaque image.
        const bool lost = !z.track.empty() && sync::len(z.track.newest().pos - sv(zp)) > 6.f;
        const bool attack = alive && z.target == mySlot() && d < (z.engaged ? 6.f : 3.5f) && !lost && gameCombat(z.species);
        if (attack) {  // l'hote dit qu'il nous vise et il est la : la copie attaque elle-meme
            if (!z.engaged || t >= z.nextTask) {
                vh::invoke<void>(id::TASK_COMBAT_PED, z.ped, p, 0u, 0, 0, 0);
                z.engaged = true;
                z.nextTask = t + 2500;
            }
        } else if (!z.hitAt && !z.rise) {  // sinon il joue son attaque ou sort du sol (zanims.h)
            if (z.engaged) {
                vh::invoke<void>(id::CLEAR_PED_TASKS_IMMEDIATELY, z.ped, FALSE, FALSE);
                z.engaged = false;
                z.follow.clear();
            }
            follow(z.ped, z.track, z.follow, g_hostClock.delay(), z.species >= 0 ? g_species[z.species].speed : 1.f);
        }
        if (z.species >= 0 && alive && d < kBiteRange && t >= z.nextBite) {
            const int dmg = biteDamage(z.species, maxHealth(p));
            vh::invoke<void>(id::APPLY_DAMAGE_TO_PED, p, dmg, 0, z.ped, FALSE, 0u);
            z.nextBite = t + 1100;
        }
        if (z.species < 0 && t >= z.nextVoice && d < kHear && !g_zVoices.empty()) {
            if (spatialVoices() < 10) {
                const bool yell = d < 4.f && !g_zYells.empty() && frand(0.f, 1.f) < 0.35f;
                const std::vector<Clip>& pool = yell ? g_zYells : g_zVoices;
                const Clip& clip = pool[std::uniform_int_distribution<size_t>(0, pool.size() - 1)(g_rng)];
                startVoice(clip, float(C.zombieVolume) / 100.f, true, z.ped, zp);
                z.nextVoice = t + clip.ms + uint64_t(frand(1200.f, 4500.f) * (z.runner ? 0.6f : 1.f));
            } else {
                z.nextVoice = t + 800;
            }
        }
    }
    for (Zombie& z : g_z)  // les corps restent 6 s
        if (z.copy && z.dead && z.diedAt && t - z.diedAt > 6000) {
            deleteEntity(z.ped);
            z.diedAt = 0;
        }
    g_z.erase(std::remove_if(g_z.begin(), g_z.end(), [](const Zombie& z) { return z.dead && z.diedAt == 0; }), g_z.end());
}

// ---- marionnettes des autres joueurs ----
int addMateBlip(const Ped& p) {
    static int styleIdx = -1;
    static const char* kStyles[] = {"blip_style_friendly", "blip_style_partner", "blip_style_player", "blip_style_contact",
                                    "blip_style_objective"};
    for (int i = styleIdx >= 0 ? styleIdx : 0; i < int(std::size(kStyles)); ++i) {
        int b = vh::invoke<int>(id::BLIP_ADD_FOR_COORDS, joaat(kStyles[i]), coords(p));
        if (b == 0 || b == -1) {
            if (styleIdx >= 0) break;
            continue;
        }
        const int got = vh::invoke<int>(id::BLIP_SET_ATTACHED, b, p, int(0x48C76438u), 0, TRUE);
        if (got != 0 && got != -1) b = got;
        if (styleIdx != i) logf("coop : point des equipiers avec %s", kStyles[i]);
        styleIdx = i;
        return b;
    }
    return 0;
}

void spawnPuppet(int slot) {
    Mate& m = g_mates[slot];
    m.spawning = true;
    post([slot] {
        Mate& m = g_mates[slot];
        const uint64_t key = kLeadKey[m.lead & 1];
        if (!vh::invoke<bool>(id::HAS_MODEL_LOADED, key)) loadModel(key, 4000);
        Ped p;
        std::string why;
        g_spawnBusy = true;
        bool made = vspawn::ped(key, m.pos, m.heading, &p, &why);
        if (!made) made = spawnPed(key, m.pos, m.heading, &p) && p.valid();
        g_spawnBusy = false;
        m.spawning = false;
        if (!made || !exists(p)) {
            if (++m.fails <= 3) logf("coop : corps de %s pas cree (%s)", m.name.c_str(), why.c_str());
            return;
        }
        if (!inGame() || !m.used) {
            deleteEntity(p);
            return;
        }
        vh::invoke<void>(id::SET_ENTITY_VISIBLE, p, TRUE);
        vh::invoke<void>(id::SET_ENTITY_AS_MISSION_ENTITY, p, TRUE, TRUE);
        vh::invoke<void>(id::SET_ENTITY_INVINCIBLE, p, TRUE);
        vh::invoke<void>(id::SET_ENTITY_CAN_BE_DAMAGED, p, FALSE);
        vh::invoke<void>(id::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, p, TRUE);
        vh::invoke<void>(id::SET_PED_KEEP_TASK, p, TRUE);
        vh::invoke<void>(id::SET_PED_CAN_RAGDOLL, p, FALSE);
        vh::invoke<void>(id::SET_PED_FLEE_ATTRIBUTES, p, 0, FALSE);
        m.puppet = p;
        m.follow.clear();
        m.blip = addMateBlip(p);
        m.shownWeapon = 0;
        logf("coop : corps de %s cree (%s)", m.name.c_str(), m.lead ? "Jason" : "Lucia");
    });
}

void updatePuppets() {
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        Mate& m = g_mates[i];
        if (i == mySlot() || !m.used || !m.fresh) continue;
        if (!m.puppet.valid()) {
            if (!m.spawning && m.fails < 6 && running() && g_phase != Phase::Stopping) spawnPuppet(i);
            continue;
        }
        if (!exists(m.puppet)) {  // efface par le jeu : on le refera
            removeBlip(m.blip);
            m.puppet = Ped{};
            continue;
        }
        if (m.dead != m.hidden) {  // mort : il disparait jusqu'a son retour
            m.hidden = m.dead;
            vh::invoke<void>(id::SET_ENTITY_VISIBLE, m.puppet, m.dead ? FALSE : TRUE);
            vh::invoke<void>(id::SET_ENTITY_COLLISION, m.puppet, m.dead ? FALSE : TRUE, FALSE, FALSE);
            vh::invoke<void>(id::SET_ENTITY_COORDS_NO_OFFSET, m.puppet, m.pos, FALSE, FALSE, FALSE, -1.f);
            m.follow.clear();
        }
        if (m.dead) vh::invoke<void>(id::SET_ENTITY_VELOCITY, m.puppet, Vector3{});  // cache, sans collision : ne pas tomber
        else follow(m.puppet, m.track, m.follow, m.clock.delay(), 1.f);
        if (m.weapon && m.weapon != m.shownWeapon && !m.dead) {
            m.shownWeapon = m.weapon;
            const Ped p = m.puppet;
            const uint32_t w = m.weapon;
            post([p, w] {
                if (exists(p)) giveWeapon(p, w, true);
            });
        }
    }
}

// ---- etats (30 par seconde) ----
// Chaque joueur date ses positions avec sa propre horloge ; l'hote relaie celles des invites avec leur date d'origine.
void writePlayer(net::Writer& w, int slot, uint32_t stamp, Vector3 pos, Vector3 vel, float head, int hp, bool dead, uint32_t weapon) {
    w.u8(uint8_t(slot)).u32(stamp).f32(pos.x).f32(pos.y).f32(pos.z);
    for (float v : {vel.x, vel.y, vel.z}) w.u16(uint16_t(sync::packVel(v)));
    w.u16(sync::packAngle(head)).u8(uint8_t(hp)).u8(dead ? 1 : 0).u32(weapon);
}

void sendStates() {
    const Ped p = me();
    if (!exists(p)) return;
    const double t = nowMs();
    const uint32_t stamp = stampNow();
    const Vector3 c = coords(p);
    if (g_myLastAt > 0 && t > g_myLastAt) {
        const float dt = float(t - g_myLastAt) / 1000.f;
        g_myVel = Vector3{(c.x - g_myLast.x) / dt, (c.y - g_myLast.y) / dt, (c.z - g_myLast.z) / dt};
        if (dist(c, g_myLast) > 20.f * dt + 2.f) g_myVel = Vector3{};  // teleporte, pas couru
    }
    g_myLast = c;
    g_myLastAt = t;
    const float h = vh::invoke<float>(id::GET_ENTITY_HEADING, p);
    const int hp = std::clamp(health(p) * 100 / std::max(1, maxHealth(p)), 0, 100);
    const bool dead = g_down || isDead(p);
    alignas(16) uint64_t cur[2] = {};
    const uint32_t weapon = vh::invoke<bool>(id::GET_CURRENT_PED_WEAPON, p, reinterpret_cast<uint64_t>(cur), 0, FALSE) ? uint32_t(cur[0]) : 0;
    net::Writer w;
    if (isGuest()) {
        w.u8(S_PLAYER);
        writePlayer(w, mySlot(), stamp, c, g_myVel, h, hp, dead, weapon);
        S.sendState(0, w.b);
        return;
    }
    w.u8(S_WORLD).u16(uint16_t(std::max(0, g_toSpawn + aliveCount())));
    int n = 1;
    for (int i = 1; i < net::kMaxPlayers; ++i) n += g_mates[i].used && g_mates[i].fresh;
    w.u8(uint8_t(n));
    writePlayer(w, 0, stamp, c, g_myVel, h, hp, dead, weapon);
    for (int i = 1; i < net::kMaxPlayers; ++i) {
        const Mate& m = g_mates[i];
        if (m.used && m.fresh) writePlayer(w, i, m.stamp, m.pos, m.vel, m.heading, m.hp, m.dead, m.weapon);
    }
    // Zombies : 13 octets chacun, positions autour de l'hote (joueur 0)
    const size_t countAt = w.b.size();
    w.u8(0);
    int nz = 0;
    for (Zombie& z : g_z) {
        if (z.dead || z.copy || !exists(z.ped) || nz >= 40) continue;
        const Vector3 zp = coords(z.ped);
        if (z.lastPosAt > 0 && t > z.lastPosAt) {
            const float dt = float(t - z.lastPosAt) / 1000.f;
            z.netVel = Vector3{(zp.x - z.lastPos.x) / dt, (zp.y - z.lastPos.y) / dt, 0.f};
            if (dist(zp, z.lastPos) > 20.f * dt + 2.f) z.netVel = Vector3{};
        }
        z.lastPos = zp;
        z.lastPosAt = t;
        w.u16(z.zid).u16(uint16_t(sync::packPos(zp.x, c.x))).u16(uint16_t(sync::packPos(zp.y, c.y))).u16(uint16_t(sync::packPos(zp.z, c.z)));
        w.u16(sync::packAngle(vh::invoke<float>(id::GET_ENTITY_HEADING, z.ped)));
        w.u8(uint8_t(int8_t(std::clamp(z.netVel.x * 10.f, -127.f, 127.f)))).u8(uint8_t(int8_t(std::clamp(z.netVel.y * 10.f, -127.f, 127.f))));
        w.u8(uint8_t(z.target));
        ++nz;
    }
    w.b[countAt] = uint8_t(nz);
    S.sendState(-1, w.b);
}

// Lit un joueur ; rend sa date et sa position (celles de l'hote servent aux zombies).
bool readPlayer(net::Reader& r, uint32_t* stampOut, Vector3* posOut) {
    const int slot = r.u8();
    const uint32_t stamp = r.u32();
    Vector3 pos, vel;
    pos.x = r.f32(), pos.y = r.f32(), pos.z = r.f32();
    vel.x = sync::unpackVel(int16_t(r.u16())), vel.y = sync::unpackVel(int16_t(r.u16())), vel.z = sync::unpackVel(int16_t(r.u16()));
    const float h = sync::unpackAngle(r.u16());
    const int hp = r.u8();
    const bool dead = r.u8() != 0;
    const uint32_t weapon = r.u32();
    if (r.bad || slot >= net::kMaxPlayers || !sync::finite(sv(pos))) return false;
    if (slot == 0) *stampOut = stamp, *posOut = pos;
    if (slot == mySlot()) return true;
    Mate& m = g_mates[slot];
    if (!m.used) return true;
    if (m.fresh && sync::diff(stamp, m.stamp) <= 0 && sync::diff(stamp, m.stamp) > -5000) return true;  // deja vu, ou en retard
    m.track.push({m.clock.receive(stamp, stampNow()), sv(pos), sv(vel), h});
    m.stamp = stamp;
    m.pos = pos, m.vel = vel, m.heading = h, m.hp = hp, m.dead = dead, m.weapon = weapon, m.fresh = true;
    return true;
}

void onState(int from, const std::vector<uint8_t>& d) {
    net::Reader r(d);
    const uint8_t type = r.u8();
    uint32_t stamp = 0;
    Vector3 origin;
    if (type == S_PLAYER && isHost() && g_game) {
        if (d.size() > 1 && d[1] == from) readPlayer(r, &stamp, &origin);
        return;
    }
    if (type != S_WORLD || !isGuest() || !g_game) return;
    const int left = r.u16();
    const int np = r.u8();
    for (int k = 0; k < np; ++k)
        if (!readPlayer(r, &stamp, &origin)) return;
    const uint32_t at = g_hostClock.receive(stamp, stampNow());
    const int nz = r.u8();
    for (int k = 0; k < nz && !r.bad; ++k) {
        const uint16_t zid = r.u16();
        sync::Pose q;
        q.ms = at;
        q.pos.x = sync::unpackPos(int16_t(r.u16()), origin.x);
        q.pos.y = sync::unpackPos(int16_t(r.u16()), origin.y);
        q.pos.z = sync::unpackPos(int16_t(r.u16()), origin.z);
        q.heading = sync::unpackAngle(r.u16());
        q.vel.x = float(int8_t(r.u8())) / 10.f;
        q.vel.y = float(int8_t(r.u8())) / 10.f;
        const int target = r.u8();
        if (r.bad) break;
        if (Zombie* z = byZid(zid)) z->track.push(q), z->target = target;
    }
    if (g_phase == Phase::Wave) g_toSpawn = std::max(0, left - aliveCount());
}

// ---- messages fiables ----
void onData(int from, const std::vector<uint8_t>& d) {
    if (boxw::onData(from, d) || perks::onData(from, d) || theatre::shopData(from, d)) return;
    net::Reader r(d);
    const uint8_t type = r.u8();
    switch (type) {
    case M_LOBBY: {
        if (!isGuest()) return;
        const int n = r.u8();
        bool seen[net::kMaxPlayers] = {};
        for (int k = 0; k < n && !r.bad; ++k) {
            const int slot = r.u8();
            const uint8_t lead = r.u8();
            std::string name = r.str();
            if (slot >= net::kMaxPlayers) continue;
            seen[slot] = true;
            Mate& m = g_mates[slot];
            if (m.used && m.lead != lead) deletePuppet(m);  // autre personnage : nouveau corps
            m.used = true, m.lead = lead, m.name = name;
        }
        for (int i = 0; i < net::kMaxPlayers; ++i)
            if (!seen[i] && g_mates[i].used) deletePuppet(g_mates[i]), g_mates[i] = Mate{};
        g_mapName = r.str();
        g_mapRadius = r.f32();
        r.u8();
        g_mapDiff = r.u8();
        if (r.bad) g_mapDiff = -1;  // hote en 1.4 : pas de difficulte
        g_mapDark = r.u8() == 1 && !r.bad;  // absent avec un hote en 1.5
        const uint32_t map = r.u32(), had = g_mapHash;
        g_mapHash = r.bad ? 0 : map;
        if (g_mapHash && g_mapHash != had && !running()) {
            theatre::scan();
            if (theatre::find(g_mapHash) < 0) status(needMap(g_mapName));
        }
        return;
    }
    case M_INFO: {
        if (!isHost() || from <= 0) return;
        const uint8_t lead = r.u8();
        const std::string name = r.str();
        if (r.bad) return;
        Mate& m = g_mates[from];
        if (m.lead != lead) deletePuppet(m);
        m.lead = lead;
        if (!name.empty()) m.name = name;
        sendLobby();
        return;
    }
    case M_START: {
        if (!isGuest() || running()) return;
        Zone z;
        z.name = r.str();
        z.pos.x = r.f32(), z.pos.y = r.f32(), z.pos.z = r.f32();
        z.heading = r.f32();
        z.radius = r.f32();
        if (r.bad) return;
        z.diff = r.u8();  // absent (0) avec un hote en 1.4
        g_blackout = r.u8() == 1 && !r.bad;  // absent avec un hote en 1.5
        const uint32_t map = r.u32();
        z.map = r.bad ? 0 : map;
        if (z.map) theatre::scan();
        if (z.map && theatre::find(z.map) < 0) {  // sans la carte on tomberait dans le vide : on quitte le lobby, l'hote joue sans nous
            const std::string text = needMap(z.name);
            notify(text);
            post([text] { leaveLobby(); status(text); });
            return;
        }
        int idx = theatre::find(z.map);  // la zone de l'hote, meme si elle n'est pas dans nos zones.txt (pas enregistree)
        for (size_t i = 0; idx < 0 && i < g_zones.size(); ++i)
            if (!g_zones[i].map && g_zones[i].name == z.name && dist(g_zones[i].pos, z.pos) < 1.f) idx = int(i);
        if (idx < 0) {
            g_zones.push_back(z);
            idx = int(g_zones.size()) - 1;
        }
        g_game = true;
        g_pending.clear();
        g_deadEarly.clear();
        freshStart();
        g_menuOpen = false;
        logf("coop : l'hote lance la partie (zone %s)", z.name.c_str());
        startMode(idx);
        return;
    }
    case M_PHASE:
        if (!guestGame()) return;
        if (g_phase == Phase::Preparing) g_pending.push_back(d);
        else applyPhase(d);
        return;
    case M_ZSPAWN: {
        if (!guestGame()) return;
        const uint16_t zid = r.u16();
        const uint64_t key = r.u64();
        const int species = int8_t(r.u8());
        const bool runner = r.u8() != 0;
        Vector3 pos;
        pos.x = r.f32(), pos.y = r.f32(), pos.z = r.f32();
        const float h = r.f32();
        if (r.bad || g_phase != Phase::Wave) return;
        spawnCopy(zid, key, species, runner, pos, h);
        return;
    }
    case M_ZDEAD: {
        if (!guestGame()) return;
        const uint16_t zid = r.u16();
        const int killer = r.u8();
        const int reward = r.i32();
        const bool head = r.u8() != 0, nuke = r.u8() != 0;
        if (!r.bad) killCopy(zid, killer, reward, head, nuke);
        return;
    }
    case M_ZGONE: {
        if (!guestGame()) return;
        if (Zombie* z = byZid(r.u16())) {
            removeBlip(z->blip);
            deleteEntity(z->ped);
            z->dead = true;
            z->diedAt = 0;
        }
        return;
    }
    case M_HIT: {
        if (!hostGame() || from <= 0) return;
        const uint16_t zid = r.u16();
        const float units = r.f32();
        const bool head = r.u8() != 0, dbl = r.u8() != 0;
        if (!r.bad && units > 0.f && g_phase == Phase::Wave) hostHit(from, zid, units, head, dbl);
        return;
    }
    case M_NUKE:
        if (hostGame() && from > 0) hostNuke(from);
        return;
    case M_STOP: {
        if (!guestGame()) return;
        const bool over = r.u8() != 0;
        if (over) {
            g_overWhy = T("TOUTE L'\xC3\x89QUIPE EST TOMB\xC3\x89" "E", "THE WHOLE TEAM IS DOWN");
            gameOver("");
        } else {
            notify(T("L'h\xC3\xB4te a arr\xC3\xAAt\xC3\xA9 la partie.", "The host stopped the game."));
            stopMode("arrete par l'hote");
        }
        return;
    }
    default: return;
    }
}

void onEvent(net::Event& e, uint64_t t) {
    switch (e.kind) {
    case net::Event::Join: {
        Mate& m = g_mates[e.from];
        deletePuppet(m);
        m = Mate{};
        m.used = true;
        m.name = S.player(e.from).name;
        m.lead = S.player(e.from).lead;
        status(fmt(T("%s a rejoint la partie.", "%s joined the lobby."), m.name.c_str()));
        play(S_SELECT);
        sendLobby();
        break;
    }
    case net::Event::Leave: {
        const std::string n = nameOf(e.from);
        boxw::playerLeft(e.from);  // hote : son tirage se ferme, sans arme ; sa place peut resservir
        deletePuppet(g_mates[e.from]);
        g_mates[e.from] = Mate{};
        status(fmt(T("%s est parti.", "%s left."), n.c_str()));
        play(S_DENY);
        sendLobby();
        break;
    }
    case net::Event::Connected:
        status(T("Connect\xC3\xA9 ! En attente de l'h\xC3\xB4te.", "Connected! Waiting for the host."));
        play(S_SELECT);
        sendInfo();
        break;
    case net::Event::Refused: {
        const std::string why(e.data.begin(), e.data.end());
        clearMates();
        play(S_DENY);
        if (why == "full") status(T("Partie pleine (4/4).", "Lobby full (4/4)."));
        else if (why == "version") status(T("L'h\xC3\xB4te a une autre version du mod.", "The host has another version of the mod."));
        else if (why == "game in progress") status(T("La partie a d\xC3\xA9j\xC3\xA0 commenc\xC3\xA9. R\xC3\xA9" "essaie apr\xC3\xA8s.", "The game already started. Try again after."));
        else status(T("Pas de r\xC3\xA9ponse de l'h\xC3\xB4te. V\xC3\xA9rifie le code ; l'h\xC3\xB4te doit avoir le port ouvert (UPnP ou box).",
                      "No answer from the host. Check the code; the host's port must be open (UPnP or router)."));
        break;
    }
    case net::Event::Lost:
        clearMates();
        if (running() && g_game) {
            notify(T("Connexion perdue avec l'h\xC3\xB4te : partie termin\xC3\xA9" "e.", "Lost the connection to the host: game over."));
            stopMode("hote perdu");
        }
        endGame();
        status(T("Connexion perdue avec l'h\xC3\xB4te.", "Lost the connection to the host."));
        break;
    case net::Event::Data: onData(e.from, e.data); break;
    case net::Event::State: onState(e.from, e.data); break;
    }
}

void update(uint64_t t) {
    // UPnP fini : le code d'invitation pour Internet
    const net::Upnp::State us = g_upnp.state.load();
    if (isHost() && !g_upnpSeen && (us == net::Upnp::State::Open || us == net::Upnp::State::Failed)) {
        g_upnpSeen = true;
        logf("coop UPnP : %s", g_upnp.log.c_str());
        if (us == net::Upnp::State::Open && g_upnp.externalIp && !net::isPrivate(g_upnp.externalIp)) {
            g_code = net::encodeInvite({g_upnp.externalIp, uint16_t(C.port), S.token()});
            status(T("Port ouvert. Donne ton code \xC3\xA0 tes amis.", "Port open. Give your code to your friends."));
        } else if (us == net::Upnp::State::Open) {
            status(T("Ta box est derri\xC3\xA8re une autre box (ou CGNAT) : seul le code r\xC3\xA9seau local marche.",
                     "Your router sits behind another one (or CGNAT): only the local network code works."));
        } else if (!g_vpnCode.empty()) {
            status(T("UPnP d\xC3\xA9sactiv\xC3\xA9 sur ta box : donne le code Radmin VPN \xC3\xA0 tes amis.", "UPnP is off on your router: give your friends the Radmin VPN code."));
        } else {
            status(fmt(T("UPnP indisponible : ouvre le port UDP %d sur ta box, ou jouez en r\xC3\xA9seau local / VPN.",
                         "UPnP unavailable: open UDP port %d on your router, or play over LAN / VPN."), C.port));
        }
    }
    if (S.role() == net::Session::Role::Off) return;
    S.poll(t);
    for (net::Event& e : S.take()) onEvent(e, t);
    if (S.role() == net::Session::Role::Off) return;
    if (isHost() && t - g_lobbyAt > 3000) sendLobby();
    if (const double fine = nowMs(); inGame() && running() && fine >= g_nextState) {
        g_nextState = std::max(g_nextState + kStateEvery, fine - kStateEvery);  // cadence reguliere, quel que soit le nombre d'images
        sendStates();
    }
    if (inGame() && running()) {
        updatePuppets();
        logStats(t);
        // De retour a la manche suivante
        const Ped p = me();
        if (g_down && g_reviveDue && playing() && exists(p) && !isDead(p) && !g_loading) {
            const bool here = g_reviveHere;
            g_down = false;
            g_reviveDue = g_reviveHere = false;
            post([here] {
                if (g_zone < 0 || g_zone >= int(g_zones.size())) return;
                const Zone& z = g_zones[size_t(g_zone)];
                const Vector3 off = startOffset();
                if (here) teleportTo(g_fell, g_fellHeading);
                else teleportTo(Vector3{z.pos.x + off.x, z.pos.y + off.y, z.pos.z}, z.heading);
                const Ped q = me();
                perks::holdHealth(q, true);
            });
            notify(T("De retour dans la partie !", "Back in the fight!"));
        }
        // Hote : perdu quand tout le monde est a terre (2 s, le temps que les etats arrivent)
        if (hostGame() && playing()) {
            bool allDown = g_down || !exists(p) || isDead(p);
            for (int i = 1; i < net::kMaxPlayers && allDown; ++i)
                if (g_mates[i].used && !(g_mates[i].fresh && g_mates[i].dead)) allDown = false;
            if (perks::waiting()) allDown = false;
            if (!allDown) g_allDownSince = 0;
            else if (!g_allDownSince) g_allDownSince = t;
            else if (t - g_allDownSince > 2000) {
                g_allDownSince = 0;
                logf("coop : toute l'equipe est a terre, manche %d", g_round);
                g_overWhy = T("TOUTE L'\xC3\x89QUIPE EST TOMB\xC3\x89" "E", "THE WHOLE TEAM IS DOWN");
                gameOver("");
            }
        }
    }
    S.flush(t);
}

// Equipiers : en haut a droite pendant une partie coop.
void drawTeam() {
    if (!inGame() || !running()) return;
    ui::load();
    using namespace ui;
    float y = 0.03f;
    const float x = 0.97f, w = 0.17f, h = 0.05f;
    for (int i = 0; i < net::kMaxPlayers; ++i) {
        const Mate& m = g_mates[i];
        if (i == mySlot() || !m.used) continue;
        const bool down = m.fresh && m.dead;
        img(PANEL, x - w, y, w, h, 0.8f);
        drawRect(x - 0.003f, y, 0.003f, h, down ? kRed : kSlotCol[i]);
        text(std::to_string(i + 1), x - w + 0.012f, y + 0.009f, 0.03f, withAlpha(kSlotCol[i], down ? 0.4f : 1.f), 1, F_LCOND);
        text(upper(m.name), x - w + 0.026f, y + 0.006f, 0.019f, down ? 0x8A857CFFu : kBone, 0, F_SBCOND, 0.04f, true);
        if (down) {
            const bool blink = (now() / 400) % 2;
            text(T("\xC3\x80 TERRE", "DOWN"), x - w + 0.026f, y + 0.029f, 0.0135f, withAlpha(kRed, blink ? 1.f : 0.45f), 0, F_SBCOND, 0.25f);
        } else {
            // vie en 10 segments
            const float bx = x - w + 0.026f, bw = w - 0.04f, seg = bw / 10.f;
            const int full = int(std::ceil(float(std::clamp(m.hp, 0, 100)) / 10.f));
            for (int s = 0; s < 10; ++s)
                drawRect(bx + seg * float(s), y + 0.034f, seg - 0.0015f, 0.006f,
                         s < full ? (m.hp < 35 ? kRed : 0xE9E2D0E6u) : 0xFFFFFF1Fu);
        }
        y += h + 0.008f;
    }
}

}  // namespace coop

#include "box3d_load.h"
#include "box3d_arms.h"
#include "box3d_ui.h"
#include "box3d_weapon.h"
#include "box3d_fx.h"
#include "box3d_game.h"
#include "punch.h"
#include "perks.h"
#include "drops.h"
#include "skymap.h"
#include "theatre_shop.h"
#include "zanims.h"

// ---------------------------------------------------------------------------------------------------------------
// Vrais modeles des armes de la boite mystere. Le mod est livre avec des armes en blocs (rien du jeu dans la release).
// Au demarrage, si ces images sont encore les blocs, il lance ZombieMode\outils\vrais-modeles.ps1 -Auto en
// arriere-plan : sans fenetre, en priorite basse et sur 2 coeurs, il rend les 12 armes depuis le jeu installe du
// joueur (SixNG + render.js --models). Quand il a fini, une notification le signale et la prochaine ouverture de la
// boite utilise les nouvelles images, sans relancer le jeu. Apres 3 echecs (vrais-modeles-2.etat), il ne reessaie plus ;
// l'ancien vrais-modeles.etat est ignore : de la 1.8.0 a la 2.0.0, une installation neuve echouait toujours ;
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
    const int real3d = box3d::armFiles(g_dir + L"\\ZombieMode\\boite3d"), skins = punch::skinFiles(g_dir + L"\\ZombieMode\\boite3d");
    if (real == kBoxModels && real3d == kBoxModels && skins == punch::kSkins) {
        logf("vrais modeles : les %d armes de la boite sont deja les vraies, en image et en 3D", real);
        return;
    }
    const std::string etat = readAll(tools + L"vrais-modeles-2.etat");
    const size_t d = etat.find_first_of("0123456789");
    const int fails = d == std::string::npos ? 0 : atoi(etat.c_str() + d);
    if (fails >= 3) {
        logf("vrais modeles : %d echecs, plus d'essai automatique (voir ZombieMode\\outils\\vrais-modeles.log ; "
             "supprimer vrais-modeles-2.etat pour reessayer)", fails);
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
    logf("vrais modeles : %d/%d images, %d/%d armes 3D, %d/%d armes ameliorees ; le reste se fait en arriere-plan ("
         "journal : ZombieMode\\outils\\vrais-modeles.log)", real, kBoxModels, real3d, kBoxModels, skins, punch::kSkins);
}

}  // namespace realmodels

void mainFiber() {
    logf("fibre principale demarree (ViceHook %06X, jeu %u)", getHookVersion(), getGameVersion());
    cine::recover();
    blackout::recover();
    punch::recover();
    perks::recover();
    drops::recover();
    sky::recover();
    boxw::recover();  // rechargement en pleine partie : retire la boite restee, rend les modeles
    realmodels::start();  // deja fait par ViceHookOnLoad, sauf avec un ViceHook.dll sans cet appel
    uint64_t nextWanted = 0, nextZombies = 0, nextSweep = 0, nextTraffic = 0;
    bool sweepDue = false;
    while (true) {
        cost::begin();
        refreshBoxWeapons();
        handleKeys();
        const uint64_t t = now();
        coop::update(t);
        if (running()) {
            const Ped p = me();
            holdWorldThisFrame();
            blackout::hold();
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
                if (!coop::g_down) coop::g_fell = coords(p), coop::g_fellHeading = vh::invoke<float>(id::GET_ENTITY_HEADING, p);
                if (perks::secondLife(t)) {
                    // seul avec Quick Revive : perks::frame le ramene des que le jeu le fait reapparaitre
                } else if (coop::inGame()) {  // coop : a terre jusqu'a la prochaine manche ; perdu quand tout le monde l'est
                    if (!coop::g_down) {
                        coop::g_down = true;
                        g_outSince = 0;
                        logf("joueur mort a la manche %d (coop : retour a la prochaine manche)", g_round);
                        notify(T("Tu es mort. Tu reviens \xC3\xA0 la prochaine manche, ou plus t\xC3\xB4t si un co\xC3\xA9quipier te rel\xC3\xA8ve.",
                                 "You died. You come back next round, or sooner if a teammate revives you."));
                    }
                } else {
                    logf("joueur mort a la manche %d", g_round);
                    gameOver("");
                }
            }
            // Limite de la zone : 20 s pour revenir dans le cercle.
            if (playing() && g_zone >= 0 && exists(p) && !isDead(p) && !coop::g_down) {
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
                        g_outSince = 0;
                        if (coop::inGame()) {  // coop : seul ce joueur tombe
                            logf("hors zone depuis 20 s : joueur tue (coop)");
                            setHealth(p, 0);
                        } else {
                            logf("hors zone depuis 20 s : partie perdue");
                            g_overWhy = T("TU AS QUITT\xC3\x89 LA ZONE", "YOU LEFT THE ZONE");
                            gameOver("zone");
                        }
                    }
                } else if (g_outSince) {
                    g_outSince = 0;
                    logf("retour dans la zone");
                }
            }
            updatePause(t);
            boxw::frame(t);
            punch::frame(t);
            perks::frame(t);
            sky::frame(t);
            theatre::shopFrame(t);
            hitch::frame(t);
            if (g_phase == Phase::Wave) trackHits();
            if (playing()) updateBonuses();
            if (running()) temper::guard(t);
            if (!coop::guestGame() && !g_paused && (playing() || g_phase == Phase::Preparing) && !g_loading && !sky::on()) paths::tick(t);
            if (coop::guestGame()) {
                // Invite : l'hote decide des manches et des zombies ; ici les copies suivent ses positions.
                if (g_phase == Phase::Wave) coop::updateCopies();
            } else {
                if (g_phase == Phase::Wave && !g_paused && t >= nextZombies) {
                    nextZombies = t + 250;
                    updateZombies();
                    if (g_toSpawn <= 0 && aliveCount() == 0) {
                        const int bonus = 100 * g_round * (g_special ? 3 : 1);
                        logf("manche %d terminee, prime %d", g_round, bonus);
                        coop::roundCash(bonus);
                        g_phase = Phase::Intermission;
                        g_phaseUntil = t + 12000;
                        if (coop::hostGame()) coop::phaseChanged();
                    }
                }
                if (g_phase == Phase::Intermission && t >= g_phaseUntil) {
                    deleteAllZombies();  // les corps de la manche precedente
                    startRound(g_round ? g_round + 1 : C.startRound);
                }
            }
            zanim::frame(t);
            if (g_phase == Phase::GameOver && t >= g_phaseUntil) stopMode("joueur mort");
        }
        if (g_zonesDirtyAt && t - g_zonesDirtyAt > 700) {
            g_zonesDirtyAt = 0;
            saveZones();
        }
        updateCamera();
        cine::tick(t);
        updateAudio();
        updateZoneBlips();
        drawHud();
        if (cine::on()) blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
        else coop::drawTeam();
        if (g_menuOpen) {
            drawMenu();
            blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
        }
        cost::end(t);
        WAIT(0);
    }
}

void workerFiber() {
    while (true) {
        if (!g_jobs.empty()) {
            std::function<void()> job = std::move(g_jobs.front());
            g_jobs.pop_front();
            job();
        } else if (g_phase == Phase::Wave && !g_paused && !coop::guestGame() && g_toSpawn > 0 && aliveCount() < g_maxAlive && now() >= g_nextSpawn) {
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
        logf("%s charge depuis %ls (%s)", kVersionTag, g_dir.c_str(), vhopt::textFont ? "ViceHook complet" : "ViceHook sans polices, VISE ?");
        loadConfig();
        loadSounds();
        loadZones();
        sky::addZone();
        scriptRegister(module, mainFiber);
        scriptRegister(module, workerFiber);
        keyboardHandlerRegister(onKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (HANDLE process = g_renderProcess.exchange(nullptr)) CloseHandle(process);
        temper::unlock();  // rechargement du mod (Inser) en pleine partie : rendre le profil
        if (blackout::g_on) blackout::clearVars();
        sky::wind::restore();
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
        if (g_log) fclose(g_log);
    }
    return TRUE;
}
