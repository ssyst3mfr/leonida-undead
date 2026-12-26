// Test hors jeu des regles de la boite mystere 3D (src\box3d_logic.h). Code de sortie non nul si un cas echoue.
#include <cmath>
#include <cstdio>
#include <random>

#include "../src/box3d_logic.h"

using namespace box3d;

static int g_bad = 0, g_n = 0;
#define CHECK(c) do { ++g_n; if (!(c)) { ++g_bad; std::printf("ECHEC ligne %d : %s\n", __LINE__, #c); } } while (0)

int main() {
    Spot spot;
    spot.set = true;
    Deny why;

    {   // achat : chaque refus, puis double achat
        State s;
        CHECK(canBuy(s, 1, kPrice, 1.f, spot, &why) && why == Deny::None);
        CHECK(!canBuy(s, 1, kPrice, 1.f, Spot{}, &why) && why == Deny::NoSpot);
        CHECK(!canBuy(s, 1, kPrice, kUseDist + .1f, spot, &why) && why == Deny::TooFar);
        CHECK(!canBuy(s, 1, kPrice, std::nanf(""), spot, &why) && why == Deny::TooFar);
        CHECK(!canBuy(s, 1, kPrice - 1, 1.f, spot, &why) && why == Deny::Money);
        buy(s, 2, 5, 77, 1, 1000);
        CHECK(s.phase == Phase::Rolling && s.buyer == 2 && s.pick == 5 && s.serial == 1);
        CHECK(!canBuy(s, 50, 99999, 1.f, spot, &why) && why == Deny::Busy);
        buy(s, 3, 6, 78, 1, 1100);
        CHECK(s.buyer == 2 && s.pick == 5 && s.seed == 77 && s.serial == 1 && s.phaseAt == 1000);
    }
    {   // deroulement, prise par un autre, regle des 5 manches
        State s;
        buy(s, 1, 3, 9, 4, 1000);
        CHECK(!canTake(s, 1, 1.f));
        CHECK(!tick(s, 1000 + kSpinMs - 1));
        CHECK(tick(s, 1000 + kSpinMs) && s.phase == Phase::Offer);
        CHECK(!canTake(s, 0, 1.f) && !canTake(s, 1, kUseDist + .1f) && canTake(s, 1, 1.f));
        take(s, 9000);
        CHECK(s.phase == Phase::Closing && s.taken == 1 && !canTake(s, 1, 1.f));
        CHECK(!tick(s, 9000 + kCloseMs - 1));
        CHECK(tick(s, 9000 + kCloseMs) && s.phase == Phase::Closed && s.taken == 0);
        CHECK(!tick(s, 999999));
        for (int r = 4; r < 4 + kEveryRounds; ++r) CHECK(!canBuy(s, r, 99999, 1.f, spot, &why) && why == Deny::Round);
        CHECK(canBuy(s, 4 + kEveryRounds, kPrice, 1.f, spot));
        buy(s, 0, 1, 10, 4 + kEveryRounds, 20000);
        CHECK(s.serial == 2 && s.phase == Phase::Rolling);
    }
    {   // expiration
        State s;
        buy(s, 0, 0, 1, 1, 0);
        CHECK(tick(s, kSpinMs));
        CHECK(!tick(s, kSpinMs + kHoldMs - 1));
        CHECK(tick(s, kSpinMs + kHoldMs) && s.phase == Phase::Closing && s.taken == 0 && !canTake(s, 0, 0.f));
        take(s, 99999);
        CHECK(s.taken == 0);
    }
    {   // saut d'horloge en avant : chaque phase est vue une fois ; en arriere : rien ne bouge
        State s;
        buy(s, 0, 0, 1, 1, 5000);
        CHECK(!tick(s, 10) && s.phase == Phase::Rolling && elapsedMs(s, 10) == 0);
        CHECK(tick(s, 9999999) && s.phase == Phase::Offer);
        CHECK(tick(s, 9999999) && s.phase == Phase::Closing);
        CHECK(tick(s, 9999999) && s.phase == Phase::Closed);
        CHECK(!tick(s, 9999999));
    }
    {   // acheteur parti
        State s;
        buy(s, 2, 0, 1, 1, 0);
        abortBuyer(s, 1, 10);
        CHECK(s.phase == Phase::Rolling);
        abortBuyer(s, 2, 10);
        CHECK(s.phase == Phase::Closing && s.taken == 0 && s.phaseAt == 10);
        abortBuyer(s, 2, 500);
        CHECK(s.phaseAt == 10);
        CHECK(tick(s, 10 + kCloseMs) && s.phase == Phase::Closed);
        abortBuyer(s, 2, 9999);
        CHECK(s.phase == Phase::Closed);
    }
    {   // defilement : formule, ralentissement
        const auto& t = detail::swapTimes();
        CHECK(t.size() > 10 && t.back() < kSpinMs);
        for (size_t i = 1; i < t.size(); ++i) {
            const double want = 70 + 470 * std::pow(double(t[i - 1]) / kSpinMs, 2.4);
            CHECK(std::fabs(double(t[i] - t[i - 1]) - want) <= 1.001);
            if (i > 1) CHECK(t[i] - t[i - 1] >= t[i - 1] - t[i - 2]);
        }
        std::printf("defilement : %zu armes, la derniere a %u ms\n", t.size(), t.back());
    }
    {   // memes images chez deux joueurs (horloges differentes), jamais deux d'affilee, bonne arme a la fin
        const auto& t = detail::swapTimes();
        std::mt19937 rng(1);
        for (int run = 0; run < 3000; ++run) {
            const int models = run % 4 == 0 ? 2 + run % 3 : 12, pick = int(rng() % unsigned(models));
            const uint32_t seed = rng();
            State a, b;
            buy(a, 0, 0, seed, 1, 1000);
            buy(b, 0, 0, seed, 1, 7654321);
            int prev = -1;
            bool ok = true;
            for (size_t i = 0; i < t.size(); ++i) {
                const int m = shownModel(a, uint32_t(elapsedMs(a, 1000 + t[i])), models, pick);
                ok = ok && m == shownModel(b, uint32_t(elapsedMs(b, 7654321 + t[i])), models, pick);
                ok = ok && m >= 0 && m < models && m != prev;
                if (i + 1 < t.size()) ok = ok && m == shownModel(a, t[i + 1] - 1, models, pick);
                prev = m;
            }
            CHECK(ok && prev == pick);
            CHECK(shownModel(a, 0xFFFFFFFFu, models, pick) == pick);
            a.phase = Phase::Offer;
            CHECK(shownModel(a, 0, models, pick) == pick);
        }
        State s;
        s.phase = Phase::Rolling;
        CHECK(shownModel(s, 0, 1, 0) == 0);
    }
    {   // tirage pondere
        const float w[] = {10.f, 6.f, 0.f, 2.6f, 1.f};
        int n[5] = {};
        std::mt19937 rng(2);
        const int total = 400000;
        for (int i = 0; i < total; ++i) ++n[drawPick(rng(), w, 5)];
        for (int i = 0; i < 5; ++i) CHECK(std::fabs(double(n[i]) / total - w[i] / 19.6) < 0.005);
        CHECK(n[2] == 0 && drawPick(0, w, 5) == 0 && drawPick(0xFFFFFFFFu, w, 5) == 4);
    }
    std::printf("%d verifications, %d echec(s)\n", g_n, g_bad);
    return g_bad ? 1 : 0;
}
