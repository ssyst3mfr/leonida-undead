// Boite mystere 3D : l'arme qui flotte au-dessus de la caisse. Inclus dans zombie.cpp apres boxTint
// (utilise g_btex, drawImageGlow, dmg::g_toScreen, intro::). A appeler dans la fibre principale, a chaque image.
//
// C'est l'image de la vraie arme (rendue chez le joueur) posee dans le monde, face a la camera. L'objet du jeu
// (_CREATE_WEAPON_OBJECT, 0x369B62E9F091CA37) n'est pas utilise : il cherche l'arme dans les tables lues en
// 0xA922F80 / 0xAAE38B8, alors que nos identifiants sont ceux de la table 0xA922FC0 (IS_WEAPON_VALID, don d'arme),
// et le type de tache qu'il attend n'est pas connu.
#pragma once

namespace box3d {

constexpr float kSpriteWorldW = 3.0f;                        // largeur de l'image entiere, en metres, pour scale = 1
constexpr float kSpriteAnchorX = 0.505f, kSpriteAnchorY = 0.371f;  // centre de l'arme dans l'image
constexpr float kSpriteFadeFrom = 30.f, kSpriteFadeTo = 40.f;    // disparait au loin (metres)

struct SpriteRect { float x = 0, y = 0, w = 0, h = 0; };

// Image 16:9 dont l'ancre tombe sur (sx, sy). depth : distance dans l'axe de la camera ; fov vertical en degres.
inline SpriteRect spriteRect(float sx, float sy, float depth, float fovDeg, float aspect, float scale) {
    const float th = std::tan(std::clamp(fovDeg, 10.f, 130.f) * 0.5f * 3.14159265f / 180.f);
    const float view = 2.f * th * std::max(depth, 0.5f);  // hauteur visible a cette distance, en metres
    const float worldW = kSpriteWorldW * scale;
    SpriteRect r;
    r.w = worldW / (view * std::max(aspect, 0.1f));
    r.h = worldW * 9.f / 16.f / view;
    r.x = sx - r.w * kSpriteAnchorX;
    r.y = sy - r.h * kSpriteAnchorY;
    return r;
}

// model : index dans kBoxModel. tint + light : lumiere de la rarete sur l'arme (kTierLight, 0 = aucune).
void drawWeaponSprite(int model, Vector3 pos, float alpha, float scale, const float* tint = nullptr, float light = 0.f) {
    if (model < 0 || model >= kBoxModels || !g_btex.ok || alpha <= 0.003f || scale <= 0.f) return;
    const Vector3 cam = vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_COORD), rot = vh::invoke<Vector3>(id::GET_GAMEPLAY_CAM_ROT, 2);
    const intro::V3 f = intro::direction({rot.x, rot.y, rot.z});
    const float depth = (pos.x - cam.x) * f.x + (pos.y - cam.y) * f.y + (pos.z - cam.z) * f.z;
    if (!(depth > 0.2f) || depth >= kSpriteFadeTo) return;
    float sx = 0.f, sy = 0.f;
    if (!dmg::g_toScreen(pos, &sx, &sy)) return;
    const float a = std::min(1.f, alpha) * std::clamp((kSpriteFadeTo - depth) / (kSpriteFadeTo - kSpriteFadeFrom), 0.f, 1.f);
    const float aspect = float(std::max(1, GetSystemMetrics(SM_CXSCREEN))) / float(std::max(1, GetSystemMetrics(SM_CYSCREEN)));
    const SpriteRect r = spriteRect(sx, sy, depth, vh::invoke<float>(id::GET_GAMEPLAY_CAM_FOV), aspect, scale);
    drawImage(g_btex.wep[model], r.x, r.y, r.w, r.h, a);
    if (tint && light * a > 0.003f) drawImageGlow(g_btex.lum[model], r.x, r.y, r.w, r.h, boxTint(tint, light * a));
}

}  // namespace box3d
