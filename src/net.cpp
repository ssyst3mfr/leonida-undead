// Leonida Undead : reseau de la coop (voir net.h).
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <chrono>

#include "net.h"

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winhttp.lib")

namespace net {
namespace {

constexpr uint32_t kMagic = 0x444E554Cu;  // "LUND"
enum Pkt : uint8_t { P_HELLO = 1, P_WELCOME = 2, P_REFUSE = 3, P_DATA = 4, P_BYE = 5 };
constexpr size_t kMaxPacket = 1200;
constexpr uint64_t kResendMs = 220, kKeepAliveMs = 200, kTimeoutMs = 10000, kJoinTimeoutMs = 10000, kHelloEveryMs = 400;

bool g_wsa = false;
void wsa() {
    if (g_wsa) return;
    WSADATA d;
    g_wsa = WSAStartup(MAKEWORD(2, 2), &d) == 0;
}

uint64_t tickMs() { return GetTickCount64(); }

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// Adresses, code d'invitation
// ---------------------------------------------------------------------------------------------------------------
std::string ipText(uint32_t ip) {
    char b[24];
    snprintf(b, sizeof b, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    return b;
}

bool parseIp(const std::string& s, uint32_t* ip, uint16_t* port) {
    unsigned a, b, c, d, p = 0;
    char tail = 0;
    const int n = sscanf_s(s.c_str(), "%u.%u.%u.%u:%u%c", &a, &b, &c, &d, &p, &tail, 1);
    if (n != 4 && n != 5) return false;
    if (a > 255 || b > 255 || c > 255 || d > 255 || p > 65535) return false;
    *ip = (a << 24) | (b << 16) | (c << 8) | d;
    *port = n == 5 ? uint16_t(p) : kDefaultPort;
    return *ip != 0;
}

bool isPrivate(uint32_t ip) {
    const uint32_t a = ip >> 24, b = (ip >> 16) & 255;
    return a == 10 || a == 127 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 100 && b >= 64 && b < 128) ||
           (a == 169 && b == 254);
}

namespace {
const char kB32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";  // Crockford
int b32val(char c) {
    c = char(toupper(uint8_t(c)));
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    for (int i = 0; i < 32; ++i)
        if (kB32[i] == c) return i;
    return -1;
}
uint8_t check8(const uint8_t* d, size_t n) {
    uint8_t c = 0x5A;
    for (size_t i = 0; i < n; ++i) c = uint8_t((c << 1 | c >> 7) ^ d[i] ^ uint8_t(i * 37));
    return c;
}
}  // namespace

std::string encodeInvite(const Invite& in) {
    uint8_t b[10] = {uint8_t(in.ip >> 24), uint8_t(in.ip >> 16), uint8_t(in.ip >> 8), uint8_t(in.ip),
                     uint8_t(in.port >> 8), uint8_t(in.port), uint8_t(in.token >> 16), uint8_t(in.token >> 8), uint8_t(in.token), 0};
    b[9] = check8(b, 9);
    std::string s;
    uint32_t acc = 0;
    int bits = 0;
    for (uint8_t v : b) {  // 80 bits -> 16 caracteres de 5 bits
        acc = (acc << 8) | v;
        bits += 8;
        while (bits >= 5) {
            s += kB32[(acc >> (bits - 5)) & 31];
            bits -= 5;
        }
    }
    return s.substr(0, 4) + "-" + s.substr(4, 4) + "-" + s.substr(8, 4) + "-" + s.substr(12, 4);
}

bool decodeInvite(const std::string& text, Invite* out) {
    std::string t;
    for (char c : text)
        if (!isspace(uint8_t(c))) t += c;
    if (t.find('.') != std::string::npos) {
        Invite in;
        if (!parseIp(t, &in.ip, &in.port)) return false;
        *out = in;
        return true;
    }
    std::string s;
    for (char c : t)
        if (c != '-' && c != '_') s += c;
    if (s.size() != 16) return false;
    uint8_t b[10] = {};
    uint32_t acc = 0;
    int bits = 0, k = 0;
    for (char c : s) {
        const int v = b32val(c);
        if (v < 0) return false;
        acc = (acc << 5) | uint32_t(v);
        bits += 5;
        if (bits >= 8) {
            b[k++] = uint8_t(acc >> (bits - 8));
            bits -= 8;
        }
    }
    if (k != 10 || check8(b, 9) != b[9]) return false;
    out->ip = uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3];
    out->port = uint16_t(b[4] << 8 | b[5]);
    out->token = uint32_t(b[6]) << 16 | uint32_t(b[7]) << 8 | b[8];
    return out->ip != 0 && out->port != 0;
}

uint32_t localIp() {
    wsa();
    char host[256] = {};
    if (gethostname(host, sizeof host) != 0) return 0;
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    if (getaddrinfo(host, nullptr, &hints, &res) != 0) return 0;
    uint32_t best = 0;
    for (addrinfo* a = res; a; a = a->ai_next) {
        const uint32_t ip = ntohl(reinterpret_cast<sockaddr_in*>(a->ai_addr)->sin_addr.s_addr);
        const uint32_t top = ip >> 24, b = (ip >> 16) & 255;
        if (top == 127 || (top == 169 && b == 254)) continue;
        if (top == 192 && b == 168) {  // le reseau de la box d'abord
            best = ip;
            break;
        }
        if (!best && isPrivate(ip)) best = ip;
    }
    freeaddrinfo(res);
    return best;
}

uint32_t vpnIp() {
    wsa();
    char host[256] = {};
    if (gethostname(host, sizeof host) != 0) return 0;
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    if (getaddrinfo(host, nullptr, &hints, &res) != 0) return 0;
    uint32_t found = 0;
    for (addrinfo* a = res; a && !found; a = a->ai_next) {
        const uint32_t ip = ntohl(reinterpret_cast<sockaddr_in*>(a->ai_addr)->sin_addr.s_addr);
        if ((ip >> 24) == 26 || (ip >> 24) == 25) found = ip;
    }
    freeaddrinfo(res);
    return found;
}

// ---------------------------------------------------------------------------------------------------------------
// Session
// ---------------------------------------------------------------------------------------------------------------
uint32_t Session::rand32() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

int Session::count() const {
    int n = 0;
    for (const Player& p : players_) n += p.used;
    return n;
}

static uintptr_t openSocket(uint16_t port, std::string* err) {
    wsa();
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        if (err) *err = "socket " + std::to_string(WSAGetLastError());
        return ~uintptr_t(0);
    }
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) {
        if (err) *err = "port " + std::to_string(port) + " busy (" + std::to_string(WSAGetLastError()) + ")";
        closesocket(s);
        return ~uintptr_t(0);
    }
    u_long nb = 1;
    ioctlsocket(s, FIONBIO, &nb);
    // Windows signale une erreur sur le prochain recvfrom quand un paquet precedent n'a trouve personne : a ignorer.
    BOOL off = FALSE;
    DWORD ret = 0;
    WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12) /* SIO_UDP_CONNRESET */, &off, sizeof off, nullptr, 0, &ret, nullptr, nullptr);
    return uintptr_t(s);
}

bool Session::host(uint16_t port, const std::string& name, uint8_t lead, std::string* err) {
    close();
    inbox_.clear();
    rng_ ^= uint32_t(tickMs() * 2654435761u) ^ GetCurrentProcessId() * 40503u;
    sock_ = openSocket(port, err);
    if (sock_ == ~uintptr_t(0)) return false;
    role_ = Role::Host;
    port_ = port;
    do token_ = rand32() & 0xFFFFFF; while (!token_);
    slot_ = 0;
    name_ = name;
    lead_ = lead;
    players_[0] = {true, name, lead, tickMs()};
    acceptJoins = true;
    return true;
}

bool Session::join(const Invite& to, const std::string& name, uint8_t lead, std::string* err) {
    close();
    inbox_.clear();
    rng_ ^= uint32_t(tickMs() * 2654435761u) ^ GetCurrentProcessId() * 40503u;
    sock_ = openSocket(0, err);  // port libre au hasard
    if (sock_ == ~uintptr_t(0)) return false;
    role_ = Role::Guest;
    target_ = to;
    token_ = to.token;
    slot_ = -1;
    name_ = name;
    lead_ = lead;
    joinSince_ = tickMs();
    helloAt_ = 0;
    peers_[0] = Peer{};
    peers_[0].ip = to.ip;
    peers_[0].port = to.port;
    return true;
}

void Session::close() {
    if (sock_ != ~uintptr_t(0)) {
        Writer w;
        w.u32(kMagic).u8(P_BYE).u32(token_).u8(uint8_t(slot_ < 0 ? 255 : slot_));
        for (int k = 0; k < 3; ++k)
            for (int i = 0; i < kMaxPlayers; ++i)
                if (peers_[i].ip && (role_ == Role::Guest ? i == 0 : players_[i].used && i != 0)) sendRaw(peers_[i].ip, peers_[i].port, w.b);
        closesocket(SOCKET(sock_));
    }
    sock_ = ~uintptr_t(0);
    role_ = Role::Off;
    slot_ = -1;
    token_ = 0;
    for (int i = 0; i < kMaxPlayers; ++i) players_[i] = Player{}, peers_[i] = Peer{};
}

void Session::sendRaw(uint32_t ip, uint16_t port, const std::vector<uint8_t>& pkt) {
    if (sock_ == ~uintptr_t(0)) return;
    if (dropRate > 0.f && float(rand32() % 10000) / 10000.f < dropRate) return;
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(ip);
    sendto(SOCKET(sock_), reinterpret_cast<const char*>(pkt.data()), int(pkt.size()), 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
}

int Session::slotOf(uint32_t ip, uint16_t port) const {
    for (int i = 0; i < kMaxPlayers; ++i)
        if (peers_[i].ip == ip && peers_[i].port == port && (role_ == Role::Guest ? i == 0 : players_[i].used)) return i;
    return -1;
}

void Session::poll(uint64_t now) {
    if (sock_ == ~uintptr_t(0)) return;
    uint8_t buf[2048];
    for (int k = 0; k < 256; ++k) {
        sockaddr_in from{};
        int len = sizeof from;
        const int n = recvfrom(SOCKET(sock_), reinterpret_cast<char*>(buf), sizeof buf, 0, reinterpret_cast<sockaddr*>(&from), &len);
        if (n <= 0) break;
        onPacket(ntohl(from.sin_addr.s_addr), ntohs(from.sin_port), buf, size_t(n), now);
        if (sock_ == ~uintptr_t(0)) return;
    }
    if (role_ == Role::Guest && slot_ < 0) {  // pas encore accepte : on redemande
        if (now - joinSince_ > kJoinTimeoutMs) {
            Event e{Event::Refused};
            const std::string why = "no answer";
            e.data.assign(why.begin(), why.end());
            close();
            inbox_.push_back(std::move(e));
            return;
        }
        if (!helloAt_ || now - helloAt_ >= kHelloEveryMs) {
            helloAt_ = now;
            Writer w;
            w.u32(kMagic).u8(P_HELLO).u32(kProtocol).u32(token_).u8(lead_).str(name_);
            sendRaw(target_.ip, target_.port, w.b);
        }
        return;
    }
    for (int i = 0; i < kMaxPlayers; ++i) {
        const bool live = role_ == Role::Guest ? i == 0 : (i != 0 && players_[i].used);
        if (live && peers_[i].lastHeard && now - peers_[i].lastHeard > kTimeoutMs) dropPeer(i, role_ == Role::Guest ? Event::Lost : Event::Leave);
    }
}

void Session::dropPeer(int slot, Event::Kind why) {
    Event e{why};
    e.from = slot;
    if (role_ == Role::Guest) {
        close();
    } else {
        players_[slot] = Player{};
        peers_[slot] = Peer{};
    }
    inbox_.push_back(std::move(e));
}

void Session::onPacket(uint32_t ip, uint16_t port, const uint8_t* d, size_t n, uint64_t now) {
    Reader r(d, n);
    if (r.u32() != kMagic) return;
    const uint8_t type = r.u8();
    if (role_ == Role::Host) {
        if (type == P_HELLO) {
            const uint32_t proto = r.u32(), tok = r.u32();
            const uint8_t lead = r.u8();
            std::string name = r.str();
            if (r.bad || (tok != token_ && tok != 0)) return;  // jeton 0 : rejoint par adresse IP
            auto refuse = [&](const std::string& why) {
                Writer w;
                w.u32(kMagic).u8(P_REFUSE).str(why);
                sendRaw(ip, port, w.b);
            };
            int slot = slotOf(ip, port);
            if (slot < 0) {
                if (proto != kProtocol) return refuse("version");
                if (!acceptJoins) return refuse(refuseText);
                for (int i = 1; i < kMaxPlayers && slot < 0; ++i)
                    if (!players_[i].used) slot = i;
                if (slot < 0) return refuse("full");
                if (name.empty()) name = "Player " + std::to_string(slot + 1);
                players_[slot] = {true, name, lead, now};
                peers_[slot] = Peer{};
                peers_[slot].ip = ip;
                peers_[slot].port = port;
                peers_[slot].lastHeard = now;
                Event e{Event::Join};
                e.from = slot;
                inbox_.push_back(std::move(e));
            }
            peers_[slot].lastHeard = now;
            Writer w;
            w.u32(kMagic).u8(P_WELCOME).u32(token_).u8(uint8_t(slot));
            sendRaw(ip, port, w.b);
            return;
        }
        const int slot = slotOf(ip, port);
        if (slot < 0) return;
        if (type == P_BYE) {
            if (r.u32() == token_) dropPeer(slot, Event::Leave);
            return;
        }
        if (type == P_DATA) {
            if (r.u32() != token_ || r.u8() != slot) return;
            onData(slot, d + r.i, n - r.i, now);
        }
        return;
    }
    if (role_ != Role::Guest) return;
    // Invite : seuls les paquets de l'hote comptent (meme adresse que le code, ou meme jeton)
    if (type == P_REFUSE) {
        if (ip != target_.ip || slot_ >= 0) return;
        Event e{Event::Refused};
        const std::string why = r.str();
        e.data.assign(why.begin(), why.end());
        close();
        inbox_.push_back(std::move(e));
        return;
    }
    if (type == P_WELCOME) {
        const uint32_t tok = r.u32();
        const uint8_t slot = r.u8();
        if (r.bad || slot == 0 || slot >= kMaxPlayers || (token_ && tok != token_)) return;
        if (slot_ < 0) {
            token_ = tok;
            slot_ = slot;
            peers_[0].ip = ip;  // l'hote peut repondre d'une autre adresse (NAT)
            peers_[0].port = port;
            peers_[0].lastHeard = now;
            Event e{Event::Connected};
            e.from = slot;
            inbox_.push_back(std::move(e));
        }
        return;
    }
    if (slot_ < 0) return;
    if (type == P_BYE) {
        if (r.u32() == token_ && r.u8() == 0) dropPeer(0, Event::Lost);
        return;
    }
    if (type == P_DATA) {
        if (r.u32() != token_ || r.u8() != 0) return;
        onData(0, d + r.i, n - r.i, now);
    }
}

void Session::onData(int slot, const uint8_t* d, size_t n, uint64_t now) {
    Peer& p = peers_[slot];
    p.lastHeard = now;
    if (role_ == Role::Host) players_[slot].lastHeard = now;
    Reader r(d, n);
    const uint32_t ack = r.u32();  // l'autre a tout recu avant ce numero
    while (!p.out.empty() && p.out.front().id < ack) p.out.pop_front();
    const uint8_t nrel = r.u8();
    for (int k = 0; k < nrel && !r.bad; ++k) {
        const uint32_t id = r.u32();
        const uint16_t len = r.u16();
        if (!r.need(len)) break;
        std::vector<uint8_t> msg(r.p + r.i, r.p + r.i + len);
        r.i += len;
        if (id < p.nextIn) continue;  // deja recu
        p.early[id] = std::move(msg);
    }
    while (!p.early.empty() && p.early.begin()->first == p.nextIn) {
        Event e{Event::Data};
        e.from = slot;
        e.data = std::move(p.early.begin()->second);
        p.early.erase(p.early.begin());
        ++p.nextIn;
        inbox_.push_back(std::move(e));
    }
    const uint16_t slen = r.u16();
    if (!r.bad && slen && r.need(slen)) {
        Event e{Event::State};
        e.from = slot;
        e.data.assign(r.p + r.i, r.p + r.i + slen);
        inbox_.push_back(std::move(e));
    }
}

void Session::sendReliable(int to, const std::vector<uint8_t>& msg) {
    if (msg.empty() || msg.size() > 1000) return;
    for (int i = 0; i < kMaxPlayers; ++i) {
        const bool live = role_ == Role::Guest ? (i == 0 && slot_ >= 0) : (i != 0 && players_[i].used);
        if (!live || (to >= 0 && role_ == Role::Host && to != i)) continue;
        Peer& p = peers_[i];
        p.out.push_back({p.nextOut++, msg, 0});
    }
}

void Session::sendState(int to, const std::vector<uint8_t>& msg) {
    if (msg.size() > 900) return;
    for (int i = 0; i < kMaxPlayers; ++i) {
        const bool live = role_ == Role::Guest ? (i == 0 && slot_ >= 0) : (i != 0 && players_[i].used);
        if (!live || (to >= 0 && role_ == Role::Host && to != i)) continue;
        peers_[i].state = msg;
        peers_[i].stateDirty = true;
    }
}

void Session::flushPeer(int slot, uint64_t now) {
    Peer& p = peers_[slot];
    for (int packets = 0; packets < 6; ++packets) {
        Writer w;
        w.u32(kMagic).u8(P_DATA).u32(token_).u8(uint8_t(slot_)).u32(p.nextIn);
        const size_t countAt = w.b.size();
        w.u8(0);
        int nrel = 0;
        for (Rel& m : p.out) {
            if (m.sentAt && now - m.sentAt < kResendMs) continue;
            if (w.b.size() + 6 + m.data.size() + 2 + (p.stateDirty ? p.state.size() : 0) > kMaxPacket && nrel) break;
            if (w.b.size() + 6 + m.data.size() > kMaxPacket) break;
            w.u32(m.id).u16(uint16_t(m.data.size()));
            w.b.insert(w.b.end(), m.data.begin(), m.data.end());
            m.sentAt = now;
            if (++nrel == 255) break;
        }
        w.b[countAt] = uint8_t(nrel);
        const bool withState = p.stateDirty && w.b.size() + 2 + p.state.size() <= kMaxPacket;
        if (withState) {
            w.u16(uint16_t(p.state.size()));
            w.b.insert(w.b.end(), p.state.begin(), p.state.end());
            p.stateDirty = false;
        } else {
            w.u16(0);
        }
        if (!nrel && !withState && p.lastSent && now - p.lastSent < kKeepAliveMs) return;
        sendRaw(p.ip, p.port, w.b);
        p.lastSent = now;
        bool more = false;
        for (const Rel& m : p.out) more = more || !m.sentAt || now - m.sentAt >= kResendMs;
        if (!more && !p.stateDirty) return;
    }
}

void Session::flush(uint64_t now) {
    if (sock_ == ~uintptr_t(0)) return;
    if (role_ == Role::Guest) {
        if (slot_ >= 0) flushPeer(0, now);
        return;
    }
    if (role_ == Role::Host)
        for (int i = 1; i < kMaxPlayers; ++i)
            if (players_[i].used) flushPeer(i, now);
}

std::vector<Event> Session::take() {
    std::vector<Event> v;
    v.swap(inbox_);
    return v;
}

// ---------------------------------------------------------------------------------------------------------------
// UPnP
// ---------------------------------------------------------------------------------------------------------------
namespace {

std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

struct Url {
    std::string host, path;
    uint16_t port = 80;
};
bool splitUrl(const std::string& url, Url* u) {
    const size_t p = url.find("://");
    if (p == std::string::npos) return false;
    std::string rest = url.substr(p + 3);
    const size_t slash = rest.find('/');
    std::string hp = slash == std::string::npos ? rest : rest.substr(0, slash);
    u->path = slash == std::string::npos ? "/" : rest.substr(slash);
    const size_t colon = hp.find(':');
    u->host = colon == std::string::npos ? hp : hp.substr(0, colon);
    u->port = colon == std::string::npos ? 80 : uint16_t(atoi(hp.c_str() + colon + 1));
    return !u->host.empty();
}

// HTTP sur le reseau local seulement (la box). Retourne le code HTTP, 0 si echec.
int http(const std::string& url, const char* verb, const std::string& body, const std::string& soapAction, std::string* out) {
    Url u;
    if (!splitUrl(url, &u)) return 0;
    uint32_t ip = 0;
    uint16_t unused = 0;
    if (!parseIp(u.host, &ip, &unused) || !isPrivate(ip)) return 0;  // jamais vers Internet
    HINTERNET s = WinHttpOpen(L"LeonidaUndead", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) return 0;
    WinHttpSetTimeouts(s, 2000, 2000, 2500, 2500);
    int code = 0;
    if (HINTERNET c = WinHttpConnect(s, widen(u.host).c_str(), u.port, 0)) {
        if (HINTERNET r = WinHttpOpenRequest(c, widen(verb).c_str(), widen(u.path).c_str(), nullptr, WINHTTP_NO_REFERER,
                                             WINHTTP_DEFAULT_ACCEPT_TYPES, 0)) {
            std::wstring hdr;
            if (!soapAction.empty())
                hdr = L"Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + widen(soapAction) + L"\"\r\n";
            const BOOL sent = WinHttpSendRequest(r, hdr.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : hdr.c_str(), DWORD(-1),
                                                 body.empty() ? WINHTTP_NO_REQUEST_DATA : LPVOID(body.data()), DWORD(body.size()),
                                                 DWORD(body.size()), 0);
            if (sent && WinHttpReceiveResponse(r, nullptr)) {
                DWORD st = 0, sz = sizeof st;
                WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &sz, nullptr);
                code = int(st);
                char buf[4096];
                DWORD got = 0;
                while (WinHttpReadData(r, buf, sizeof buf, &got) && got && out->size() < 512 * 1024) out->append(buf, got);
            }
            WinHttpCloseHandle(r);
        }
        WinHttpCloseHandle(c);
    }
    WinHttpCloseHandle(s);
    return code;
}

std::string lower(std::string s) {
    for (char& c : s) c = char(tolower(uint8_t(c)));
    return s;
}

std::string tagValue(const std::string& xml, const std::string& tag, size_t from = 0, size_t to = std::string::npos) {
    const std::string lx = lower(xml), lt = lower(tag);
    size_t a = lx.find("<" + lt + ">", from);
    if (a == std::string::npos || (to != std::string::npos && a > to)) {
        // balise avec prefixe d'espace de noms (<m:NewExternalIPAddress>)
        a = lx.find(":" + lt + ">", from);
        if (a == std::string::npos || (to != std::string::npos && a > to)) return {};
        a = lx.rfind('<', a);
    }
    a = lx.find('>', a) + 1;
    const size_t b = lx.find("</", a);
    if (b == std::string::npos) return {};
    std::string v = xml.substr(a, b - a);
    while (!v.empty() && isspace(uint8_t(v.back()))) v.pop_back();
    while (!v.empty() && isspace(uint8_t(v.front()))) v.erase(v.begin());
    return v;
}

std::string soap(const std::string& control, const std::string& service, const std::string& action, const std::string& args,
                 int* code) {
    const std::string body =
        "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
        "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:" + action + " xmlns:u=\"" + service + "\">" + args +
        "</u:" + action + "></s:Body></s:Envelope>\r\n";
    std::string out;
    *code = http(control, "POST", body, service + "#" + action, &out);
    return out;
}

}  // namespace

void Upnp::start(uint16_t p) {
    if (state == State::Working) return;
    if (th_.joinable()) th_.join();
    port = p;
    state = State::Working;
    th_ = std::thread([this] { run(); });
}

void Upnp::run() {
    std::string l;
    auto done = [&](State s) {
        std::lock_guard<std::mutex> g(mu_);
        log = l;
        state = s;
    };
    wsa();
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return done(State::Failed);
    DWORD to = 300;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&to), sizeof to);
    sockaddr_in m{};
    m.sin_family = AF_INET;
    m.sin_port = htons(1900);
    inet_pton(AF_INET, "239.255.255.250", &m.sin_addr);
    const char* kinds[] = {"urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
                           "urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1"};
    std::vector<std::string> where;
    const uint64_t until = tickMs() + 3000;
    uint64_t nextAsk = 0;
    while (tickMs() < until) {
        if (tickMs() >= nextAsk) {
            nextAsk = tickMs() + 1000;
            for (const char* k : kinds) {
                const std::string q = std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: ") + k + "\r\n\r\n";
                sendto(s, q.c_str(), int(q.size()), 0, reinterpret_cast<sockaddr*>(&m), sizeof m);
            }
        }
        char buf[2048];
        sockaddr_in from{};
        int fl = sizeof from;
        const int n = recvfrom(s, buf, sizeof buf - 1, 0, reinterpret_cast<sockaddr*>(&from), &fl);
        if (n <= 0) continue;
        buf[n] = 0;
        const std::string resp(buf), lr = lower(resp);
        const size_t a = lr.find("\nlocation:");
        if (a == std::string::npos) continue;
        size_t b = resp.find_first_not_of(" \t", a + 10);
        const size_t e = resp.find_first_of("\r\n", b);
        const std::string loc = resp.substr(b, e - b);
        if (std::find(where.begin(), where.end(), loc) == where.end()) where.push_back(loc);
        if (where.size() >= 4) break;
    }
    closesocket(s);
    if (where.empty()) {
        l += "aucune box UPnP n'a repondu (UPnP desactive sur la box ?)";
        return done(State::Failed);
    }
    for (const std::string& loc : where) {
        std::string xml;
        if (http(loc, "GET", "", "", &xml) != 200) {
            l += "description illisible : " + loc + " ; ";
            continue;
        }
        const std::string lx = lower(xml);
        for (const char* svc : {"urn:schemas-upnp-org:service:wanipconnection:", "urn:schemas-upnp-org:service:wanpppconnection:"}) {
            size_t at = lx.find(svc);
            if (at == std::string::npos) continue;
            const size_t blockEnd = lx.find("</service>", at);
            const size_t blockStart = lx.rfind("<service>", at);
            std::string type = tagValue(xml, "serviceType", blockStart, blockEnd);
            std::string ctl = tagValue(xml, "controlURL", at, blockEnd);
            if (type.empty() || ctl.empty()) continue;
            if (ctl.find("://") == std::string::npos) {
                std::string base = tagValue(xml, "URLBase");
                if (base.empty()) {
                    Url u;
                    splitUrl(loc, &u);
                    base = "http://" + u.host + ":" + std::to_string(u.port);
                }
                while (!base.empty() && base.back() == '/') base.pop_back();
                ctl = base + (ctl[0] == '/' ? "" : "/") + ctl;
            }
            // Adresse de ce PC vue de la box : celle de l'interface qui la joint.
            Url cu;
            splitUrl(ctl, &cu);
            uint32_t routerIp = 0;
            uint16_t unused = 0;
            parseIp(cu.host, &routerIp, &unused);
            uint32_t mine = 0;
            SOCKET t = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (t != INVALID_SOCKET) {
                sockaddr_in ra{};
                ra.sin_family = AF_INET;
                ra.sin_port = htons(cu.port);
                ra.sin_addr.s_addr = htonl(routerIp);
                if (connect(t, reinterpret_cast<sockaddr*>(&ra), sizeof ra) == 0) {  // UDP : rien n'est envoye
                    sockaddr_in me{};
                    int ml = sizeof me;
                    if (getsockname(t, reinterpret_cast<sockaddr*>(&me), &ml) == 0) mine = ntohl(me.sin_addr.s_addr);
                }
                closesocket(t);
            }
            if (!mine) mine = net::localIp();
            int code = 0;
            const std::string pstr = std::to_string(port);
            std::string args = "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + pstr +
                               "</NewExternalPort><NewProtocol>UDP</NewProtocol><NewInternalPort>" + pstr +
                               "</NewInternalPort><NewInternalClient>" + ipText(mine) +
                               "</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>Leonida Undead</NewPortMappingDescription><NewLeaseDuration>";
            soap(ctl, type, "AddPortMapping", args + "0</NewLeaseDuration>", &code);
            if (code != 200) soap(ctl, type, "AddPortMapping", args + "7200</NewLeaseDuration>", &code);  // box qui refuse un bail illimite
            if (code != 200) {
                l += "la box refuse d'ouvrir le port " + pstr + " (HTTP " + std::to_string(code) + ") ; ";
                continue;
            }
            const std::string ext = tagValue(soap(ctl, type, "GetExternalIPAddress", "", &code), "NewExternalIPAddress");
            uint32_t extIp = 0;
            parseIp(ext, &extIp, &unused);
            {
                std::lock_guard<std::mutex> g(mu_);
                control = ctl;
                service = type;
                externalIp = extIp;
                localIp = mine;
            }
            l += "port UDP " + pstr + " ouvert sur la box vers " + ipText(mine) + ", IP publique " + (extIp ? ipText(extIp) : "inconnue");
            if (extIp && isPrivate(extIp)) l += " (adresse privee : box derriere une autre box ou CGNAT, la partie ne sera pas joignable depuis Internet)";
            return done(State::Open);
        }
    }
    if (l.empty()) l = "aucun service WANIPConnection dans la box";
    done(State::Failed);
}

void Upnp::stop() {
    if (th_.joinable()) th_.join();
    std::string ctl, svc;
    {
        std::lock_guard<std::mutex> g(mu_);
        ctl = control;
        svc = service;
        control.clear();
    }
    if (state == State::Open && !ctl.empty()) {
        int code = 0;
        soap(ctl, svc, "DeletePortMapping",
             "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(port) + "</NewExternalPort><NewProtocol>UDP</NewProtocol>", &code);
    }
    state = State::Idle;
}

Upnp::~Upnp() {
    if (th_.joinable()) th_.join();
}

}  // namespace net
