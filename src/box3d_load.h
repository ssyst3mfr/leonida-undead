// Boite mystere 3D : chargement des modeles sans autre mod.
// Methode de remplacement tardif de VISE (vise-vfs, MIT, letilav0) : le jeu ouvre lui-meme nos .zdr par son lecteur de
// fichiers libres (RawStreamer), et la case d'un accessoire du jeu, non charge, pointe sur notre fichier le temps d'une
// partie. Rien n'est ecrit dans les fichiers du jeu.
//
// Fil d'execution : fibres de script SEULEMENT (mainFiber ou workerFiber). ViceHook les execute dans le tick d'un script
// du jeu, donc hors des fils de chargement. prepare() ne rend pas la main ; restore() appelle WAIT : la lancer par
// post(...), jamais depuis DllMain, onKey ou le fil du reseau.
//
// Ordre : prepare() -> loadModel(boxModel()) / loadModel(lidModel()) -> spawnObject ... deleteEntity -> restore().
#pragma once

namespace box3d {
namespace load {
constexpr uint64_t kRawInstance = 0x7BC7FC0, kRawVtable = 0x631CDD0;
constexpr uint64_t kGetModule = 0x55AEC90, kMakeIndex = 0x4D9EDB0, kIsLoaded = 0x4E51F40, kSetHandle = 0x5561790, kSetResource = 0x55AEC40;
constexpr uint64_t kHandleTable = 0xABCC598, kResourceBits = 0xABCC5B0;  // lues dans SetObjectHandle et SetResourceFlag
constexpr uint32_t kDrawable = 2, kNoSlot = 0x3FFFFF, kNoIndex = 0x0FFFFFFF;
constexpr int kUnloadMs = 5000;

// Premiers octets du jeu 1.0.2.1 (sans adresse relative qui changerait avec l'image).
struct Code { uint64_t rva; uint8_t head[16]; };
constexpr Code kCode[] = {
    {kGetModule, {0x81, 0xF9, 0xFF, 0x00, 0x00, 0x00, 0x74, 0x0F, 0x48, 0x63, 0xC1, 0x48, 0x8D, 0x15, 0x6E, 0xBD}},
    {kMakeIndex, {0x41, 0x81, 0xE0, 0xFF, 0xFF, 0x3F, 0x00, 0x41, 0x81, 0xF8, 0xFF, 0xFF, 0x3F, 0x00, 0x74, 0x0E}},
    {kIsLoaded, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x89, 0xCE, 0xE8, 0x54, 0xCE, 0xF4, 0xFF, 0x81, 0xE6, 0xFF, 0xFF}},
    {kSetHandle, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCF, 0x8B, 0x09, 0x89, 0xD6, 0xE8, 0x9E, 0x07}},
    {kSetResource, {0x81, 0xE1, 0xFF, 0xFF, 0xFF, 0x0F, 0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0x81, 0xF9, 0xFF, 0xFF, 0xFF}},
    {0x13DEF20, {0x45, 0x31, 0xC0, 0x41, 0xB9, 0xFF, 0x00, 0x00, 0x00, 0xE9, 0x02, 0x00, 0x00, 0x00, 0xCC, 0xCC}},
    {0x2A89930, {0x56, 0x48, 0x81, 0xEC, 0x30, 0x01, 0x00, 0x00, 0xB8, 0x0A, 0x06, 0x00, 0x00, 0x41, 0x89, 0xD0}},
    {0x00F63B0, {0xB8, 0x0A, 0x06, 0x00, 0x00, 0xC4, 0xE2, 0x78, 0xF7, 0xC2, 0x81, 0xE2, 0xFF, 0x03, 0x00, 0x00}},
};
struct Slot { uint32_t offset; uint64_t rva; };
constexpr uint32_t kVtEntry = 0x2A8, kVtType = 0x2C0, kVtResource = 0x308;
constexpr Slot kSlots[] = {{kVtEntry, 0x13DEF20}, {kVtType, 0x2A89930}, {kVtResource, 0x00F63B0}};

// Accessoires du jeu remplaces, par ordre de preference : cinematiques et missions, jamais poses dans nos zones.
constexpr uint64_t kBoxHosts[] = {0x5E661358F2E54874ull /* mint_bk04_fractured_head_sculpture_01a */,
                                  0x1DD969FE8B49405Full /* mint_table_heist_planning_01a */,
                                  0x7184FBD2F8ACF9BBull /* prop_am_cs_table_css_farmtr_01a : le seul mobile, en dernier */};
constexpr uint64_t kLidHosts[] = {0xE849FBF03F38DCF8ull /* prop_am_ld_mission_ufo_egg_nest_01a */,
                                  0x1BA0084563D77D4Full /* mint_table_heist_planning_01b */,
                                  0x0F23B2DEE0096E9Full /* mint_lab_cabinet_01a */};

struct Swap {
    uint64_t model = 0;      // 0 : rien de remplace
    uint32_t index = kNoIndex;
    uint32_t raw = 0;        // notre fichier libre
    uint32_t old = 0;        // poignee du jeu a rendre
    bool oldResource = true;
    bool keep = false;       // deja remplace avant le chargement du mod (rechargement a chaud) : poignee d'origine inconnue
};
Swap g_box, g_lid;

struct Key { uint32_t kind, pad; uint64_t hash; };

// --- Appels du moteur, proteges. Pas d'objet C++ dans ces fonctions (regle de __try). ---
bool callOpen(uint64_t raw, uint64_t vt, const char* path, uint32_t* entry, uint32_t* type, bool* resource) {
    __try {
        const auto fn = reinterpret_cast<const uint64_t*>(vt);
        const uint16_t e = reinterpret_cast<uint16_t (*)(uint64_t, const char*)>(fn[kVtEntry / 8])(raw, path);
        *entry = e;
        if (e == 0xFFFF) return true;
        *type = reinterpret_cast<uint32_t (*)(uint64_t, uint32_t)>(fn[kVtType / 8])(raw, e);
        *resource = reinterpret_cast<uint8_t (*)(uint64_t, uint32_t)>(fn[kVtResource / 8])(raw, e) != 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Case de streaming d'un modele du jeu ; kNoIndex s'il n'existe pas.
bool callFind(uint64_t img, uint64_t hash, uint32_t* index) {
    *index = kNoIndex;
    __try {
        const uint64_t mod = reinterpret_cast<uint64_t (*)(uint32_t)>(img + kGetModule)(kDrawable);
        if (!mod || !readable(mod, 0x10)) return false;
        const uint64_t vt = *reinterpret_cast<uint64_t*>(mod);
        if (!vspawn::inImage(vt) || !readable(vt, 0xD0)) return false;
        const uint64_t find = *reinterpret_cast<uint64_t*>(vt + 0x10), wide = *reinterpret_cast<uint64_t*>(vt + 0xC8);
        if (!vspawn::inImage(find) || !vspawn::inImage(wide)) return false;
        if (!reinterpret_cast<uint8_t (*)(uint64_t)>(wide)(mod)) return false;  // cles 32 bits : pas la build attendue
        const Key key = {4, 0, hash};
        uint32_t local = kNoSlot;
        reinterpret_cast<void (*)(uint64_t, uint32_t*, const Key*)>(find)(mod, &local, &key);
        if (local == kNoSlot) return true;
        uint32_t at = kNoIndex;
        reinterpret_cast<uint32_t* (*)(uint32_t, uint32_t*, uint32_t)>(img + kMakeIndex)(*reinterpret_cast<uint32_t*>(mod + 8), &at, local);
        *index = at;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *index = kNoIndex;
        return false;
    }
}

bool callLoaded(uint64_t img, uint32_t index) {  // dans le doute : charge, donc on n'y touche pas
    __try {
        return reinterpret_cast<uint8_t (*)(uint32_t)>(img + kIsLoaded)(index) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}

bool callSet(uint64_t img, uint32_t index, uint32_t handle, bool resource) {
    __try {
        uint32_t i = index;
        reinterpret_cast<void (*)(uint32_t*, uint32_t)>(img + kSetHandle)(&i, handle);
        reinterpret_cast<void (*)(uint32_t, uint8_t)>(img + kSetResource)(index, resource ? 1 : 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool readHandle(uint32_t index, uint32_t* handle, bool* resource) {
    const uint64_t table = rd64(vspawn::g_imgLo + kHandleTable), bits = rd64(vspawn::g_imgLo + kResourceBits);
    if (!table || !bits || !readable(table + uint64_t(index) * 4, 4) || !readable(bits + uint64_t(index >> 5) * 4, 4)) return false;
    *handle = rd32(table + uint64_t(index) * 4);
    *resource = (rd32(bits + uint64_t(index >> 5) * 4) >> (index & 31)) & 1;
    return true;
}

bool verify(uint64_t* raw, std::string* why) {
    if (!vspawn::ready(why)) return false;
    const uint64_t img = vspawn::g_imgLo, vt = img + kRawVtable;
    for (const Code& c : kCode)
        if (!readable(img + c.rva, 16) || memcmp(reinterpret_cast<const void*>(img + c.rva), c.head, 16) != 0) {
            *why = fmt("code du jeu different en %llX", static_cast<unsigned long long>(c.rva));
            return false;
        }
    *raw = rd64(img + kRawInstance);
    if (!*raw || rd64(*raw) != vt) { *why = "lecteur de fichiers libres introuvable"; return false; }
    for (const Slot& s : kSlots)
        if (rd64(vt + s.offset) != img + s.rva) { *why = fmt("lecteur de fichiers libres different (+%X)", s.offset); return false; }
    return true;
}

// Fichier entier et bien forme : un .zdr tronque ferait tomber le jeu au chargement.
bool checkFile(const std::wstring& path, std::string* why, uint32_t version = 0x1FB1u) {
    FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO);
    if (!f) { *why = "fichier absent"; return false; }
    uint32_t h[4] = {};
    const bool got = fread(h, 4, 4, f) == 4;
    _fseeki64(f, 0, SEEK_END);
    const uint64_t size = uint64_t(_ftelli64(f));
    fclose(f);
    if (!got || h[0] != 0x38435352u /* RSC8 */ || h[1] != version) { *why = "pas un fichier du jeu attendu"; return false; }
    if (size != 16ull + (h[2] & 0x7FFFFFF0u) + (h[3] & 0xFFFFFFF0u)) { *why = "fichier abime (taille)"; return false; }
    return true;
}

bool openFile(uint64_t raw, const std::wstring& path, uint32_t* handle, std::string* why, uint32_t want = kDrawable, uint32_t version = 0x1FB1u) {
    if (!checkFile(path, why, version)) return false;
    char p[250] = {};
    if (WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, p, sizeof(p), nullptr, nullptr) <= 0) { *why = "chemin trop long"; return false; }
    uint32_t entry = 0xFFFF, type = 0xFF;
    bool resource = false;
    if (!callOpen(raw, vspawn::g_imgLo + kRawVtable, p, &entry, &type, &resource)) { *why = "exception a l'ouverture"; return false; }
    if (entry == 0xFFFF) { *why = "le jeu n'ouvre pas le fichier"; return false; }
    if (type != want || !resource) { *why = fmt("type inattendu %u", type); return false; }
    *handle = entry;
    return true;
}

bool swapIn(const uint64_t* hosts, size_t n, uint32_t raw, Swap* out, std::string* why) {
    const uint64_t img = vspawn::g_imgLo;
    *why = "";
    for (size_t i = 0; i < n; ++i) {
        const auto skip = [&](const char* r) { *why += fmt("%s%016llX %s", why->empty() ? "" : ", ", static_cast<unsigned long long>(hosts[i]), r); };
        Swap s;
        s.raw = raw;
        if (!callFind(img, hosts[i], &s.index)) { skip("recherche en echec"); continue; }
        if (s.index == kNoIndex) { skip("absent"); continue; }
        if (!readHandle(s.index, &s.old, &s.oldResource)) { skip("case illisible"); continue; }
        if (s.old == raw) {
            s.keep = true;
            s.model = hosts[i];
            *out = s;
            return true;
        }
        if (s.old == 0xFFFFFFFFu || s.old <= 0xFFFFu) { skip("deja remplace par un autre mod"); continue; }
        if (callLoaded(img, s.index)) { skip("deja charge"); continue; }
        const bool ok = callSet(img, s.index, raw, true);
        uint32_t now = 0;
        bool res = false;
        if (ok && readHandle(s.index, &now, &res) && now == raw && res) {
            s.model = hosts[i];
            *out = s;
            return true;
        }
        callSet(img, s.index, s.old, s.oldResource);
        skip("remplacement refuse");
    }
    return false;
}

// Rend la case au jeu si le modele n'est plus en memoire. Vrai quand il n'y a plus rien a rendre.
bool swapOut(Swap& s) {
    if (!s.model) return true;
    if (s.keep) { s = Swap{}; return true; }
    if (callLoaded(vspawn::g_imgLo, s.index)) return false;
    uint32_t cur = 0;
    bool res = false;
    if (!readHandle(s.index, &cur, &res)) return false;
    if (cur == s.raw) {  // sinon un autre mod est passe apres nous : ne pas ecraser le sien
        callSet(vspawn::g_imgLo, s.index, s.old, s.oldResource);
        if (!readHandle(s.index, &cur, &res) || cur != s.old) return false;
    }
    s = Swap{};
    return true;
}

// Reste d'une partie precedente (modele encore en memoire a la fin) : la case est encore a nous, on la garde.
bool stillOurs(const Swap& s) {
    uint32_t cur = 0;
    bool res = false;
    return s.model && readHandle(s.index, &cur, &res) && cur == s.raw;
}
}  // namespace load

uint64_t boxModel() { return load::g_box.model; }
uint64_t lidModel() { return load::g_lid.model; }
bool active() { return load::g_box.model && load::g_lid.model; }

// dir : dossier de undead_box.zdr et undead_lid.zdr. Faux + raison si la boite 3D n'est pas possible (garder celle de l'ecran).
bool prepare(const std::wstring& dir, std::string* why) {
    using namespace load;
    uint64_t raw = 0;
    uint32_t boxFile = 0, lidFile = 0;
    if (!verify(&raw, why)) return false;
    if (!openFile(raw, dir + L"\\undead_box.zdr", &boxFile, why)) { *why = "caisse : " + *why; return false; }
    if (!openFile(raw, dir + L"\\undead_lid.zdr", &lidFile, why)) { *why = "couvercle : " + *why; return false; }
    if (!stillOurs(g_box)) g_box = Swap{};
    if (!stillOurs(g_lid)) g_lid = Swap{};
    if (!g_box.model && !swapIn(kBoxHosts, std::size(kBoxHosts), boxFile, &g_box, why)) {
        *why = "caisse : " + *why;
        swapOut(g_lid);
        return false;
    }
    if (!g_lid.model && !swapIn(kLidHosts, std::size(kLidHosts), lidFile, &g_lid, why)) {
        *why = "couvercle : " + *why;
        swapOut(g_box);
        return false;
    }
    logf("boite 3D : modeles prets (caisse %016llX fichier %u, couvercle %016llX fichier %u)", static_cast<unsigned long long>(g_box.model),
         g_box.raw, static_cast<unsigned long long>(g_lid.model), g_lid.raw);
    return true;
}

// Apres la suppression des entites. Attend le dechargement (kUnloadMs au plus) ; sinon les cases restent a nous sans
// danger, reprises par le prochain prepare() ou rendues par un nouveau restore().
void restore() {
    using namespace load;
    if (!g_box.model && !g_lid.model) return;
    for (const Swap* s : {&g_box, &g_lid})
        if (s->model) vh::invoke<void>(id::SET_MODEL_AS_NO_LONGER_NEEDED, s->model);
    const uint64_t end = now() + kUnloadMs;
    while (true) {
        const bool a = swapOut(g_box), b = swapOut(g_lid);
        if (a && b) { logf("boite 3D : accessoires du jeu rendus"); return; }
        if (now() >= end) break;
        WAIT(100);
    }
    logf("boite 3D : modele encore en memoire (caisse %d, couvercle %d), rendu plus tard", g_box.model != 0, g_lid.model != 0);
}
}  // namespace box3d
