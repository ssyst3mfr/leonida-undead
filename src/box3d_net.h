// Boite mystere 3D : messages de la coop. L'hote fait foi. Aucun appel au jeu ici (tools\box3dnettest.cpp le teste).
//
//   invite -> hote   M_BOX_BUY   numero de demande, dernier serial connu
//   invite -> hote   M_BOX_TAKE  serial
//   hote -> tous     M_BOX_STATE etat complet, a chaque changement
//   hote -> invite   M_BOX_NO    numero de demande (0 = une prise), raison, manche
//
// Argent : chaque joueur tient le sien. L'invite met le prix de cote en envoyant sa demande (Client::buy), donc il ne
// peut pas le depenser ailleurs en attendant. L'etat qui porte sa demande la confirme ; un refus la rend, une seule fois.
// Pas de delai d'expiration : les messages sont fiables, donc une reponse arrive ou la connexion est perdue (partie finie).
#pragma once
#include <cstdint>
#include <vector>

#include "box3d_api.h"
#include "net.h"

namespace box3d {

// Suite de coop::Msg (M_INFO = 10).
enum BoxMsg : uint8_t { M_BOX_BUY = 11, M_BOX_TAKE = 12, M_BOX_STATE = 13, M_BOX_NO = 14 };

enum class No : uint8_t {
    Ok = 0,
    Busy = 1,    // un tirage est en cours
    Round = 2,   // pas avant la manche `round`
    Far = 3,     // trop loin, a terre, ou hors partie
    Stale = 4,   // demande faite avant un changement que le joueur n'avait pas vu
    NoBox = 5,   // pas de boite dans cette zone
    Late = 6,    // prise : l'arme n'est plus la
    NotYours = 7,
};

constexpr int kPicks = 12;                // taille de kBox
constexpr uint32_t kMaxAge = 60000;       // ms
constexpr int kMaxRound = 1000000;
constexpr uint32_t kTakeGraceMs = 400;    // prise envoyee juste avant la fermeture : encore acceptee

struct BuyMsg { uint32_t req = 0, serial = 0; };
struct TakeMsg { uint32_t serial = 0; };
struct StateMsg { State s; uint32_t req = 0; };  // req : demande de l'acheteur invite, 0 si l'hote a achete
struct NoMsg { uint32_t req = 0; No why = No::Ok; int round = 0; };

inline uint32_t ageOf(const State& s, uint64_t now) {
    const uint64_t a = now > s.phaseAt ? now - s.phaseAt : 0;
    return uint32_t(a < kMaxAge ? a : kMaxAge);
}

inline std::vector<uint8_t> encode(const BuyMsg& m) {
    net::Writer w;
    w.u8(M_BOX_BUY).u32(m.req).u32(m.serial);
    return w.b;
}
inline std::vector<uint8_t> encode(const TakeMsg& m) {
    net::Writer w;
    w.u8(M_BOX_TAKE).u32(m.serial);
    return w.b;
}
inline std::vector<uint8_t> encode(const NoMsg& m) {
    net::Writer w;
    w.u8(M_BOX_NO).u32(m.req).u8(uint8_t(m.why)).i32(m.round);
    return w.b;
}
inline std::vector<uint8_t> encode(const StateMsg& m, uint64_t now) {
    net::Writer w;
    w.u8(M_BOX_STATE).u8(uint8_t(m.s.phase)).u8(m.s.buyer).u8(m.s.pick).u8(m.s.taken);
    w.u32(m.s.seed).u32(m.s.serial).i32(m.s.nextRound).u32(ageOf(m.s, now)).u32(m.req);
    return w.b;
}

// Lecture : faux si le type, la taille exacte ou une valeur ne va pas. OUT n'est alors pas touche.
inline bool decode(const std::vector<uint8_t>& d, BuyMsg* out) {
    net::Reader r(d);
    if (r.u8() != M_BOX_BUY) return false;
    BuyMsg m;
    m.req = r.u32(), m.serial = r.u32();
    if (r.bad || !r.done() || !m.req) return false;
    *out = m;
    return true;
}
inline bool decode(const std::vector<uint8_t>& d, TakeMsg* out) {
    net::Reader r(d);
    if (r.u8() != M_BOX_TAKE) return false;
    TakeMsg m;
    m.serial = r.u32();
    if (r.bad || !r.done()) return false;
    *out = m;
    return true;
}
inline bool decode(const std::vector<uint8_t>& d, NoMsg* out) {
    net::Reader r(d);
    if (r.u8() != M_BOX_NO) return false;
    NoMsg m;
    m.req = r.u32();
    const uint8_t why = r.u8();
    m.round = r.i32();
    if (r.bad || !r.done() || why < uint8_t(No::Busy) || why > uint8_t(No::NotYours) || m.round < 0 || m.round > kMaxRound) return false;
    m.why = No(why);
    *out = m;
    return true;
}
inline bool decode(const std::vector<uint8_t>& d, uint64_t now, StateMsg* out) {
    net::Reader r(d);
    if (r.u8() != M_BOX_STATE) return false;
    StateMsg m;
    const uint8_t phase = r.u8();
    m.s.buyer = r.u8(), m.s.pick = r.u8(), m.s.taken = r.u8();
    m.s.seed = r.u32(), m.s.serial = r.u32(), m.s.nextRound = r.i32();
    const uint32_t age = r.u32();
    m.req = r.u32();
    if (r.bad || !r.done() || phase > uint8_t(Phase::Closing) || m.s.buyer >= net::kMaxPlayers || m.s.pick >= kPicks || m.s.taken > 1 ||
        m.s.nextRound < 0 || m.s.nextRound > kMaxRound || age > kMaxAge)
        return false;
    m.s.phase = Phase(phase);
    if (m.s.taken && (m.s.phase == Phase::Rolling || m.s.phase == Phase::Offer)) return false;
    m.s.phaseAt = now > age ? now - age : 0;
    *out = m;
    return true;
}

// Ordre dans un meme tirage : defile, offerte, se ferme, se ferme avec l'arme prise, fermee.
inline int rankOf(const State& s) {
    switch (s.phase) {
    case Phase::Rolling: return 0;
    case Phase::Offer: return 1;
    case Phase::Closing: return s.taken ? 3 : 2;
    default: return 4;
    }
}
inline bool newer(const State& a, const State& b) {
    const int32_t d = int32_t(a.serial - b.serial);
    return d != 0 ? d > 0 : rankOf(a) > rankOf(b);
}

// ---- Hote ----
class Host {
public:
    uint32_t req = 0;  // demande qui a ouvert le tirage en cours (0 : l'hote)

    // Debut de partie : boite fermee, serial +1 pour que les demandes de la partie d'avant soient refusees.
    // Envoyer l'etat a tous juste apres M_START.
    void newGame(State& s, uint64_t now) {
        const uint32_t next = s.serial + 1;
        s = State{};
        s.serial = next;
        s.phaseAt = now;
        req = 0;
    }

    struct View { bool box = false, near = false; int round = 0; };  // near : a portee, debout, partie en cours

    // Demande d'un invite. Rend Ok : ouvrir le tirage (serial +1, buyer = from), puis envoyer l'etat.
    // *dup : demande deja traitee, ne rien faire ni repondre.
    No buy(const State& s, int from, const BuyMsg& m, const View& v, bool* dup) {
        *dup = false;
        if (from <= 0 || from >= net::kMaxPlayers || int32_t(m.req - last_[from]) <= 0) {
            *dup = true;
            return No::Ok;
        }
        last_[from] = m.req;
        const No why = canBuy(s, v);
        if (why != No::Ok) return why;
        if (m.serial != s.serial) return No::Stale;
        req = m.req;
        return No::Ok;
    }
    // Memes regles pour l'achat de l'hote lui-meme (mettre req a 0 avant d'ouvrir).
    static No canBuy(const State& s, const View& v) {
        if (!v.box) return No::NoBox;
        if (s.phase != Phase::Closed) return No::Busy;
        if (v.round < s.nextRound) return No::Round;
        return v.near ? No::Ok : No::Far;
    }
    // Prise, par un invite ou par l'hote. Ok : l'etat a change, l'envoyer a tous.
    static No take(State& s, int from, uint32_t serial, uint64_t now, bool* dup) {
        *dup = false;
        if (serial != s.serial) return No::Late;
        if (from != int(s.buyer)) return No::NotYours;
        if (s.taken) {
            *dup = true;
            return No::Ok;
        }
        const bool grace = s.phase == Phase::Closing && ageOf(s, now) <= kTakeGraceMs;
        if (s.phase != Phase::Offer && !grace) return No::Late;
        if (!grace) s.phaseAt = now;  // le couvercle deja en mouvement ne repart pas
        s.phase = Phase::Closing;
        s.taken = 1;
        return No::Ok;
    }
    // Un joueur part. Vrai : c'etait l'acheteur, la boite se referme, envoyer l'etat.
    bool left(State& s, int slot, uint64_t now) {
        if (slot > 0 && slot < net::kMaxPlayers) last_[slot] = 0;  // la place peut resservir
        if (int(s.buyer) != slot || (s.phase != Phase::Rolling && s.phase != Phase::Offer)) return false;
        s.phase = Phase::Closing;
        s.phaseAt = now;
        return true;
    }

private:
    uint32_t last_[net::kMaxPlayers] = {};
};

// ---- Invite (son argent, ses demandes) ----
class Client {
public:
    // Connexion a un hote, ou connexion perdue.
    void reset() { *this = Client{}; }
    // Debut de partie (M_START), et fin : l'argent repart de zero, il n'y a rien a rendre.
    void newGame() { pending_ = 0, held_ = 0, askedTake_ = 0; }

    bool waiting() const { return pending_ != 0; }

    // Met le prix de cote et remplit la demande. Faux : deja une demande en attente, ou pas assez d'argent.
    bool buy(const State& s, int price, int* money, BuyMsg* out) {
        if (pending_ || price < 0 || *money < price) return false;
        *money -= price;
        held_ = price;
        if (!++nextReq_) ++nextReq_;
        pending_ = nextReq_;
        *out = {pending_, s.serial};
        return true;
    }
    // Une seule demande de prise par tirage.
    bool take(const State& s, int me, TakeMsg* out) {
        if (s.phase != Phase::Offer || int(s.buyer) != me || askedTake_ == s.serial) return false;
        askedTake_ = s.serial;
        out->serial = s.serial;
        return true;
    }
    // Etat recu. Faux : ancien ou en double, rien n'a change. *paid : mon achat est confirme.
    bool state(State& s, const StateMsg& m, int me, bool* paid) {
        *paid = false;
        if (have_ && !newer(m.s, s)) return false;
        have_ = true;
        s = m.s;
        if (pending_ && int(m.s.buyer) == me && m.req == pending_) {
            pending_ = 0, held_ = 0;
            *paid = true;
        }
        return true;
    }
    // Refus recu : rend l'argent mis de cote. Faux : ne concerne pas la demande en cours, ne rien afficher.
    bool refused(const NoMsg& m, int* money) {
        if (!m.req) return true;  // une prise : rien a rendre
        if (m.req != pending_) return false;
        *money += held_;
        pending_ = 0, held_ = 0;
        return true;
    }

private:
    uint32_t nextReq_ = 0, pending_ = 0, askedTake_ = 0;
    int held_ = 0;
    bool have_ = false;
};

// Hote et invites : vrai une seule fois par tirage, chez celui qui doit recevoir l'arme.
class Grant {
public:
    bool due(const State& s, int me) {
        if (!s.taken || int(s.buyer) != me || (any_ && done_ == s.serial)) return false;
        any_ = true;
        done_ = s.serial;
        return true;
    }
    void reset() { *this = Grant{}; }

private:
    uint32_t done_ = 0;
    bool any_ = false;
};

}  // namespace box3d
