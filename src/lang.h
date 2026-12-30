// Langues du mod : l'anglais et le francais sont dans le code ; les autres sont des fichiers texte que chacun peut modifier,
// ZombieMode\lang\<langue>.txt, une ligne « texte anglais = traduction » (liste : tools/make_lang.py). en.txt et fr.txt marchent aussi.
// Un texte absent, vide ou aux %s / %d differents reste en anglais : fmt() ne lit donc jamais un argument qui n'existe pas.
#pragma once
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cwctype>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace lang {
struct Pack {
    std::string id, name;  // nom du fichier sans .txt ; nom montre dans le menu
    std::unordered_map<std::string, std::string> text;
    FILETIME at{};
};
// Lu a chaque image par le dessin, change par le clavier. Un ancien pack n'est jamais libere : un texte peut encore servir.
inline std::atomic<const Pack*> g_pack{nullptr};

inline std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
// Les %s, %d, %.0f d'un texte, dans l'ordre (meme regle dans tools/make_lang.py)
inline std::string specs(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%') continue;
        do r += s[i++];
        while (i < s.size() && strchr("-+ #0123456789.", s[i]));
        if (i < s.size()) r += s[i];
        r += '|';
    }
    return r;
}
// UTF-8, avec ou sans BOM ; UTF-16 et ANSI (vieux Bloc-notes) acceptes
inline std::string decode(const std::string& raw) {
    if (raw.compare(0, 3, "\xEF\xBB\xBF") == 0) return raw.substr(3);
    std::wstring w;
    if (raw.compare(0, 2, "\xFF\xFE") == 0) {
        w.resize((raw.size() - 2) / 2);
        memcpy(w.data(), raw.data() + 2, w.size() * 2);
    } else {
        if (raw.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), int(raw.size()), nullptr, 0)) return raw;
        w.resize(size_t(std::max(0, MultiByteToWideChar(CP_ACP, 0, raw.data(), int(raw.size()), nullptr, 0))));
        MultiByteToWideChar(CP_ACP, 0, raw.data(), int(raw.size()), w.data(), int(w.size()));
    }
    std::string s(w.size() * 3, '\0');
    s.resize(size_t(std::max(0, WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr))));
    return s;
}
// `bad` : lignes laissees en anglais
inline void parse(const std::string& s, Pack& p, std::vector<std::string>* bad) {
    for (size_t i = 0; i < s.size();) {
        const size_t e = std::min(s.find('\n', i), s.size());
        const std::string line = trim(s.substr(i, e - i));
        i = e + 1;
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || line[0] == ';' || eq == std::string::npos) continue;
        const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (k.empty() || v.empty()) continue;
        if (k == "@name") p.name = v;
        else if (specs(k) != specs(v)) { if (bad) bad->push_back(k); }
        else p.text[k] = v;
    }
}

struct File {
    std::string id;
    std::wstring path;
    FILETIME at;
};
inline std::string narrow(const std::wstring& w) {
    std::string s(w.size() * 3, '\0');
    s.resize(size_t(std::max(0, WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr))));
    return s;
}
inline bool same(const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) == 0; }
inline std::vector<File> files(const std::wstring& dir) {
    std::vector<File> r;
    WIN32_FIND_DATAW f;
    const HANDLE h = FindFirstFileW((dir + L"\\*.txt").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        const std::wstring n = f.cFileName;
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n.size() < 5 || n[0] == L'_' || _wcsnicmp(n.c_str(), L"readme", 6) == 0) continue;
        r.push_back({narrow(n.substr(0, n.size() - 4)), dir + L"\\" + n, f.ftLastWriteTime});
    } while (FindNextFileW(h, &f));
    FindClose(h);
    std::sort(r.begin(), r.end(), [](const File& a, const File& b) { return _stricmp(a.id.c_str(), b.id.c_str()) < 0; });
    return r;
}
inline const Pack* read(const File& f, std::vector<std::string>* bad) {
    FILE* h = nullptr;
    if (_wfopen_s(&h, f.path.c_str(), L"rb") || !h) return nullptr;
    std::string raw(1 << 20, '\0');  // 1 Mo au plus
    raw.resize(fread(raw.data(), 1, raw.size(), h));
    fclose(h);
    Pack* p = new Pack;
    p->id = f.id, p->at = f.at;
    parse(decode(raw), *p, bad);
    if (p->name.empty()) p->name = f.id;
    return p;
}

// La traduction de ce texte anglais, sinon `other`. Les espaces du debut et de la fin sont ceux de l'anglais.
inline const char* find(const char* en, const char* other) {
    const Pack* p = g_pack.load(std::memory_order_acquire);
    if (!p) return other;
    const std::string all = en, k = trim(all);
    const auto it = p->text.find(k);
    if (it == p->text.end()) return other;
    if (k.size() == all.size()) return it->second.c_str();
    static std::mutex m;
    static std::unordered_set<std::string> kept;
    const size_t a = all.find(k);
    const std::lock_guard<std::mutex> lock(m);
    return kept.insert(all.substr(0, a) + it->second + all.substr(a + k.size())).first->c_str();
}

// Majuscules de toutes les langues (toupper ne connait que a-z)
inline std::string upper(const std::string& s) {
    if (s.empty()) return s;
    std::wstring w(s.size(), L'\0');
    w.resize(size_t(std::max(0, MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size())))));
    if (w.empty()) return s;
    CharUpperBuffW(w.data(), DWORD(w.size()));
    return narrow(w);
}
}  // namespace lang
