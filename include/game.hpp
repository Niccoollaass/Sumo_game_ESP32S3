#pragma once
#include <string>
#include <cmath>
#include <algorithm>
#include <vector>

constexpr float RING_RADIUS  = 2.0f;
constexpr float ROBOT_RADIUS = 0.18f;
constexpr float MAX_ANGLE    = 45.0f;
constexpr float MAX_SPEED    = 0.5f;
constexpr float SMOOTH       = 4.0f;
constexpr float DEADZONE_DEG = 2.0f;

// Collision
constexpr float RESTITUTION  = 1.5f;   // 0 = molle, 1 = rebond élastique
constexpr float PUSH_GAIN    = 3.0f;   // multiplicateur du transfert d'élan

// Charge / tong
constexpr float MAX_CHARGE          = 1.0f;
constexpr float CONTACT_CHARGE_GAIN = 0.18f;
constexpr float GRENADE_RADIUS      = 0.07f;
constexpr float GRENADE_BASE_SPEED  = 0.9f;
constexpr float GRENADE_MAX_SPEED   = 2.4f;
constexpr float GRENADE_BASE_PUSH   = 0.45f;  // barre vide => quasiment aucun effet
constexpr float GRENADE_MAX_PUSH    = 3.0f;
constexpr float GRENADE_LIFETIME    = 2.0f;

// Dash
constexpr float DASH_COOLDOWN      = 10.0f;
constexpr float DASH_JUMP_DISTANCE = 0.50f;
constexpr float DASH_BOOST_SPEED   = 1.80f;

struct Vec2 {
    float x = 0.f, y = 0.f;
    float length() const { return std::sqrt(x*x + y*y); }
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float k) const { return {x * k, y * k}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator*=(float k) { x *= k; y *= k; return *this; }
    Vec2 normalized() const {
        float l = length();
        return l > 0 ? Vec2{x/l, y/l} : Vec2{0, 0};
    }
};

struct IMUData {
    float roll    = 0.f;
    float pitch   = 0.f;
    bool  clicked = false;
    bool  dash    = false;
};

struct Grenade {
    bool  active = false;
    int   owner  = -1;
    Vec2  pos;
    Vec2  vel;
    float power = 0.f;
    float life  = 0.f;
};

struct Robot {
    int         id;
    Vec2        pos;
    Vec2        vel;
    int         score = 0;
    std::string mqtt_topic;
    float       charge = 0.f;
    float       dash_cd = 0.f;
    float       dash_anim = 0.f;

    void applyIMU(const IMUData& imu, float dt) {
        float pitch = std::abs(imu.pitch) < DEADZONE_DEG ? 0.f : imu.pitch;
        float roll  = std::abs(imu.roll)  < DEADZONE_DEG ? 0.f : imu.roll;

        Vec2 target;
        target.x = (pitch / MAX_ANGLE) * MAX_SPEED;
        target.y = (roll  / MAX_ANGLE) * MAX_SPEED;

        float a = 1.f - std::exp(-SMOOTH * dt);
        vel.x += (target.x - vel.x) * a;
        vel.y += (target.y - vel.y) * a;

        pos.x += vel.x * dt;
        pos.y += vel.y * dt;
    }

    bool isOutOfRing() const {
        return pos.length() > (RING_RADIUS - ROBOT_RADIUS);
    }
};

struct GameState {
    Robot   robots[2];
    std::vector<Grenade> grenades;
    int     round = 1;
    bool    round_over = false;

    GameState() {
        robots[0] = {0, {-0.5f, 0.f}, {}, 0, "sumo/p1/imu", 0.f, 0.f, 0.f};
        robots[1] = {1, { 0.5f, 0.f}, {}, 0, "sumo/p2/imu", 0.f, 0.f, 0.f};
    }

    void resetRound() {
        robots[0].pos = {-0.5f, 0.f};
        robots[1].pos = { 0.5f, 0.f};
        robots[0].vel = {};
        robots[1].vel = {};
        robots[0].charge = robots[1].charge = 0.f;
        robots[0].dash_cd = robots[1].dash_cd = 0.f;
        robots[0].dash_anim = robots[1].dash_anim = 0.f;
        grenades.clear();
        round++;
        round_over = false;
    }

    // Collision élastique 1D le long de la normale + séparation
    void resolveCollision() {
        Vec2& p0 = robots[0].pos;
        Vec2& p1 = robots[1].pos;
        Vec2& v0 = robots[0].vel;
        Vec2& v1 = robots[1].vel;

        Vec2  d    = {p1.x - p0.x, p1.y - p0.y};
        float dist = d.length();
        float min_dist = ROBOT_RADIUS * 2.f;

        if (dist >= min_dist || dist <= 0.f) return;

        // Normale de collision (de 0 vers 1)
        Vec2 n = d.normalized();

        // 1. Séparation pour éviter qu'ils restent imbriqués
        float overlap = (min_dist - dist) / 2.f + 0.001f;
        p0.x -= n.x * overlap;
        p0.y -= n.y * overlap;
        p1.x += n.x * overlap;
        p1.y += n.y * overlap;

        // 2. Vitesse relative projetée sur la normale
        Vec2 rv = {v1.x - v0.x, v1.y - v0.y};
        float vn = rv.x * n.x + rv.y * n.y;

        // S'ils s'éloignent déjà, pas d'impulsion
        if (vn > 0.f) return;

        // 3. Impulsion (masses égales) — j = -(1 + e) * vn / 2
        float j = -(1.f + RESTITUTION) * vn * 0.5f * PUSH_GAIN;

        v0.x -= j * n.x;
        v0.y -= j * n.y;
        v1.x += j * n.x;
        v1.y += j * n.y;
    }

    void addContactCharge(float amount) {
        for (auto& r : robots)
            r.charge = std::clamp(r.charge + amount, 0.f, MAX_CHARGE);
    }

    void updateDashCooldowns(float dt) {
        for (auto& r : robots) {
            r.dash_cd = std::max(0.f, r.dash_cd - dt);
            r.dash_anim = std::max(0.f, r.dash_anim - dt);
        }
    }

    bool dash(int player, const IMUData& imu) {
        if (player < 0 || player > 1) return false;

        Robot& r = robots[player];

        if (r.dash_cd > 0.f) {
            return false;
        }

        Vec2 dir{imu.pitch, imu.roll};

        if (dir.length() < 0.01f) dir = r.vel;
        if (dir.length() < 0.01f) dir = robots[1 - player].pos - r.pos;

        dir = dir.normalized();

        r.pos += dir * DASH_JUMP_DISTANCE;
        r.vel += dir * DASH_BOOST_SPEED;

        r.dash_cd = DASH_COOLDOWN;
        r.dash_anim = 0.22f;

        return true;
    }

    bool throwGrenade(int player, const IMUData& imu) {
        if (player < 0 || player > 1) return false;

        Robot& r = robots[player];
        float power = std::clamp(r.charge, 0.f, MAX_CHARGE);

        Vec2 dir{imu.pitch, imu.roll};
        if (dir.length() < 0.01f) dir = r.vel;
        if (dir.length() < 0.01f) dir = robots[1 - player].pos - r.pos;
        dir = dir.normalized();

        float spawnDist = ROBOT_RADIUS + GRENADE_RADIUS + 0.02f;
        float speed = GRENADE_BASE_SPEED + (GRENADE_MAX_SPEED - GRENADE_BASE_SPEED) * power;

        // Spam autorisé : chaque clic ajoute une nouvelle tong.
        // La barre ne bloque plus le tir ; elle ne sert qu'à doser la poussée.
        grenades.push_back({true, player, r.pos + dir * spawnDist, dir * speed, power, GRENADE_LIFETIME});
        r.charge = 0.f;
        return true;
    }

    int updateGrenades(float dt) {
        int firstHit = -1;

        for (auto& g : grenades) {
            if (!g.active) continue;

            g.pos += g.vel * dt;
            g.vel *= 0.992f;
            g.life -= dt;

            if (g.life <= 0.f || g.pos.length() > RING_RADIUS + 0.4f) {
                g.active = false;
                continue;
            }

            int target = 1 - g.owner;
            Vec2 d = robots[target].pos - g.pos;
            if (d.length() < ROBOT_RADIUS + GRENADE_RADIUS) {
                Vec2 pushDir = d.normalized();
                if (pushDir.length() < 0.01f) pushDir = g.vel.normalized();
                float push = GRENADE_BASE_PUSH + (GRENADE_MAX_PUSH - GRENADE_BASE_PUSH) * g.power;
                robots[target].vel += pushDir * push;
                g.active = false;
                if (firstHit < 0) firstHit = target;
            }
        }

        grenades.erase(
            std::remove_if(grenades.begin(), grenades.end(), [](const Grenade& g) { return !g.active; }),
            grenades.end()
        );

        return firstHit;
    }

    int checkOutOfRing() const {
        for (int i = 0; i < 2; i++)
            if (robots[i].isOutOfRing()) return i;
        return -1;
    }
};