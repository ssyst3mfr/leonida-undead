// Dessine le menu F4 hors du jeu dans des PNG (code de dessin de ViceHook, natives remplacees par des bouchons) :
//   menutest.exe <dossier de sortie>
#define VICEHOOK_BUILDING
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <memory>
#include <mutex>
#include <thread>
#include <string>
#include <vector>
#include "../third_party/vicehook/src/core.h"
#include "../third_party/vicehook/sdk/inc/main.h"
namespace ov {
#include "../third_party/vicehook/src/overlay.cpp"
}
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
VH_API void nativeInit(uint64_t) {}
VH_API void nativePush64(uint64_t) {}
VH_API uint64_t* nativeCall() {
    static uint64_t r[16];
    return r;
}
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

bool shot(const std::wstring& path, int hud = 0) {
    static const int w = _wgetenv(L"MT_W") ? _wtoi(_wgetenv(L"MT_W")) : 1600, h = w * 9 / 16;
    IWICBitmap* target = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    if (FAILED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &target)) ||
        FAILED(d2d->CreateWicBitmapRenderTarget(target, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                   D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &rt)))
        return false;
    ov::overlayBeginFrame();
    drawRect(0, 0, 1, 1, 0x4A6A80FF);          // le jeu
    drawRect(0.02f, 0.72f, 0.2f, 0.24f, 0x7FA36AFF);  // la minimap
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
        ov::paint(rt, dw, wic, ov::g_building, w, h, nullptr);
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
}  // namespace

int wmain(int argc, wchar_t** argv) {
    const std::wstring out = argc > 1 ? argv[1] : L".";
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw));
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    g_zones.push_back({"Vice Beach", {}, 0.f, 120.f});
    g_zones.push_back({"Port Gellhorn", {}, 0.f, 180.f});
    g_menuOpen = true;
    g_nick = "Ghost";
    ui::g_still = true;
    ui::load();
    ui::g_textEx = drawTextEx;
    ui::g_measure = measureText;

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
    return 0;
}
