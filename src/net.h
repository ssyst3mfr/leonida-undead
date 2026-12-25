// Leonida Undead : reseau de la coop, en pair a pair, sans aucun serveur ni service tiers.
//
// Un joueur cree la partie (l'hote), jusqu'a 3 amis la rejoignent avec son code d'invitation. Tout passe en UDP
// directement entre les PC : les invites parlent a l'hote, l'hote parle a tous (etoile). Idees reprises de LuzLink
// (acuteflower/luzlink, licence MIT) : code d'invitation qui contient l'adresse de l'hote, ouverture du port par UPnP
// sur la box, deux sortes de messages dans les memes paquets :
//   - etats (sendState) : non fiables, seul le plus recent compte (positions) ;
//   - evenements (sendReliable) : fiables et dans l'ordre, renvoyes tant qu'ils ne sont pas confirmes.
// Ici ni le jeu ni ViceHook : le mod appelle poll() et flush() a chaque image, tools\nettest.cpp le teste hors du jeu.
#pragma once
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <atomic>
#include <vector>

namespace net {

constexpr int kMaxPlayers = 4;
constexpr uint16_t kDefaultPort = 27420;
constexpr uint32_t kProtocol = 2;  // deux versions differentes se refusent

// Adresse IPv4 : ip au format a.b.c.d = a<<24|b<<16|c<<8|d.
std::string ipText(uint32_t ip);
bool parseIp(const std::string& s, uint32_t* ip, uint16_t* port);
bool isPrivate(uint32_t ip);  // 10/8, 172.16/12, 192.168/16, 100.64/10 (CGNAT), 169.254/16, 127/8

// Code d'invitation : ip (4 octets), port (2), jeton de partie (3), controle (1) en Base32 de Crockford,
// 16 caracteres en 4 groupes : « K7F2-9QXA-M3TD-04RB ». Les lettres ambigues (O, I, L) sont lues comme 0, 1, 1.
struct Invite {
    uint32_t ip = 0;
    uint16_t port = 0;
    uint32_t token = 0;  // 24 bits
};
std::string encodeInvite(const Invite& in);
bool decodeInvite(const std::string& text, Invite* out);  // accepte aussi « a.b.c.d[:port] » (jeton 0)

struct Player {
    bool used = false;
    std::string name;
    uint8_t lead = 0;  // 0 Lucia, 1 Jason (le corps que les autres voient)
    uint64_t lastHeard = 0;
};

struct Event {
    enum Kind { Join, Leave, Data, State, Refused, Connected, Lost };
    Kind kind;
    int from = -1;                 // emplacement du joueur (0 = hote)
    std::vector<uint8_t> data;     // Data / State : le message ; Refused : la raison (texte)
};

class Session {
public:
    enum class Role { Off, Host, Guest };

    ~Session() { close(); }

    // Hote : ouvre le port UDP. ERR en clair si ca rate.
    bool host(uint16_t port, const std::string& name, uint8_t lead, std::string* err);
    // Invite : se connecte a l'hote. Le resultat arrive plus tard en Connected (emplacement) ou Refused.
    bool join(const Invite& to, const std::string& name, uint8_t lead, std::string* err);
    void close();  // previent les autres (3 paquets « au revoir »)

    // Chaque image : lit tout ce qui est arrive, renvoie ce qui n'est pas confirme, detecte les absents.
    void poll(uint64_t nowMs);
    // Fin d'image : envoie. TO = emplacement, -1 = tout le monde (cote invite : toujours l'hote).
    void sendReliable(int to, const std::vector<uint8_t>& msg);
    void sendState(int to, const std::vector<uint8_t>& msg);
    void flush(uint64_t nowMs);
    std::vector<Event> take();

    Role role() const { return role_; }
    int mySlot() const { return slot_; }
    bool connected() const { return role_ == Role::Host || (role_ == Role::Guest && slot_ >= 0); }
    uint32_t token() const { return token_; }
    uint16_t port() const { return port_; }
    const Player& player(int slot) const { return players_[slot]; }
    int count() const;
    bool acceptJoins = true;  // l'hote refuse les nouveaux pendant une partie
    std::string refuseText = "game in progress";

    // Pour les tests : perte de paquets simulee (0..1) a l'envoi.
    float dropRate = 0.f;

private:
    struct Rel {
        uint32_t id;
        std::vector<uint8_t> data;
        uint64_t sentAt = 0;
    };
    struct Peer {
        uint32_t ip = 0;
        uint16_t port = 0;
        uint32_t nextOut = 1;                 // prochain numero d'evenement a envoyer
        std::deque<Rel> out;                  // evenements pas encore confirmes
        uint32_t nextIn = 1;                  // prochain numero attendu
        std::map<uint32_t, std::vector<uint8_t>> early;  // arrives en avance
        std::vector<uint8_t> state;           // dernier etat a envoyer
        bool stateDirty = false;
        uint64_t lastSent = 0, lastHeard = 0;
    };

    void sendRaw(uint32_t ip, uint16_t port, const std::vector<uint8_t>& pkt);
    void onPacket(uint32_t ip, uint16_t port, const uint8_t* d, size_t n, uint64_t now);
    void onData(int slot, const uint8_t* d, size_t n, uint64_t now);
    void flushPeer(int slot, uint64_t now);
    void dropPeer(int slot, Event::Kind why);
    int slotOf(uint32_t ip, uint16_t port) const;

    Role role_ = Role::Off;
    uintptr_t sock_ = ~uintptr_t(0);
    uint16_t port_ = 0;
    uint32_t token_ = 0;
    int slot_ = -1;
    std::string name_;
    uint8_t lead_ = 0;
    Invite target_;
    uint64_t helloAt_ = 0, joinSince_ = 0;
    Player players_[kMaxPlayers];
    Peer peers_[kMaxPlayers];  // cote hote : un par invite ; cote invite : peers_[0] = l'hote
    std::vector<Event> inbox_;
    uint32_t rng_ = 0x9E3779B9u;
    uint32_t rand32();
};

// UPnP : demande a la box d'ouvrir le port UDP vers ce PC, et lui demande l'IP publique. Aucun serveur exterieur :
// on ne parle qu'a la box (SSDP sur le reseau local, puis son service de controle). Bloquant (jusqu'a ~6 s) :
// tourne sur un fil a part.
struct Upnp {
    enum class State { Idle, Working, Open, Failed };
    std::atomic<State> state{State::Idle};
    uint32_t externalIp = 0, localIp = 0;
    uint16_t port = 0;
    std::string control, service, log;  // log : ce qui s'est passe, pour ZombieMode.log

    void start(uint16_t port);  // lance le fil
    void stop();                // retire l'ouverture du port (bloquant, ~1 s max)
    ~Upnp();

private:
    std::thread th_;
    std::mutex mu_;
    void run();
};

// Adresse de ce PC sur le reseau local (la premiere privee), 0 si aucune.
uint32_t localIp();
// Adresse du PC sur un VPN de type reseau local (Radmin VPN 26.x.x.x, Hamachi 25.x.x.x), ou 0.
uint32_t vpnIp();

// Lecture et ecriture des messages du mod.
struct Writer {
    std::vector<uint8_t> b;
    Writer& u8(uint8_t v) { b.push_back(v); return *this; }
    Writer& u16(uint16_t v) { u8(uint8_t(v)); return u8(uint8_t(v >> 8)); }
    Writer& u32(uint32_t v) { u16(uint16_t(v)); return u16(uint16_t(v >> 16)); }
    Writer& u64(uint64_t v) { u32(uint32_t(v)); return u32(uint32_t(v >> 32)); }
    Writer& i32(int32_t v) { return u32(uint32_t(v)); }
    Writer& f32(float v) { uint32_t u; memcpy(&u, &v, 4); return u32(u); }
    Writer& str(const std::string& s) {
        const size_t n = s.size() < 255 ? s.size() : 255;
        u8(uint8_t(n));
        b.insert(b.end(), s.begin(), s.begin() + n);
        return *this;
    }
};
struct Reader {
    const uint8_t* p;
    size_t n, i = 0;
    bool bad = false;
    Reader(const std::vector<uint8_t>& v) : p(v.data()), n(v.size()) {}
    Reader(const uint8_t* d, size_t len) : p(d), n(len) {}
    bool need(size_t k) { if (i + k > n) bad = true; return !bad; }
    uint8_t u8() { return need(1) ? p[i++] : 0; }
    uint16_t u16() { uint16_t a = u8(); return uint16_t(a | (u8() << 8)); }
    uint32_t u32() { uint32_t a = u16(); return a | (uint32_t(u16()) << 16); }
    uint64_t u64() { uint64_t a = u32(); return a | (uint64_t(u32()) << 32); }
    int32_t i32() { return int32_t(u32()); }
    float f32() { uint32_t u = u32(); float f; memcpy(&f, &u, 4); return f; }
    std::string str() {
        const size_t k = u8();
        if (!need(k)) return {};
        std::string s(reinterpret_cast<const char*>(p + i), k);
        i += k;
        return s;
    }
    bool done() const { return i >= n; }
};

}  // namespace net
