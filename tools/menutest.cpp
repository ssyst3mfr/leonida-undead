// Dessine le menu F4 hors du jeu dans des PNG (code de dessin de ViceHook, natives remplacees par des bouchons) :
//   menutest.exe <dossier de sortie>
// Par defaut avec l'ancien ViceHook du mod (third_party). Avec /DVH_OFFICIAL et /I<sources du ViceHook officiel>, le meme
// menu passe par le code de dessin officiel et par les polices que le mod cree lui-meme : ce que voient les joueurs.
#define VICEHOOK_BUILDING
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#ifdef VH_OFFICIAL
#include <dwmapi.h>
#include <dwrite_1.h>
#include <intrin.h>
#include <shlobj.h>
#include <windowsx.h>
#include <atomic>
#include <array>
#include <bitset>
#include <cctype>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <deque>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <shared_mutex>
#include <sstream>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <memory>
#include <mutex>
#include <thread>
#include <string>
#include <vector>
#ifdef VH_OFFICIAL
#include "src/core.h"
#include "sdk/inc/main.h"
namespace ov {
#include "src/overlay.cpp"
}
#else
#include "../third_party/vicehook/src/core.h"
#include "../third_party/vicehook/sdk/inc/main.h"
namespace ov {
#include "../third_party/vicehook/src/overlay.cpp"
}
#endif
#include "../src/zombie.cpp"

void vhLog(const char*, ...) {}
const std::wstring& vhDir() {
    static std::wstring d = L"build\\stage";
    return d;
}

// Bouchons : pas de jeu ici.
VH_API void scriptRegister(HMODULE, void (*)()) {}
VH_API void scriptUnregister(HMODULE) {}
VH_API void scriptWait(DWORD) {}
#ifndef BOX3D_GAMETEST  // box3dgametest.cpp fournit un faux jeu
VH_API void nativeInit(uint64_t) {}
VH_API void nativePush64(uint64_t) {}
VH_API uint64_t* nativeCall() {
    static uint64_t r[16];
    return r;
}
#endif
VH_API void keyboardHandlerRegister(KeyboardHandler) {}
VH_API void keyboardHandlerUnregister(KeyboardHandler) {}
VH_API void blockGameInput(uint32_t) {}
VH_API BOOL spawnPed(uint64_t, Vector3, float, Ped*) { return FALSE; }
VH_API uint32_t getGameVersion() { return 0; }
VH_API uint32_t getHookVersion() { return 0; }
VH_API void* getGameBase() { return nullptr; }

namespace {
ID2D1Factory* d2d;
IDWriteFactory* dw;
IWICImagingFactory* wic;

bool g_clear = false;  // fond transparent : ecrans de la page GitHub

bool shot(const std::wstring& path, int hud = 0) {
    static const int w = _wgetenv(L"MT_W") ? _wtoi(_wgetenv(L"MT_W")) : 1600, h = w * 9 / 16;
    IWICBitmap* target = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    if (FAILED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &target)) ||
        FAILED(d2d->CreateWicBitmapRenderTarget(target, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                   D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &rt)))
        return false;
    ov::overlayBeginFrame();
    if (!g_clear) {
        drawRect(0, 0, 1, 1, 0x4A6A80FF);                 // le jeu
        drawRect(0.02f, 0.72f, 0.2f, 0.24f, 0x7FA36AFF);  // la minimap
    }
    if (hud == 2) drawHud();
    if (hud) coop::drawTeam();
    else drawMenu();
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    double best = 1e9;
    HRESULT hr = S_OK;
    for (int k = 0; k < 4; ++k) {  // 1re passe : chargement des images ; on garde la meilleure des suivantes
        QueryPerformanceCounter(&t0);
        rt->BeginDraw();
#ifdef VH_OFFICIAL
        ov::paint(rt, dw, wic, ov::g_building, w, h);
#else
        ov::paint(rt, dw, wic, ov::g_building, w, h, nullptr);
#endif
        hr = rt->EndDraw();
        QueryPerformanceCounter(&t1);
        if (k) best = std::min(best, double(t1.QuadPart - t0.QuadPart) * 1000.0 / double(f.QuadPart));
    }
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    const bool ok = SUCCEEDED(hr) && SUCCEEDED(wic->CreateStream(&stream)) &&
                    SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
                    SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                    SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) && SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) &&
                    SUCCEEDED(frame->Initialize(nullptr)) && SUCCEEDED(frame->WriteSource(target, nullptr)) &&
                    SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
    printf("%s %ls (%zu, %.1f ms)\n", ok ? "ok" : "ECHEC", path.c_str(), ov::g_building.size(), best);
    return ok;
}

void mate(int i, const char* name, int lead) {
    coop::g_mates[i].used = true;
    coop::g_mates[i].name = name;
    coop::g_mates[i].lead = uint8_t(lead);
}

int g_bad = 0;
#define CHECK(x) do { if (!(x)) ++g_bad, std::printf("ECHEC ligne %d : %s\n", __LINE__, #x); } while (0)

std::string slurp(const std::wstring& path) {
    std::string all;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return all;
    char b[4096];
    for (size_t n; (n = fread(b, 1, sizeof(b), f)) > 0;) all.append(b, n);
    fclose(f);
    return all;
}
void spit(const std::wstring& path, const std::string& s) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"wb") == 0 && f) fwrite(s.data(), 1, s.size(), f), fclose(f);
}

// zones.txt : lecture de la difficulte, et ajout unique des cartes de la 1.5.0 a un fichier plus ancien.
void zonesTest() {
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const std::wstring before = g_dir, dir = std::wstring(tmp) + L"undead-zones-test", file = dir + L"\\ZombieMode\\zones.txt";
    CreateDirectoryW(dir.c_str(), nullptr);
    CreateDirectoryW((dir + L"\\ZombieMode").c_str(), nullptr);
    const std::string shipped = slurp(L"dist\\zones.txt");  // lance depuis le dossier du projet
    CHECK(!shipped.empty());
    g_dir = dir;
    spit(file, shipped);
    loadZones();
    const std::vector<Zone> want = g_zones;
    CHECK(want.size() == 4 && slurp(file) == shipped);
    CHECK(want.size() == 4 && want[0].diff == 0 && want[1].diff == 0 && want[2].diff == 0 && want[3].diff == 1);
    CHECK(want.size() == 4 && want[3].name == "Zoo" && want[3].radius == 200.f && std::fabs(want[3].heading - 3.4f) < 1e-4f);
    g_en = true;
    CHECK(want.size() == 4 && zoneName(want[2].name) == "Port Area" && zoneName(want[3].name) == "Zoo");
    g_en = false;
    CHECK(want.size() == 4 && zoneName(want[2].name) == "Zone Portuaire" && zoneName(want[3].name) == "Zoo");
    g_en = true;
    auto same = [&] {
        if (g_zones.size() != want.size()) return false;
        for (size_t i = 0; i < want.size(); ++i)
            if (g_zones[i].name != want[i].name || dist(g_zones[i].pos, want[i].pos) > 0.01f || g_zones[i].radius != want[i].radius ||
                g_zones[i].diff != want[i].diff)
                return false;
        return true;
    };
    const std::string old = "# mes zones\r\nPrison | -2796.49, -2839.25, 12.11, 1.6 | 150\r\nJunkyard | -8043.38, 4269.49, 28.12, 4.1 | 275";
    spit(file, old);
    loadZones();
    CHECK(same() && slurp(file).rfind(old, 0) == 0);  // rien d'efface
    loadZones();
    CHECK(same());  // pas ajoutees deux fois
    saveZones();
    loadZones();
    CHECK(same());
    DeleteFileW(file.c_str());
    RemoveDirectoryW((dir + L"\\ZombieMode").c_str());
    RemoveDirectoryW(dir.c_str());
    g_dir = before;
    g_zones.clear();
    std::puts(g_bad ? "zones : DES TESTS ONT ECHOUE" : "zones : TOUT EST BON");
}

// Ecrans de la page GitHub (MT_PAGE=1), en anglais et en francais, avec les cartes livrees et un fond transparent en jeu :
// tools/make_readme_images.py les pose sur ses decors.
void pageShots(const std::wstring& out) {
    g_clear = true;
    C.damageNumbers = true;
    C.blackout = false;
    dmg::g_nums.clear();
    g_loading = false;
    g_zones = {{"Prison", {}, 0.f, 150.f, 0}, {"Junkyard", {}, 0.f, 275.f, 0}, {"Port Area / Zone Portuaire", {}, 0.f, 200.f, 0}, {"Zoo", {}, 0.f, 200.f, 1}};
    coop::S.host(27499, g_nick, 0, nullptr);
    coop::g_game = false;
    mate(0, "Ghost", 0);
    mate(1, "Kevin_Leonida", 1);
    mate(2, "Lisa", 0);
    coop::g_mates[2].dead = false;
    auto num = [](float x, float y, int v, bool gold, bool kill, int age, float lift) {
        dmg::Num n{};
        n.at.x = x, n.at.y = y, n.value = v, n.gold = gold, n.kill = kill, n.t = now() - age, n.lift = n.shown = lift;
        dmg::g_nums.push_back(n);
    };
    for (int fr = 0; fr < 2; ++fr) {
        const std::wstring end = fr ? L"-fr.png" : L".png";
        g_en = !fr;
        g_phase = Phase::Off;
        g_zone = -1;
        g_menuOpen = true;
        coop::g_game = false;
        coop::g_mates[1].fresh = coop::g_mates[2].fresh = false;  // « pret » dans le lobby
        coop::setMap(0);
        coop::status(fr ? "Lisa a rejoint le lobby." : "Lisa joined the lobby.");
        go(P_MAIN);
        shot(out + L"\\page-lobby" + end);
        go(P_MAP);
        g_sel = 3;
        shot(out + L"\\page-maps" + end);
        g_phase = Phase::Wave;
        g_zone = 0;
        g_round = 7;
        g_money = 4350;
        coop::g_statusAt = 0;
        go(P_SHOP);
        shot(out + L"\\page-shop" + end);
        g_menuOpen = false;
        coop::g_game = true;
        coop::g_mates[1].fresh = true, coop::g_mates[1].hp = 72;
        coop::g_mates[2].fresh = true, coop::g_mates[2].hp = 100;
        g_toSpawn = 9;
        g_msgAt = 0;
        g_bonusLeft[B_INSTA] = 0;
        g_bonusLeft[B_DOUBLE] = 42000;
        for (int k = 0; k < 40; ++k) drawHud();  // le compteur d'argent rattrape la valeur
        for (int blackout = 0; blackout < 2; ++blackout) {
            dmg::g_nums.clear();
            num(0.536f, 0.560f, 117, true, true, 230, 0.f);  // tete en manche 7 : headValue(7) x 30
            num(0.700f, 0.590f, 30, false, false, 250, 0.038f);
            num(0.700f, 0.590f, 30, false, false, 200, 0.f);
            shot(out + (blackout ? L"\\page-hud-dark" : L"\\page-hud") + end, 2);
        }
        dmg::g_nums.clear();
        coop::g_mates[1].dead = coop::g_mates[2].dead = true;
        g_phase = Phase::GameOver;
        g_round = 23;
        g_kills = 1284;
        g_money = 6420;
        g_overAt = now() - 6000;
        g_overWhy = fr ? "TOUTE L'\xC3\x89QUIPE EST TOMB\xC3\x89" "E" : "THE WHOLE TEAM IS DOWN";
        shot(out + L"\\page-game-over" + end, 2);
        coop::g_mates[1].dead = coop::g_mates[2].dead = false;
    }
    coop::S.close();
}
// Langues dans des fichiers (lang.h) : lecture, repli en anglais, choix dans le menu, relecture pendant le jeu
void langTest() {
    g_bad = 0;
    const std::wstring before = g_dir;
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const std::wstring dir = std::wstring(tmp) + L"undead_langtest_" + std::to_wstring(GetCurrentProcessId()), folder = dir + L"\\ZombieMode\\lang";
    CreateDirectoryW(dir.c_str(), nullptr), CreateDirectoryW((dir + L"\\ZombieMode").c_str(), nullptr), CreateDirectoryW(folder.c_str(), nullptr);
    g_dir = dir;
    const auto put = [&](const wchar_t* name, const std::string& s, DWORD day) {
        spit(folder + name, s);
        const HANDLE h = CreateFileW((folder + name).c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        const FILETIME ft{0, 31000000u + day * 201u};
        SetFileTime(h, nullptr, nullptr, &ft), CloseHandle(h);
    };
    nextLanguage(1);
    CHECK(!g_en && languageName() == "Fran\xC3\xA7" "ais");  // sans fichier : comme avant
    nextLanguage(1);
    CHECK(g_en && languageId() == "en");
    put(L"\\es.txt", "\xEF\xBB\xBF# essai\r\n@name = Espa\xC3\xB1ol\r\nSHOP = TIENDA\r\n  (ammo)=(munici\xC3\xB3n)\r\nROUND %d = RONDA %s\r\nPlayer %d = Jugador\r\nBACK =\r\nZoo = Zool\xC3\xB3gico\r\n"
                       "Upgrade %s for %s = Mejorar %s por %s, 100%\r\nAdrenaline (speed +15%) = Adrenalina (+15%)", 1);
    put(L"\\_english.txt", "SHOP = NON", 1), put(L"\\README.txt", "SHOP = NON", 1);
    useLanguage("ES");
    CHECK(languageName() == "Espa\xC3\xB1ol" && g_en);
    CHECK(std::string(T("BOUTIQUE", "SHOP")) == "TIENDA");
    CHECK(std::string(T(" (munitions)", " (ammo)")) == " (munici\xC3\xB3n)");  // l'espace du debut revient
    CHECK(std::string(T("MANCHE %d", "ROUND %d")) == "ROUND %d");              // %s a la place de %d : refuse
    CHECK(std::string(T("Joueur %d", "Player %d")) == "Player %d");            // %d oublie : refuse
    CHECK(std::string(T("x", "Upgrade %s for %s")) == "Upgrade %s for %s");    // un % en trop : refuse
    CHECK(std::string(T("x", "Adrenaline (speed +15%)")) == "Adrenalina (+15%)");
    CHECK(std::string(T("RETOUR", "BACK")) == "BACK");                         // vide : anglais
    CHECK(zoneName("Zoo") == "Zool\xC3\xB3gico" && zoneName("Port Area / Zone Portuaire") == "Port Area" && zoneName("Ma carte") == "Ma carte");
    CHECK(ui::upper("munici\xC3\xB3n") == "MUNICI\xC3\x93N" && ui::upper("\xD0\xB6") == "\xD0\x96");
    const char* old = T("BOUTIQUE", "SHOP");
    put(L"\\es.txt", "SHOP = COMERCIO", 2);
    refreshLanguage();
    CHECK(std::string(T("BOUTIQUE", "SHOP")) == "COMERCIO" && std::string(old) == "TIENDA");  // relu, l'ancien texte reste lisible
    CHECK(languageName() == "es");
    DeleteFileW((folder + L"\\es.txt").c_str()), refreshLanguage();
    CHECK(std::string(T("BOUTIQUE", "SHOP")) == "COMERCIO");
    put(L"\\es.txt", "SHOP = Espa\xF1" "a", 3), refreshLanguage();  // enregistre en ANSI
    CHECK(GetACP() != 1252 || std::string(T("BOUTIQUE", "SHOP")) == "Espa\xC3\xB1" "a");
    nextLanguage(1);
    CHECK(g_en && !lang::g_pack);
    nextLanguage(-1);
    CHECK(languageId() == "es");
    wchar_t w[32] = {};
    GetPrivateProfileStringW(L"game", L"language", L"", w, 32, (dir + L"\\ZombieMode.ini").c_str());
    CHECK(std::wstring(w) == L"es");
    useLanguage("de");
    CHECK(g_en && !lang::g_pack && std::string(T("BOUTIQUE", "SHOP")) == "SHOP");  // pas de fichier : anglais
    useLanguage("francais");
    CHECK(!g_en);
    useLanguage("en");
    for (const wchar_t* n : {L"\\es.txt", L"\\_english.txt", L"\\README.txt"}) DeleteFileW((folder + n).c_str());
    DeleteFileW((dir + L"\\ZombieMode.ini").c_str()), RemoveDirectoryW(folder.c_str()), RemoveDirectoryW((dir + L"\\ZombieMode").c_str()), RemoveDirectoryW(dir.c_str());
    g_dir = before;
    std::puts(g_bad ? "langues : DES TESTS ONT ECHOUE" : "langues : TOUT EST BON");
}
// Le portugais livre, dans toutes les pages (MT_LANG=pt-BR) : les textes tiennent-ils ?
void langShots(const std::wstring& out, const std::string& id) {
    for (const lang::File& f : lang::files(L"dist\\lang"))
        if (lang::same(f.id, id)) lang::g_pack = lang::read(f, nullptr);
    if (!lang::g_pack) { std::puts("langue absente"); return; }
    g_en = true;
    g_zones = {{"Prison", {}, 0.f, 150.f, 0}, {"Junkyard", {}, 0.f, 275.f, 0}, {"Port Area / Zone Portuaire", {}, 0.f, 200.f, 0}, {"Zoo", {}, 0.f, 200.f, 1}, {"Backrooms", {}, 0.f, 115.f, 2, 5678, true}};
    g_menuOpen = true;
    const std::pair<int, const wchar_t*> pages[] = {{P_MAIN, L"main"}, {P_SETTINGS, L"settings"}, {P_MAP, L"map"}, {P_LOBBY, L"lobby"}, {P_SHOP, L"shop"}};
    for (const auto& p : pages) go(decltype(g_page)(p.first)), g_sel = p.first == P_MAIN ? 3 : 0, shot(out + L"\\lang-" + p.second + L".png");
    coop::S.host(27499, g_nick, 0, nullptr);
    mate(0, "Ghost", 0), mate(1, "Lisa", 1);
    go(P_MAIN), g_sel = 0, shot(out + L"\\lang-host.png");
    go(P_LOBBY), shot(out + L"\\lang-host-lobby.png");
    coop::S.close();
    g_phase = Phase::Wave, g_zone = 0, g_round = 7, g_money = 4350;
    go(P_MAIN), shot(out + L"\\lang-ingame.png");
    g_menuOpen = false, g_toSpawn = 9, g_bonusLeft[B_DOUBLE] = 42000, g_bonusLeft[B_INSTA] = 9000;
    shot(out + L"\\lang-hud.png", 2);
    g_phase = Phase::GameOver, g_round = 23, g_kills = 1284, g_overAt = now() - 6000, g_overWhy = T("x", "YOU LEFT THE ZONE");
    shot(out + L"\\lang-over.png", 2);
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    const std::wstring out = argc > 1 ? argv[1] : L".";
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw));
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    zonesTest();
    langTest();
    g_zones.push_back({"Vice Beach", {}, 0.f, 120.f});
    g_zones.push_back({"Port Gellhorn", {}, 0.f, 180.f});
    g_menuOpen = true;
    g_nick = "Ghost";
    ui::g_still = true;
    ui::load();
#ifdef VH_OFFICIAL
    ov::g_owner = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1600, 900, nullptr, nullptr, nullptr, nullptr);
    ui::g_createFont = createFont;
    ui::g_widthFont = getTextWidthFont;
    ui::g_aspect = [] { return 9.f / 16.f; };
    vhopt::textFont = drawTextFont;
    ui::makeFonts();
    for (int f = ui::F_LCOND; f <= ui::F_RCOND; ++f)
        if (ui::g_font[f] < 64) printf("RATE police %d absente\n", f);
#else
    ui::g_textEx = drawTextEx;
    ui::g_measure = measureText;
#endif

    if (const char* id = getenv("MT_LANG")) return langShots(out, id), 0;
    shot(out + L"\\1-solo.png");
    g_sel = 2;
    shot(out + L"\\2-solo-lobby-row.png");
    go(P_LOBBY);
    shot(out + L"\\3-solo-lobby.png");
    go(P_JOIN);
    startTyping(TY_CODE, "K7F2-9QXA-M3T");
    shot(out + L"\\4-join.png");
    g_typing = false;

    // Hote avec deux amis
    coop::S.host(27499, g_nick, 0, nullptr);
    mate(0, "Ghost", 0);
    mate(1, "Kevin_Leonida", 1);
    mate(2, "Lisa", 0);
    coop::g_code = "A500-SJ3B-3JNW-VVVF";
    coop::g_localCode = "C0A8-0113-6F2E-X9QH";
    coop::g_vpnCode = "D10H-K3WP-6F2E-7MRA";
    coop::status("Lisa joined the lobby.");
    go(P_MAIN);
    g_en = false;
    shot(out + L"\\5-hote-fr.png");
    g_en = true;
    shot(out + L"\\5-host.png");
    go(P_LOBBY);
    shot(out + L"\\6-host-lobby.png");
    go(P_SETTINGS);
    shot(out + L"\\7-settings.png");
    go(P_NICK);
    startTyping(TY_NICK, "Ghost");
    shot(out + L"\\8-nick.png");
    g_typing = false;

    // En partie
    g_phase = Phase::Wave;
    g_round = 7;
    g_money = 2350;
    go(P_MAIN);
    shot(out + L"\\9-ingame.png");
    go(P_SHOP);
    shot(out + L"\\10-shop.png");
    coop::g_game = true;
    coop::g_mates[1].fresh = true, coop::g_mates[1].hp = 72;
    coop::g_mates[2].fresh = true, coop::g_mates[2].dead = true;
    g_menuOpen = false;
    shot(out + L"\\11-team-hud.png", 1);

    // HUD de partie
    g_toSpawn = 9;
    g_kills = 64;
    g_bonusLeft[B_INSTA] = 21000;
    g_bonusLeft[B_DOUBLE] = 4000;
    popup("+$90", kGold);
    shot(out + L"\\12-hud.png", 2);
    std::fill(perks::g_own, perks::g_own + perks::COUNT, true);
    shot(out + L"\\12-hud-atouts.png", 2);
    std::fill(perks::g_own, perks::g_own + perks::COUNT, false);
    g_roundFxAt = now() - 1200;
    shot(out + L"\\13-round.png", 2);
    g_roundFxAt = 0;
    g_bonusFx = B_NUKE;
    g_bonusFxAt = now() - 600;
    notify("Mystery box: you got the Pump Shotgun.");
    shot(out + L"\\14-bonus.png", 2);
    g_bonusFxAt = 0;
    g_msgAt = 0;
    g_endFxAt = now() - 800;
    g_endBonus = 700;
    shot(out + L"\\15-round-end.png", 2);
    g_endFxAt = 0;
    g_outSince = now() - 6000;
    shot(out + L"\\16-out-zone.png", 2);
    g_outSince = 0;
    g_phase = Phase::GameOver;
    g_overAt = now() - 6000;
    g_overWhy = "Everyone is down";
    shot(out + L"\\17-game-over.png", 2);
    g_en = false;
    shot(out + L"\\17-game-over-fr.png", 2);
    g_phase = Phase::Wave;
    g_loading = true;
    g_zone = 0;
    shot(out + L"\\18-loading.png", 2);
    g_loading = false;
    coop::S.close();
    // Choix de la carte, avec la difficulte
    g_phase = Phase::Off;
    g_zone = -1;
    g_en = true;
    g_menuOpen = true;
    g_zones = {{"Prison", {}, 0.f, 150.f, 0}, {"Junkyard", {}, 0.f, 275.f, 0}, {"Port Area / Zone Portuaire", {}, 0.f, 200.f, 0}, {"Zoo", {}, 0.f, 200.f, 1}};
    go(P_MAP);
    g_sel = 3;
    shot(out + L"\\19-maps.png");
    coop::setMap(3);
    go(P_MAIN);
    g_en = false;
    shot(out + L"\\20-map-medium-fr.png");
    go(P_MAP);
    g_sel = 2;
    shot(out + L"\\22-maps-fr.png");
    // Une carte perso dans le dossier : une ligne de plus, et sa page
    g_zones.push_back({"My First Map", {}, 0.f, 115.f, 0, 1234});
    go(P_MAIN);
    shot(out + L"\\23-custom-main-fr.png");
    coop::setMap(4);
    g_en = true;
    shot(out + L"\\24-custom-chosen.png");
    go(P_CUSTOM);
    shot(out + L"\\25-custom-maps.png");
    // La grande carte du mod : dans la page CARTE, en rouge « difficile », sans rayon
    g_zones.push_back({"Backrooms", {}, 0.f, 115.f, 2, 5678, true});
    for (int fr = 0; fr < 2; fr++) {
        g_en = !fr;
        go(P_MAP);
        g_sel = 4;
        shot(out + (fr ? L"\\26-backrooms-fr.png" : L"\\26-backrooms.png"));
    }
    g_en = true;
    g_zones.pop_back();
    g_zones.pop_back(), coop::setMap(3), g_en = false;
    g_menuOpen = false;
    g_zone = 3;
    g_phase = Phase::Preparing;
    g_loading = true;
    progress::reset(), progress::set(progress::MAP, 12.f / 35.f, fmt("Morceaux de la carte %d/%d", 13, 35)), progress::g_drawn = progress::g_at;
    shot(out + L"\\21-loading-medium.png", 2);
    g_en = true, progress::set(progress::CALM, 1.f, "Smoothing the frame rate"), progress::g_drawn = progress::g_at;
    shot(out + L"\\21-loading-full.png", 2);
    g_en = false;
    // Introduction : ciel, puis nom de la carte pendant le tour (l'image du jeu est derriere)
    cine::g_step = cine::S_SKY;
    cine::g_began = cine::g_from = now() - 2000;
    shot(out + L"\\23-intro-sky.png", 2);
    cine::g_step = cine::S_TOUR;
    cine::g_from = now() - 3000;
    shot(out + L"\\24-intro-tour.png", 2);
    cine::g_step = cine::S_OFF;
    // Degats a cote des zombies : position d'ecran donnee directement par le point
    g_loading = false;
    g_phase = Phase::Wave;
    dmg::g_toScreen = [](Vector3 p, float* x, float* y) { *x = p.x, *y = p.y; return true; };
    auto num = [](float x, float y, int v, bool gold, bool kill, int age, float lift) {
        dmg::Num n{};
        n.at.x = x, n.at.y = y, n.value = v, n.gold = gold, n.kill = kill, n.t = now() - age, n.lift = n.shown = lift;
        dmg::g_nums.push_back(n);
    };
    num(0.40f, 0.42f, 30, false, false, 420, 0.076f);
    num(0.40f, 0.42f, 30, false, false, 250, 0.038f);
    num(0.40f, 0.42f, 30, false, false, 200, 0.f);
    num(0.56f, 0.38f, 135, true, true, 230, 0.f);
    num(0.70f, 0.45f, 60, false, false, 80, 0.f);
    num(0.28f, 0.50f, 2467, true, false, 300, 0.f);
    num(0.80f, 0.60f, 1589, false, true, 300, 0.f);
    shot(out + L"\\25-damage.png", 2);
    // Le nombre affiche est celui du mode, et le dernier coup est marque
    dmg::g_nums.clear();
    Zombie z{};
    z.hp = 4.5f;
    g_round = 1;
    dmg::add(z, 1.f, false);
    dmg::add(z, headUnits(z), true);
    dmg::add(z, 1e6f, false);
    CHECK(dmg::g_nums.size() == 3 && dmg::g_nums[0].value == 30 && !dmg::g_nums[0].kill && !dmg::g_nums[0].gold);
    CHECK(dmg::g_nums.size() == 3 && dmg::g_nums[1].value == 135 && dmg::g_nums[1].kill && dmg::g_nums[1].gold);
    CHECK(dmg::g_nums.size() == 3 && dmg::g_nums[2].value == 135 && dmg::g_nums[2].kill);
    CHECK(dmg::g_nums.size() == 3 && dmg::g_nums[0].lift > dmg::g_nums[1].lift && dmg::g_nums[1].lift > dmg::g_nums[2].lift);
    C.damageNumbers = false;
    dmg::add(z, 1.f, false);
    CHECK(dmg::g_nums.size() == 3);
    std::puts(g_bad ? "degats : DES TESTS ONT ECHOUE" : "degats : TOUT EST BON");
    if (_wgetenv(L"MT_PAGE")) pageShots(out);
    return g_bad;
}
