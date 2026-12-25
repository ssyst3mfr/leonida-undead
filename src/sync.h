// Leonida Undead : synchronisation des corps en coop (autres joueurs et copies des zombies). Aucun appel au jeu ici :
// tools\synctest.cpp teste tout hors du jeu.
//
// Repris de deux mods coop pour GTA VI, tous deux sous licence MIT (textes dans third_party) :
//   - Menyoo DX12, « Menyoo Online » (joeplenty/menyoo-dx12, crates/menyoo-mp-proto/src/sync_math.rs) : horloge de
//     l'expediteur, retard d'affichage adapte a la ligne, tampon de positions, courbe entre deux positions, lecture qui
//     ne recule jamais ;
//   - LuzLink (acuteflower/luzlink, core/include/luzlink/reconcile.h et motion.h, plugin/game.cpp) : rattrapage en trois
//     paliers et marche par un vrai ordre de deplacement du jeu.
//
// Principe : chaque position part avec l'heure de l'expediteur. Celui qui recoit montre les autres un peu dans le passe
// (60 a 180 ms), entre deux positions connues, donc sans a-coup. Le corps marche vers ce point avec ses animations ; il
// n'est deplace a la main que s'il s'ecarte trop.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace sync {

constexpr float kPi = 3.14159265358979f;

struct V3 {
    float x = 0.f, y = 0.f, z = 0.f;
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float len(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline float lenXY(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline bool finite(V3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
inline float wrap(float a) { return std::remainder(a, 2.f * kPi); }  // angle en radians, le plus court
inline int32_t diff(uint32_t a, uint32_t b) { return int32_t(a - b); }  // heures en ms, qui peuvent deborder

struct Pose {
    uint32_t ms = 0;
    V3 pos, vel;
    float heading = 0.f;  // radians, comme GET_ENTITY_HEADING
};

// ---- Horloge d'un expediteur : son heure -> la notre, et le retard d'affichage qu'il faut ----
class Clock {
public:
    // Un etat date SENT (heure de l'expediteur) arrive a HERE (notre heure). Rend sa date dans notre heure.
    uint32_t receive(uint32_t sent, uint32_t here) {
        const int32_t raw = diff(here, sent);
        if (!have_ || std::abs(int64_t(raw) - offset_) > 1500) {  // premier etat, ou longue coupure : on recommence
            have_ = true;
            offset_ = raw;
            last_ = sent;
            return here;
        }
        const int32_t gap = diff(sent, last_), late = raw - offset_;
        if (gap <= 0) return sent + uint32_t(offset_);  // en double ou en retard
        jitter_ += (std::min(500.f, std::fabs(float(late))) - jitter_) * 0.0625f;
        every_ += (std::clamp(float(gap), 16.f, 100.f) - every_) * 0.0625f;
        if (late < 0) offset_ += std::max(std::min(late / 2, -1), -std::max(gap - 1, 0));  // paquet plus rapide
        else if (late >= 16) offset_ += late / 32;                                        // derive lente
        last_ = sent;
        return sent + uint32_t(offset_);
    }
    uint32_t delay() const { return uint32_t(std::clamp(every_ * 1.5f + jitter_ * 2.5f, 60.f, 180.f)); }
    float jitter() const { return jitter_; }
    float every() const { return every_; }

private:
    bool have_ = false;
    int32_t offset_ = 0;
    uint32_t last_ = 0;
    float jitter_ = 0.f, every_ = 33.3f;
};

// Courbe entre deux positions ; ligne droite si la vitesse ne colle pas au trajet (arret net, mur, teleportation).
inline V3 curve(const Pose& a, const Pose& b, float dt, float t) {
    const float chord = len(b.pos - a.pos), fast = std::max(len(a.vel), len(b.vel));
    if (dt <= 1e-4f || dt > 0.5f || chord > 25.f || fast * dt > chord * 2.f + 0.15f) return a.pos + (b.pos - a.pos) * t;
    const float t2 = t * t, t3 = t2 * t, pad = chord * 0.25f;
    const V3 v = a.pos * (2 * t3 - 3 * t2 + 1) + a.vel * ((t3 - 2 * t2 + t) * dt) + b.pos * (-2 * t3 + 3 * t2) + b.vel * ((t3 - t2) * dt);
    auto keep = [pad](float x, float p, float q) { return std::clamp(x, std::min(p, q) - pad, std::max(p, q) + pad); };
    return {keep(v.x, a.pos.x, b.pos.x), keep(v.y, a.pos.y, b.pos.y), keep(v.z, a.pos.z, b.pos.z)};
}

// ---- Les dernieres positions d'un corps ----
class Track {
public:
    static constexpr int kSize = 12;
    static constexpr int32_t kAhead = 250;  // au-dela de la derniere position connue : on prolonge 250 ms, puis arret

    void clear() { *this = Track{}; }
    bool empty() const { return n_ == 0; }
    const Pose& newest() const { return p_[n_ - 1]; }

    void push(const Pose& s) {
        if (!finite(s.pos) || !finite(s.vel) || !std::isfinite(s.heading)) return;
        int i = n_;
        while (i > 0 && diff(p_[i - 1].ms, s.ms) > 0) --i;
        if (i > 0 && p_[i - 1].ms == s.ms) {
            p_[i - 1] = s;
            return;
        }
        if (n_ == kSize) {
            if (i == 0) return;  // plus vieux que tout ce qu'on garde
            for (int k = 1; k < i; ++k) p_[k - 1] = p_[k];
            p_[i - 1] = s;
            return;
        }
        for (int k = n_; k > i; --k) p_[k] = p_[k - 1];
        p_[i] = s;
        ++n_;
    }

    // La pose a montrer maintenant. L'heure lue ne recule jamais, meme quand le retard augmente.
    bool sample(uint32_t here, uint32_t delay, Pose* out) {
        if (!n_) return false;
        uint32_t want = here - delay;
        const float dt = played_ ? float(std::clamp(diff(here, lastHere_), 1, 250)) : 16.f;
        if (played_) {
            const int32_t wall = diff(here, lastHere_), step = diff(want, lastWant_);
            if (wall < 0 || wall > 1000) ahead_ = false, offset_ = {};
            else if (step < 0 && step > -400) want = lastWant_;
            else if (step > wall + 24 && step < wall + 400) want = lastWant_ + uint32_t(wall + 24);
        }
        if (n_ >= 2 && diff(want, p_[0].ms) < 0) want = p_[0].ms;
        played_ = true;
        lastHere_ = here;
        lastWant_ = want;

        bool ahead = false;
        Pose q = at(want, &ahead);
        if (ahead_ && !ahead) {  // la suite est arrivee : on revient dessus en douceur
            const V3 d = lastPos_ - q.pos;
            offset_ = len(d) <= 12.f ? d : V3{};
        }
        const float x = dt / 55.f;
        offset_ = offset_ * (1.f / (1.f + x + 0.5f * x * x + x * x * x / 6.f));
        if (len(offset_) <= 0.002f) offset_ = {};
        q.pos = q.pos + offset_;
        ahead_ = ahead;
        lastPos_ = q.pos;
        *out = q;
        return true;
    }

private:
    Pose at(uint32_t want, bool* ahead) const {
        if (n_ == 1 || diff(want, p_[0].ms) <= 0) return p_[0];
        for (int i = 0; i + 1 < n_; ++i) {
            const Pose &a = p_[i], &b = p_[i + 1];
            if (diff(want, a.ms) < 0 || diff(b.ms, want) < 0) continue;
            const int32_t span = std::max(1, diff(b.ms, a.ms));
            const float t = std::clamp(float(diff(want, a.ms)) / float(span), 0.f, 1.f);
            Pose q;
            q.ms = want;
            q.pos = curve(a, b, float(span) * 0.001f, t);
            q.vel = a.vel + (b.vel - a.vel) * t;
            q.heading = wrap(a.heading + wrap(b.heading - a.heading) * t);
            return q;
        }
        Pose q = p_[n_ - 1];
        const int32_t past = std::max(0, diff(want, q.ms)), used = std::min(past, kAhead);
        const float f = float(used) / float(kAhead), damp = 1.f - 0.55f * f * f;
        q.pos = q.pos + q.vel * (damp * float(used) * 0.001f);
        q.vel = past > kAhead ? V3{} : q.vel * damp;
        *ahead = past > 0;
        return q;
    }

    Pose p_[kSize];
    int n_ = 0;
    bool played_ = false, ahead_ = false;
    uint32_t lastHere_ = 0, lastWant_ = 0;
    V3 lastPos_, offset_;
};

// ---- Rattrapage (LuzLink) : doux sous 2,5 m, glisse au-dela, teleporte seulement si c'est vraiment loin ----
struct Fix {
    bool snap = false;
    V3 slide, vel;
};
inline Fix reconcile(V3 miss, V3 vel, float dt) {
    const float d = len(miss);
    if (d > 6.f + 0.75f * std::clamp(lenXY(vel), 0.f, 8.f)) return {true, {}, vel};
    const float part = d >= 2.5f ? -std::expm1(-4.2f * std::clamp(dt, 0.f, 0.1f)) * (d - 2.5f) / d : 0.f;
    const V3 slide = miss * part, rest = miss - slide;
    const float n = len(rest), cap = std::min(8.f, 3.f + n);
    return {false, slide, vel + rest * (n * 2.5f > cap ? cap / n : 2.5f)};
}

// Allure pour une vitesse au sol (m/s) : 0 arret, 1 marche, 2 course, 3 sprint.
inline float gaitFor(float speed) {
    if (speed < 0.25f) return 0.f;
    if (speed < 1.6f) return speed / 1.6f;
    if (speed < 4.5f) return 1.f + (speed - 1.6f) / 2.9f;
    return std::min(3.f, 2.f + (speed - 4.5f) / 2.5f);
}

// ---- Ce que le mod doit demander au jeu pour ce corps, a cette image ----
struct Order {
    bool snap = false;      // teleporter a pos, avec heading et vel
    bool slide = false;     // deplacer a pos sans couper l'animation
    bool push = false;      // vitesse imposee : vel
    bool go = false;        // nouvel ordre de marche vers goal, allure pace
    bool stand = false;     // arrive : arret
    bool turn = false;      // orientation imposee : heading
    V3 pos, vel, goal;
    float pace = 0.f, gait = 0.f, face = 0.f, heading = 0.f;
    float rate = 1.f;       // vitesse des pas : un peu plus vite en retard, moins vite en avance
};

class Follow {
public:
    void clear() { *this = Follow{}; }

    // P : la pose voulue ; HERE, HEADING : ou est le corps. A appeler a chaque image.
    Order step(const Pose& p, V3 here, float heading, uint32_t now) {
        Order o;
        const float dt = started_ ? std::clamp(float(diff(now, last_)) / 1000.f, 0.f, 0.1f) : 0.f;
        const float fallNow = dt > 0.001f ? std::clamp((here.z - lastZ_) / dt, -12.f, 1.5f) : 0.f;
        started_ = true;
        last_ = now;
        lastZ_ = here.z;
        const V3 miss = p.pos - here;
        const float missXY = lenXY(miss), speed = lenXY(p.vel);
        moving_ = speed > (moving_ ? 0.2f : 0.35f);
        o.face = p.heading;
        o.heading = p.heading;
        const bool level = std::fabs(miss.z) <= 0.75f;  // la hauteur reste au jeu : pieds au sol, marches
        const Fix fix = reconcile(miss, p.vel, dt);
        if (fix.snap) {
            o.snap = o.push = true;
            o.pos = p.pos;
            o.vel = p.vel;
            ordered_ = false;  // la teleportation coupe la marche : la relancer a l'image suivante
            lastZ_ = p.pos.z;
            return o;
        }
        if (len(fix.slide) > 0.f) {
            o.slide = true;
            o.pos = here + fix.slide;
            if (level) o.pos.z = here.z;
        }
        const bool walk = moving_ || missXY > 0.6f || !level;
        if (walk) {
            // Direction de la marche : celle de l'original, pas celle de l'ecart (sinon il se retourne des qu'il est en avance)
            V3 dir = moving_ ? V3{p.vel.x / speed, p.vel.y / speed, 0.f} : missXY > 0.05f ? V3{miss.x / missXY, miss.y / missXY, 0.f} : V3{};
            const float along = miss.x * dir.x + miss.y * dir.y;
            V3 vel = fix.vel;
            if (moving_) {
                const float back = vel.x * dir.x + vel.y * dir.y;
                if (back < 0.f) vel.x -= dir.x * back, vel.y -= dir.y * back;  // en avance : attendre, pas reculer
                // Le jeu ne marche pas moins vite que l'allure 1 : des pas plus lents pour une marche lente.
                o.rate = std::clamp(std::clamp(speed / 1.4f, 0.5f, 1.f) + 0.7f * along, 0.45f, 1.4f);
            }
            if (level) vel.z = fallNow;
            // Les pas font le travail ; la vitesse imposee n'aide que s'il est nettement a cote.
            if (missXY >= 1.35f || !level) o.push = true, o.vel = vel;
            o.goal = moving_ ? p.pos + dir * std::clamp(speed * 1.4f, 3.f, 9.f) : p.pos;
            o.pace = std::clamp(gaitFor(moving_ ? speed + std::max(0.f, along) * 0.5f : missXY), 1.f, 3.f);
            const int32_t since = diff(now, orderAt_);
            const bool turned = dir.x * dir_.x + dir.y * dir_.y < 0.9f;
            if (!ordered_ || since >= 900 || (since >= 250 && (std::fabs(o.pace - pace_) > 0.65f || lenXY(o.goal - goal_) > 2.2f || turned))) {
                o.go = true;
                ordered_ = true;
                orderAt_ = now;
                goal_ = o.goal;
                pace_ = o.pace;
                dir_ = dir;
            }
        } else if (ordered_) {
            o.stand = true;
            ordered_ = false;
        }
        const float want = walk ? o.pace : 0.f;
        gait_ += (want - gait_) * std::min(1.f, dt * 5.f);
        o.gait = gait_;
        const float off = wrap(p.heading - heading), most = (walk ? 8.f : 4.f) * dt;
        if (std::fabs(off) > (turning_ ? 0.1f : walk ? 1.15f : 0.55f)) {
            o.turn = turning_ = true;
            o.heading = wrap(heading + std::clamp(off, -most, most));
        } else {
            turning_ = false;
        }
        return o;
    }

private:
    bool started_ = false, moving_ = false, ordered_ = false, turning_ = false;
    uint32_t last_ = 0, orderAt_ = 0;
    float lastZ_ = 0.f, pace_ = 0.f, gait_ = 0.f;
    V3 goal_, dir_;
};

// ---- Positions serrees dans le paquet : 2 cm pres, autour de l'hote ----
constexpr float kStep = 0.02f;  // portee : 655 m
inline int16_t packPos(float v, float origin) { return int16_t(std::lround(std::clamp((v - origin) / kStep, -32767.f, 32767.f))); }
inline float unpackPos(int16_t v, float origin) { return origin + float(v) * kStep; }
inline int16_t packVel(float v) { return int16_t(std::lround(std::clamp(v * 100.f, -32767.f, 32767.f))); }
inline float unpackVel(int16_t v) { return float(v) / 100.f; }
inline uint16_t packAngle(float a) { return uint16_t(int32_t(std::lround(wrap(a) / kPi * 32767.f))); }
inline float unpackAngle(uint16_t a) { return float(int16_t(a)) / 32767.f * kPi; }

}  // namespace sync
