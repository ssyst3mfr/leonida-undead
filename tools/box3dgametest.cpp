// Boite mystere 3D : le vrai code du mod (zombie.cpp), avec un faux jeu et une position inventee.
// Solo, puis coop avec un vrai invite en reseau local.
#define BOX3D_GAMETEST
#define wmain menutest_main
#include <filesystem>
#include <set>
#include "menutest.cpp"
#undef wmain

namespace {
uint64_t g_id;
std::vector<uint64_t> g_args;
std::unordered_map<uint64_t, int> g_calls;
Vector3 g_mePos{0, 0, 0}, g_lidAt, g_lidRot;
bool g_exists = true;
std::unordered_map<uint64_t, bool> g_visible;  // objet -> affiche
std::unordered_map<uint64_t, Vector3> g_at;
uint64_t g_gone = 0;                            // objet efface par le jeu
int g_fail = 0, g_count = 0;
void check(bool ok, const char* what) {
    ++g_count;
    if (!ok) ++g_fail, printf("RATE : %s\n", what);
}
}  // namespace
VH_API void nativeInit(uint64_t id) { g_id = id, g_args.clear(); }
VH_API void nativePush64(uint64_t v) { g_args.push_back(v); }
VH_API uint64_t* nativeCall() {
    static uint64_t r[16];
    memset(r, 0, sizeof r);
    ++g_calls[g_id];
    if (g_id == id::PLAYER_PED_ID) r[0] = r[1] = 1;
    else if (g_id == id::DOES_ENTITY_EXIST) r[0] = g_exists && !(g_gone && !g_args.empty() && g_args[0] == g_gone);
    else if (g_id == id::SET_ENTITY_VISIBLE && g_args.size() > 2) g_visible[g_args[0]] = (g_args[2] & 0xFF) != 0;
    else if (g_id == id::GET_ENTITY_COORDS) memcpy(r, &g_mePos, sizeof g_mePos);
    else if (g_id == id::SET_ENTITY_COORDS_NO_OFFSET && g_args.size() > 4) {
        memcpy(&g_at[g_args[0]], &g_args[2], sizeof(Vector3));
        if (g_args[0] == 3) memcpy(&g_lidAt, &g_args[2], sizeof g_lidAt);
    }
    else if (g_id == id::SET_ENTITY_ROTATION && g_args.size() > 4 && g_args[0] == 3) memcpy(&g_lidRot, &g_args[2], sizeof g_lidRot);
    return r;
}

namespace {
using BP = box3d::Phase;
void wait(uint32_t ms) { boxw::st.phaseAt -= ms; }  // le temps passe d'un coup
size_t gifts() { const size_t n = g_jobs.size(); g_jobs.clear(); return n; }

void setBox(const box3d::Spot* s) {
    boxw::reset();
    boxw::spot = s;
    boxw::ready = true;
    boxw::base.a = boxw::base.b = 2, boxw::lid.a = boxw::lid.b = 3;
    g_jobs.clear();
}

void solo(const box3d::Spot& s) {
    setBox(&s);
    g_phase = ::Phase::Wave, g_round = 3, g_money = 1000;
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 1000, "pas assez d'argent : rien");
    g_money = 4000;
    g_mePos = {50, 0, 0};
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 4000, "trop loin : rien");
    g_mePos = {0, -1.4f, 0};
    boxw::frame(now());
    check(std::fabs(g_lidRot.x) < 0.012f, "couvercle ferme au repos");
    boxw::use();
    check(boxw::st.phase == BP::Rolling && g_money == 2500, "achat : 1500 retires une fois");
    boxw::use();
    check(g_money == 2500, "touche repetee : pas de second paiement");
    wait(5000);
    boxw::frame(now());
    check(g_lidRot.x < -1.2f, "couvercle ouvert pendant le tirage");
    check(gifts() == 0, "pas d'arme avant la touche");
    wait(1300);
    boxw::frame(now());
    check(boxw::st.phase == BP::Offer, "arme offerte");
    boxw::use();
    boxw::use();
    check(gifts() == 1 && boxw::st.taken, "arme donnee une seule fois");
    wait(1000);
    boxw::frame(now());
    check(boxw::st.phase == BP::Closed, "boite refermee");
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 2500, "pas avant 5 manches");
    g_round = 8;
    boxw::use();
    check(boxw::st.phase == BP::Rolling && g_money == 1000, "de nouveau a la manche 8");
    wait(6300), boxw::frame(now());
    wait(12100), boxw::frame(now());
    check(boxw::st.phase == BP::Closing && !boxw::st.taken && gifts() == 0, "pas prise a temps : perdue");
    wait(1000), boxw::frame(now());
    g_exists = false;
    boxw::frame(now());
    g_exists = true;
    check(!boxw::inWorld() && g_jobs.size() == 1 && boxw::st.nextRound == 13, "boite effacee par le jeu : reposee, meme delai");
    boxw::use();
    check(boxw::st.phase == BP::Closed && g_money == 1000, "boite absente : pas d'achat");
    boxw::end();
    check(!boxw::base.valid() && !boxw::lid.valid(), "arret : plus aucun objet");
    g_jobs.clear();
}

// Son du paiement : boite_musique.wav si le joueur l'a, sinon le notre.
void musicTest() {
    namespace fs = std::filesystem;
    const auto over = fs::copy_options::overwrite_existing;
    const std::wstring keep = g_dir;
    const fs::path root = fs::current_path(), src = root / "assets" / "sons";
    const auto load = [&](const char* name, bool music) {
        const fs::path dir = root / "build" / name, sons = dir / "ZombieMode" / "sons";
        fs::create_directories(sons);
        fs::copy_file(src / "boite_ouverture.wav", sons / "boite_ouverture.wav", over);
        if (music) fs::copy_file(src / "boite_arme.wav", sons / "boite_musique.wav", over);
        g_dir = dir.wstring();
        loadSounds();
        return g_sfx[S_BOX_OPEN].ms;
    };
    const uint64_t ours = load("sons_sans", false);
    check(ours > 5000 && !g_boxMusic, "sans musique : notre son d'ouverture");
    const uint64_t music = load("sons_avec", true);
    check(g_boxMusic && music > 0 && music != ours, "musique presente : elle remplace l'ouverture");
    g_dir = keep, g_boxMusic = false;
}

// Armes en 3D : une seule affichee, la bonne, a la bonne place ; cachees le reste du temps ; image si l'objet manque.
void armsTest(const box3d::Spot& s) {
    setBox(&s);
    g_phase = ::Phase::Wave, g_round = 3, g_money = 4000, g_mePos = {0, -1.4f, 0};
    for (int i = 0; i < kBoxModels; ++i) {
        box3d::Arm& a = box3d::g_arms[i];
        a.obj.a = a.obj.b = uint64_t(100 + i), a.ready = true, a.shown = false;
        g_visible[a.obj.a] = false;
    }
    const auto seen = [] {
        std::vector<int> v;
        for (int i = 0; i < kBoxModels; ++i) if (g_visible[uint64_t(100 + i)]) v.push_back(i);
        return v;
    };
    boxw::frame(now());
    check(seen().empty(), "boite fermee : aucune arme");
    boxw::use();
    boxw::frame(now());
    check(seen().empty(), "couvercle ferme : aucune arme");
    std::set<int> all;
    bool one = true, right = true;
    for (int i = 0; i < 60; ++i) {
        wait(i ? 80 : 1750);
        boxw::frame(now());
        const auto v = seen();
        one = one && v.size() == 1;
        if (v.empty()) continue;
        all.insert(v[0]);
        const Vector3 p = g_at[uint64_t(100 + v[0])];
        right = right && std::hypot(p.x - s.pos.x, p.y - s.pos.y) < 0.01f && p.z > s.pos.z + 0.25f && p.z < s.pos.z + 1.3f;
    }
    check(one, "defilement : toujours une seule arme");
    check(right, "arme au-dessus de la caisse");
    check(all.size() >= 5, "les armes defilent");
    boxw::frame(now());
    check(boxw::st.phase == BP::Offer && seen() == std::vector<int>{kBox[boxw::st.pick].model}, "arme offerte : celle du tirage");
    g_gone = uint64_t(100 + kBox[boxw::st.pick].model);
    boxw::frame(now());
    check(!box3d::g_arms[kBox[boxw::st.pick].model].ready && boxw::ready, "arme effacee par le jeu : image, la boite reste");
    g_gone = 0, box3d::g_arms[kBox[boxw::st.pick].model].ready = true;
    boxw::frame(now());
    check(seen().size() == 1, "arme revenue");
    boxw::use();
    boxw::frame(now());
    check(seen().empty() && gifts() == 1, "arme prise : plus rien en l'air");
    boxw::remember();
    boxw::end();
    bool gone = true;
    for (const box3d::Arm& a : box3d::g_arms) gone = gone && !a.ready && !a.obj.valid();
    check(gone && !GetEnvironmentVariableW(boxw::kFlag, nullptr, 0), "arret : plus aucune arme");
    // rechargement en pleine partie : tous les objets notes sont relus
    setBox(&s);
    for (int i = 0; i < kBoxModels; ++i) box3d::g_arms[i].obj.a = box3d::g_arms[i].obj.b = 0xFFFFFFFFFFFFull - i;
    boxw::remember();
    g_calls.clear();
    boxw::recover();
    check(g_calls[id::DOES_ENTITY_EXIST] >= kBoxModels + 2, "rechargement : les 14 objets relus");
    for (box3d::Arm& a : box3d::g_arms) a = {};
    // pose arretee si la partie finit entre deux armes
    setBox(&s);
    const unsigned run = boxw::g_run;
    ++boxw::g_run;
    boxw::nextArm(0, run, 0);
    check(g_jobs.empty(), "partie finie : la pose des armes s'arrete");
    boxw::end();
}

// Les vraies positions : dans la zone, et la boite loin des quatre points d'apparition.
void spotsTest() {
    const struct { const char* zone; float x, y, r, cap; } k[] = {
        {"Prison", -2796.49f, -2839.25f, 150, 2.4f}, {"Junkyard", -8043.38f, 4269.49f, 275, 0.3f},
        {"Port Area / Zone Portuaire", 995.26f, -397.96f, 200, 5.7f}, {"Zoo", 298.58f, 477.43f, 200, 2.2f}};
    for (const auto& z : k) {
        const box3d::Spot* s = box3d::spotFor(z.zone);
        check(s != nullptr, z.zone);
        if (!s) continue;
        const float d = std::hypot(s->pos.x - z.x, s->pos.y - z.y);
        check(d < z.r - 10.f, "boite dans la zone");
        // apparition : au centre, ou a 2,5 m autour en coop (coop::startOffset) ; demi-diagonale de la boite 0,97 m + corps 0,3 m
        for (const auto& o : {std::pair{0.f, 0.f}, {0.f, 2.5f}, {-2.5f, 0.f}, {0.f, -2.5f}})
            check(std::hypot(s->pos.x - z.x - o.first, s->pos.y - z.y - o.second) > 1.27f, "personne n'apparait dans la boite");
        // les « ? » (-Y du modele) regardent la ou le joueur regardait
        const box3d::V3 f = box3d::toWorld(*s, {0, -1, 0});
        check(std::hypot(f.x - s->pos.x + std::sin(z.cap), f.y - s->pos.y - std::cos(z.cap)) < 0.01f, "face avant du bon cote");
        printf("%s : %.1f m du depart\n", z.zone, d);
    }
}

void coopTest(const box3d::Spot& s) {
    std::string err;
    uint16_t port = 0;
    for (uint16_t p = 47811; p < 47831 && !port; ++p)
        if (coop::S.host(p, "Hote", 0, &err)) port = p;
    check(port != 0, "hote ouvert");
    if (!port) return;
    net::Session g;
    const net::Invite to{0x7F000001u, port, coop::S.token()};
    check(g.join(to, "Invite", 0, &err), "invite lance");
    box3d::State gs;
    box3d::Client gc;
    box3d::Grant gg;
    int money = 5000, got = 0;
    std::vector<box3d::NoMsg> refus;
    auto pump = [&](int ms) {
        for (const uint64_t end = now() + ms; now() < end; Sleep(2)) {
            coop::S.poll(now()), g.poll(now());
            for (const net::Event& e : coop::S.take())
                if (e.kind == net::Event::Data) boxw::onData(e.from, e.data);
            for (const net::Event& e : g.take()) {
                if (e.kind != net::Event::Data) continue;
                box3d::StateMsg m;
                box3d::NoMsg n;
                bool paid;
                if (box3d::decode(e.data, now(), &m)) {
                    if (gc.state(gs, m, 1, &paid) && gg.due(gs, 1)) ++got;
                } else if (box3d::decode(e.data, &n) && gc.refused(n, &money)) refus.push_back(n);
            }
            coop::S.flush(now()), g.flush(now());
        }
    };
    pump(400);
    check(g.connected() && g.mySlot() == 1, "invite connecte");
    coop::g_game = true;
    coop::g_mates[1] = {};
    coop::g_mates[1].used = coop::g_mates[1].fresh = true;
    coop::g_mates[1].pos = {0, -1.4f, 0};
    setBox(&s);
    g_phase = ::Phase::Wave, g_round = 2, g_money = 5000;
    pump(100);
    check(gs.serial == boxw::st.serial && gs.serial > 0, "etat de depart recu");
    // L'invite achete, l'hote ne peut pas prendre son arme.
    box3d::BuyMsg b;
    check(gc.buy(gs, box3d::kPrice, &money, &b), "demande");
    g.sendReliable(0, box3d::encode(b));
    pump(100);
    check(gs.phase == BP::Rolling && gs.buyer == 1 && money == 3500 && g_money == 5000, "invite servi, lui seul paie");
    check(gs.pick == boxw::st.pick && gs.seed == boxw::st.seed, "meme tirage des deux cotes");
    check(gs.nextRound == 7 && boxw::st.nextRound == 0, "le delai ne touche que l'acheteur");
    wait(6300), boxw::frame(now()), pump(100);
    check(gs.phase == BP::Offer, "offre vue par l'invite");
    boxw::use();
    check(!boxw::st.taken && gifts() == 0, "l'hote ne vole pas l'arme");
    box3d::TakeMsg k;
    check(gc.take(gs, 1, &k), "prise demandee");
    g.sendReliable(0, box3d::encode(k));
    pump(100);
    check(got == 1 && gifts() == 0, "arme chez l'invite seulement");
    wait(1000), boxw::frame(now()), pump(100);
    // L'invite retente : refus, argent rendu. L'hote, lui, peut jouer.
    check(gc.buy(gs, box3d::kPrice, &money, &b), "seconde demande");
    g.sendReliable(0, box3d::encode(b));
    pump(100);
    check(refus.size() == 1 && refus[0].why == box3d::No::Round && refus[0].round == 7 && money == 3500, "refus : argent rendu, bonne manche");
    boxw::use();
    pump(100);
    check(boxw::st.phase == BP::Rolling && g_money == 3500 && gs.buyer == 0 && gs.nextRound == 7 && boxw::st.nextRound == 7,
          "l'hote joue dans la meme manche");
    wait(6300), boxw::frame(now());
    boxw::use();
    pump(100);
    check(gifts() == 1 && got == 1 && gs.taken, "arme de l'hote chez l'hote");
    wait(1000), boxw::frame(now()), pump(50);
    g_round = 7;
    check(gc.buy(gs, box3d::kPrice, &money, &b), "manche 7");
    g.sendReliable(0, box3d::encode(b));
    pump(100);
    check(gs.phase == BP::Rolling && gs.buyer == 1 && gs.nextRound == 12, "invite resservi a la manche 7");
    boxw::playerLeft(1);
    check(boxw::st.phase == BP::Closing && !boxw::st.taken && boxw::nextBy[1] == 0, "acheteur parti : boite refermee");
    g.close(), coop::S.close();
    coop::g_game = false;
}
}  // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    g_zones.push_back({"Essai", {}, 0.f, 120.f});
    g_zone = 0;
    ov::overlayBeginFrame();
    ui::g_textEx = drawTextEx;
    ui::g_measure = [](const char* t, float size, int, float) { return float(strlen(t)) * size * 0.3f; };
    box3d::Spot s;
    s.set = true, s.heading = 30;
    spotsTest();
    solo(s);
    musicTest();
    armsTest(s);
    coopTest(s);
    printf("%d verifications, %d echec(s)\n", g_count, g_fail);
    return g_fail != 0;
}
