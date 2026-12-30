// Test hors du jeu du reseau de la coop (src\net.cpp) : un hote et des invites dans le meme processus, sur
// 127.0.0.1, avec des paquets perdus expres. build.bat le compile en build\nettest.exe.
//   nettest           tous les tests
//   nettest upnp      essaie aussi d'ouvrir le port sur la box (puis le referme)
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/net.h"

static int g_fail = 0;
#define CHECK(c, ...) do { if (!(c)) { ++g_fail; printf("ECHEC %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void pump(std::vector<net::Session*> s, int ms, std::vector<std::vector<net::Event>>* got) {
    const uint64_t until = GetTickCount64() + ms;
    while (GetTickCount64() < until) {
        for (size_t i = 0; i < s.size(); ++i) {
            s[i]->poll(GetTickCount64());
            for (auto& e : s[i]->take()) (*got)[i].push_back(std::move(e));
            s[i]->flush(GetTickCount64());
        }
        Sleep(2);
    }
}

int main(int argc, char** argv) {
    // 1. Code d'invitation
    for (uint32_t k = 0; k < 2000; ++k) {
        net::Invite a{0x5D000000u + k * 7919u, uint16_t(1000 + k * 31), (k * 2654435761u) & 0xFFFFFF}, b;
        const std::string code = net::encodeInvite(a);
        CHECK(code.size() == 19, "taille du code %s", code.c_str());
        CHECK(net::decodeInvite(code, &b) && b.ip == a.ip && b.port == a.port && b.token == a.token, "aller-retour %s", code.c_str());
        std::string low = code;
        for (char& c : low) c = char(tolower(c));
        CHECK(net::decodeInvite(low, &b) && b.ip == a.ip, "minuscules %s", low.c_str());
        std::string typo = code;
        typo[2] = typo[2] == 'A' ? 'B' : 'A';
        if (net::decodeInvite(typo, &b)) CHECK(!(b.ip == a.ip && b.port == a.port && b.token == a.token), "faute non vue");
    }
    net::Invite ex{(81u << 24) | (64u << 16) | (12u << 8) | 200u, net::kDefaultPort, 0xABCDEF}, b2;
    printf("exemple de code : %s\n", net::encodeInvite(ex).c_str());
    CHECK(net::decodeInvite("192.168.1.20", &b2) && b2.ip == 0xC0A80114u && b2.port == net::kDefaultPort, "IP seule");
    CHECK(net::decodeInvite("10.0.0.5:4000", &b2) && b2.port == 4000, "IP:port");
    CHECK(!net::decodeInvite("pas un code", &b2), "texte au hasard accepte");

    // 2. Partie a 4 avec 20 % de paquets perdus
    const uint16_t port = 27499;
    net::Session h, g[4];
    std::string err;
    CHECK(h.host(port, "Hote", 0, &err), "hote : %s", err.c_str());
    h.dropRate = 0.2f;
    net::Invite inv{0x7F000001u, port, h.token()};
    const std::string code = net::encodeInvite(inv);
    net::Invite back;
    CHECK(net::decodeInvite(code, &back), "code de l'hote");
    for (int i = 0; i < 3; ++i) {
        CHECK(g[i].join(back, "Ami" + std::to_string(i + 1), uint8_t(i & 1), &err), "invite %d : %s", i, err.c_str());
        g[i].dropRate = 0.2f;
    }
    std::vector<std::vector<net::Event>> got(4);
    // Un paquet sur cinq est perdu : 1,5 s ne suffisait pas toujours, et la suite lit la place -1.
    for (int k = 0; k < 20 && !(h.count() == 4 && g[0].connected() && g[1].connected() && g[2].connected()); ++k) pump({&h, &g[0], &g[1], &g[2]}, 500, &got);
    int joins = 0;
    for (auto& e : got[0]) joins += e.kind == net::Event::Join;
    CHECK(joins == 3, "3 arrivees attendues, %d", joins);
    for (int i = 0; i < 3; ++i) CHECK(g[i].connected() && g[i].mySlot() >= 1, "invite %d pas connecte", i);
    CHECK(h.count() == 4, "4 joueurs attendus, %d", h.count());
    CHECK(h.player(g[1].mySlot()).name == "Ami2", "nom recu : %s", h.player(g[1].mySlot()).name.c_str());

    // 5e joueur : refuse (plein)
    got.assign(5, {});
    CHECK(g[3].join(back, "Trop", 0, &err), "5e : %s", err.c_str());
    pump({&h, &g[0], &g[1], &g[2], &g[3]}, 800, &got);
    bool refused = false;
    for (auto& e : got[4]) refused = refused || (e.kind == net::Event::Refused && std::string(e.data.begin(), e.data.end()) == "full");
    CHECK(refused, "le 5e aurait du etre refuse (plein)");

    // Mauvais jeton : ignore
    net::Session bad;
    net::Invite wrong = back;
    wrong.token ^= 0x111;
    bad.join(wrong, "Intrus", 0, &err);
    got.assign(5, {});
    pump({&h, &bad}, 600, &got);
    CHECK(h.count() == 4, "un mauvais jeton a ete accepte");
    bad.close();

    // 3. 400 evenements dans chaque sens, dans l'ordre, malgre les pertes ; etats
    got.assign(4, {});
    for (int k = 0; k < 400; ++k) {
        net::Writer w;
        w.u32(uint32_t(k)).str("evenement");
        h.sendReliable(-1, w.b);
        for (int i = 0; i < 3; ++i) {
            net::Writer x;
            x.u32(uint32_t(k)).u8(uint8_t(i));
            g[i].sendReliable(0, x.b);
        }
    }
    for (int k = 0; k < 60; ++k) {
        net::Writer s;
        s.u32(uint32_t(k));
        h.sendState(-1, s.b);
        for (int i = 0; i < 3; ++i) g[i].sendState(0, s.b);
        pump({&h, &g[0], &g[1], &g[2]}, 33, &got);
    }
    pump({&h, &g[0], &g[1], &g[2]}, 3000, &got);
    for (int i = 0; i < 3; ++i) {
        uint32_t next = 0;
        int states = 0;
        bool order = true;
        for (auto& e : got[i + 1]) {
            if (e.kind == net::Event::State) ++states;
            if (e.kind != net::Event::Data) continue;
            net::Reader r(e.data);
            const uint32_t v = r.u32();
            order = order && v == next;
            ++next;
        }
        CHECK(order && next == 400, "invite %d : %u evenements recus dans l'ordre (attendu 400)", i, next);
        CHECK(states > 20, "invite %d : %d etats seulement", i, states);
    }
    uint32_t from[4] = {};
    bool order = true;
    for (auto& e : got[0]) {
        if (e.kind != net::Event::Data) continue;
        net::Reader r(e.data);
        const uint32_t v = r.u32();
        order = order && v == from[e.from];
        ++from[e.from];
    }
    CHECK(order && from[1] == 400 && from[2] == 400 && from[3] == 400, "hote : %u/%u/%u evenements", from[1], from[2], from[3]);

    // 4. Un invite s'en va : l'hote le voit ; l'hote ferme : les invites le voient
    got.assign(4, {});
    const int leaving = g[2].mySlot();
    g[2].close();
    pump({&h, &g[0], &g[1]}, 600, &got);
    bool left = false;
    for (auto& e : got[0]) left = left || (e.kind == net::Event::Leave && e.from == leaving);
    CHECK(left && h.count() == 3, "depart pas vu (%d joueurs)", h.count());
    h.dropRate = 0;
    h.close();
    got.assign(2, {});
    pump({&g[0], &g[1]}, 600, &got);
    for (int i = 0; i < 2; ++i) {
        bool lost = false;
        for (auto& e : got[i]) lost = lost || e.kind == net::Event::Lost;
        CHECK(lost && !g[i].connected(), "invite %d n'a pas vu l'hote partir", i);
    }

    // 5. Hote qui ne repond pas : abandon apres 10 s
    net::Session alone;
    alone.join(net::Invite{0x7F000001u, 27498, 0x123456}, "Seul", 0, &err);
    got.assign(1, {});
    pump({&alone}, 10500, &got);
    bool noAnswer = false;
    for (auto& e : got[0]) noAnswer = noAnswer || e.kind == net::Event::Refused;
    CHECK(noAnswer, "pas d'abandon sans reponse");

    printf("adresse locale : %s\n", net::ipText(net::localIp()).c_str());

    // 6. Par l'adresse Radmin VPN (si le PC en a une) : code, puis « IP:port » tape a la main (jeton 0)
    if (const uint32_t vip = net::vpnIp()) {
        printf("adresse Radmin VPN : %s\n", net::ipText(vip).c_str());
        net::Session vh, vg, vt;
        CHECK(vh.host(27496, "Hote", 0, &err), "hote VPN : %s", err.c_str());
        CHECK(vg.join(net::Invite{vip, 27496, vh.token()}, "Ami", 1, &err), "invite VPN : %s", err.c_str());
        net::Invite typed;
        CHECK(net::decodeInvite(net::ipText(vip) + ":27496", &typed) && typed.token == 0, "IP:port VPN");
        CHECK(vt.join(typed, "Ami2", 0, &err), "invite VPN tape : %s", err.c_str());
        got.assign(3, {});
        pump({&vh, &vg, &vt}, 1500, &got);
        CHECK(vg.connected() && vt.connected() && vh.count() == 3, "pas connecte par Radmin VPN (%d joueurs)", vh.count());
        vg.close(), vt.close(), vh.close();
    } else {
        printf("pas d'adresse Radmin VPN sur ce PC : test saute\n");
    }
    if (argc > 1 && strcmp(argv[1], "upnp") == 0) {
        net::Upnp u;
        u.start(27497);
        while (u.state == net::Upnp::State::Working) Sleep(50);
        printf("UPnP : %s\n  %s\n", u.state == net::Upnp::State::Open ? "ouvert" : "echec", u.log.c_str());
        u.stop();
        printf("UPnP : port referme\n");
    }
    printf(g_fail ? "%d ECHEC(S)\n" : "TOUT EST BON\n", g_fail);
    return g_fail ? 1 : 0;
}
