#include "renderer.hpp"
#include <cmath>
#include <sstream>
#include <iomanip>
#include <random>
#include <algorithm>

// Palette
static const sf::Color BG        { 30,  30,  35 };
static const sf::Color RING_FILL {235, 215, 175 };   // sable plus chaud
static const sf::Color RING_FILL2{220, 195, 150 };
static const sf::Color RING_EDGE {120, 110,  90 };
static const sf::Color DOHYO_BG  { 65,  45,  30 };   // terre
static const sf::Color LINE_COL  {180, 150, 100, 100 };
static const sf::Color P1_COL    { 55, 138, 221 };
static const sf::Color P2_COL    {226,  75,  74 };
static const sf::Color P1_DARK   { 24,  95, 165 };
static const sf::Color P2_DARK   {163,  45,  45 };
static const sf::Color SKIN_COL  {240, 200, 165 };
static const sf::Color SKIN_DARK {200, 160, 125 };
static const sf::Color PANEL_BG  { 40,  42,  50 };
static const sf::Color TEXT_PRI  {230, 230, 235 };
static const sf::Color TEXT_SEC  {140, 140, 155 };
static const sf::Color TEXT_MUT  { 90,  92, 105 };
static const sf::Color GOLD      {255, 200,  80 };
static const sf::Color TONG_SOLE   {235, 170,  95 };
static const sf::Color TONG_STRAP  { 70, 110, 210 };

static const std::string FONT_PATH =
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";

static std::mt19937 rng{std::random_device{}()};
static float frand(float a, float b) {
    return a + (b - a) * (rng() / float(rng.max()));
}

Renderer::Renderer(sf::RenderWindow& win) : win_(win) {
    if (!font_.loadFromFile(FONT_PATH))
        throw std::runtime_error("Cannot load font: " + FONT_PATH);
}

sf::Text Renderer::makeText(const std::string& s, unsigned size,
                             sf::Color col, sf::Vector2f pos) {
    sf::Text t;
    t.setFont(font_);
    t.setString(s);
    t.setCharacterSize(size);
    t.setFillColor(col);
    t.setPosition(pos);
    return t;
}

// ─────────────────────────────────────────────────────────
//  EFFETS / ANIMATIONS
// ─────────────────────────────────────────────────────────

void Renderer::triggerWin(int winner_idx) {
    winner_idx_ = winner_idx;
    win_timer_  = 0.f;
}

void Renderer::triggerCollision(sf::Vector2f pos, float intensity) {
    int count = int(8 + intensity * 20);
    spawnParticles(pos, count, {220, 200, 160}, 80.f + intensity * 120.f);
}

void Renderer::spawnParticles(sf::Vector2f pos, int count,
                              sf::Color col, float speed) {
    for (int i = 0; i < count; i++) {
        float ang = frand(0.f, 6.2832f);
        float spd = frand(speed * 0.4f, speed);
        Particle p;
        p.pos      = pos;
        p.vel      = { std::cos(ang) * spd, std::sin(ang) * spd };
        p.life_max = frand(0.4f, 0.9f);
        p.life     = p.life_max;
        p.size     = frand(2.f, 5.f);
        p.color    = col;
        particles_.push_back(p);
    }
}

void Renderer::update(float dt) {
    anim_time_ += dt;
    if (winner_idx_ >= 0) win_timer_ += dt;

    // update particules
    for (auto& p : particles_) {
        p.pos += p.vel * dt;
        p.vel *= 0.94f;          // friction
        p.life -= dt;
    }
    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(),
                       [](const Particle& p){ return p.life <= 0.f; }),
        particles_.end());

    // si on reset (winner repassé à -1 depuis dehors), reset timer
    if (winner_idx_ < 0) win_timer_ = 0.f;
}

// ─────────────────────────────────────────────────────────
//  ARENE (style dohyō)
// ─────────────────────────────────────────────────────────

void Renderer::drawArena() {
    // Terre extérieure
    sf::CircleShape outer(RING_PX + 30.f);
    outer.setFillColor(DOHYO_BG);
    outer.setOrigin(RING_PX + 30.f, RING_PX + 30.f);
    outer.setPosition(ARENA_CX, ARENA_CY);
    win_.draw(outer);

    // Anneau extérieur foncé (bord du dohyō)
    sf::CircleShape edge(RING_PX + 8.f);
    edge.setFillColor(RING_FILL2);
    edge.setOrigin(RING_PX + 8.f, RING_PX + 8.f);
    edge.setPosition(ARENA_CX, ARENA_CY);
    win_.draw(edge);

    // Dohyō (sable)
    sf::CircleShape ring(RING_PX);
    ring.setFillColor(RING_FILL);
    ring.setOutlineColor(RING_EDGE);
    ring.setOutlineThickness(3.f);
    ring.setOrigin(RING_PX, RING_PX);
    ring.setPosition(ARENA_CX, ARENA_CY);
    win_.draw(ring);

    // Cercles concentriques décoratifs
    for (float r : {RING_PX * 0.65f, RING_PX * 0.35f}) {
        sf::CircleShape c(r);
        c.setFillColor(sf::Color::Transparent);
        c.setOutlineColor({200, 175, 130, 80});
        c.setOutlineThickness(1.f);
        c.setOrigin(r, r);
        c.setPosition(ARENA_CX, ARENA_CY);
        win_.draw(c);
    }

    // Lignes de départ (shikiri-sen) — 2 traits horizontaux
    for (int s : {-1, 1}) {
        sf::RectangleShape mark({ 50.f, 4.f });
        mark.setFillColor({255, 255, 255, 200});
        mark.setOrigin(25.f, 2.f);
        mark.setPosition(ARENA_CX + s * 70.f, ARENA_CY);
        win_.draw(mark);
    }
}

// ─────────────────────────────────────────────────────────
//  ROBOT (sumo : corps + mawashi + tête + yeux)
// ─────────────────────────────────────────────────────────

void Renderer::drawRobot(const Robot& r, int idx, bool is_loser, float fall_t) {
    sf::Color col  = (idx == 0) ? P1_COL  : P2_COL;
    sf::Color dark = (idx == 0) ? P1_DARK : P2_DARK;

    sf::Vector2f sp = toScreen(r.pos.x, r.pos.y);
    float sx = sp.x, sy = sp.y;

    // Orientation : direction de la vitesse (en degrés)
    // atan2(y, x) en SFML : y croît vers le bas, donc ça marche direct.
    // On ne tourne que si la vitesse est significative, sinon on garde
    // la dernière orientation (stockée par robot, voir note plus bas).
    static float last_facing[2] = {0.f, 0.f};
    float speed = std::sqrt(r.vel.x * r.vel.x + r.vel.y * r.vel.y);
    float facing;
    if (speed > 0.02f) {
        // +90° parce que le sumo "regarde vers le haut" au repos (yeux en haut)
        facing = std::atan2(r.vel.y, r.vel.x) * 180.f / 3.14159f + 90.f;
        last_facing[idx] = facing;
    } else {
        facing = last_facing[idx];
    }

    // Animation de chute si perdant : ajoute la rotation libre
    float scale = 1.f;
    float rot   = facing;
    sf::Uint8 alpha = 255;
    if (is_loser) {
        scale = std::max(0.f, 1.f - fall_t * 1.2f);
        rot   = facing + fall_t * 360.f;
        alpha = sf::Uint8(std::max(0.f, 255.f * (1.f - fall_t * 0.8f)));
        if (scale < 0.05f) return;
    }

    float R = ROBOT_PX * scale;

    // Ombre (au sol, ne tourne pas)
    sf::CircleShape shadow(R * 1.1f);
    shadow.setFillColor({0, 0, 0, sf::Uint8(80 * scale)});
    shadow.setOrigin(R * 1.1f, R * 1.1f);
    shadow.setPosition(sx + 4.f, sy + 6.f);
    win_.draw(shadow);

    auto rotate = [&](sf::Vector2f p) {
        float cr = std::cos(rot * 3.14159f / 180.f);
        float sr = std::sin(rot * 3.14159f / 180.f);
        return sf::Vector2f{ p.x * cr - p.y * sr, p.x * sr + p.y * cr };
    };

    // CORPS
    sf::CircleShape body(R);
    body.setFillColor({SKIN_COL.r, SKIN_COL.g, SKIN_COL.b, alpha});
    body.setOutlineColor({SKIN_DARK.r, SKIN_DARK.g, SKIN_DARK.b, alpha});
    body.setOutlineThickness(2.f);
    body.setOrigin(R, R);
    body.setPosition(sx, sy);
    win_.draw(body);

    // Reflet (suit la rotation)
    sf::CircleShape hl(R * 0.35f);
    hl.setFillColor({255, 255, 255, sf::Uint8(60 * scale)});
    hl.setOrigin(R * 0.35f, R * 0.35f);
    sf::Vector2f hl_off = rotate({-R * 0.35f, -R * 0.4f});
    hl.setPosition(sx + hl_off.x, sy + hl_off.y);
    win_.draw(hl);

    // MAWASHI (ceinture) — derrière le sumo dans le sens du mouvement
    sf::RectangleShape belt({ R * 2.f, R * 0.55f });
    belt.setFillColor({col.r, col.g, col.b, alpha});
    belt.setOutlineColor({dark.r, dark.g, dark.b, alpha});
    belt.setOutlineThickness(1.5f);
    belt.setOrigin(R, R * 0.275f);
    // Position relative : ceinture "sous" le sumo (Y positif local)
    sf::Vector2f belt_off = rotate({0.f, R * 0.25f});
    belt.setPosition(sx + belt_off.x, sy + belt_off.y);
    belt.setRotation(rot);
    win_.draw(belt);

    // Sagari
    sf::RectangleShape sagari({ R * 0.25f, R * 0.5f });
    sagari.setFillColor({dark.r, dark.g, dark.b, alpha});
    sagari.setOrigin(R * 0.125f, 0.f);
    sf::Vector2f sag_off = rotate({0.f, R * 0.5f});
    sagari.setPosition(sx + sag_off.x, sy + sag_off.y);
    sagari.setRotation(rot);
    win_.draw(sagari);

    // YEUX (devant, dans la direction du mouvement)
    float eye_r = R * 0.13f;
    for (int s : {-1, 1}) {
        sf::CircleShape eye(eye_r);
        eye.setFillColor({20, 20, 25, alpha});
        eye.setOrigin(eye_r, eye_r);
        sf::Vector2f eo = rotate({ s * R * 0.3f, -R * 0.35f });
        eye.setPosition(sx + eo.x, sy + eo.y);
        win_.draw(eye);

        // Pupille décalée vers l'avant (effet "regard intense")
        sf::CircleShape pupil(eye_r * 0.45f);
        pupil.setFillColor({255, 255, 255, alpha});
        pupil.setOrigin(eye_r * 0.45f, eye_r * 0.45f);
        sf::Vector2f po = rotate({
            s * R * 0.3f - eye_r * 0.15f,
            -R * 0.35f - eye_r * 0.25f
        });
        pupil.setPosition(sx + po.x, sy + po.y);
        win_.draw(pupil);
    }

    // BOUCHE
    sf::RectangleShape mouth({ R * 0.3f, 2.f });
    mouth.setFillColor({80, 40, 30, alpha});
    mouth.setOrigin(R * 0.15f, 1.f);
    sf::Vector2f mo = rotate({0.f, -R * 0.12f});
    mouth.setPosition(sx + mo.x, sy + mo.y);
    mouth.setRotation(rot);
    win_.draw(mouth);

    // TOPKNOT (chignon) — décalé "vers l'arrière" pour effet vent
    sf::CircleShape knot(R * 0.18f);
    knot.setFillColor({40, 30, 30, alpha});
    knot.setOrigin(R * 0.18f, R * 0.18f);
    // Légèrement penché vers l'arrière selon la vitesse
    float lean = std::min(0.3f, speed * 0.5f);
    sf::Vector2f ko = rotate({0.f, -R * 0.95f + lean * R});
    knot.setPosition(sx + ko.x, sy + ko.y);
    win_.draw(knot);

    // Label P1/P2 (toujours droit, au-dessus)
    if (!is_loser) {
        std::string label = "P" + std::to_string(idx + 1);
        sf::Text lbl = makeText(label, 13, col, {0, 0});
        sf::FloatRect b = lbl.getLocalBounds();
        lbl.setOrigin(b.left + b.width/2.f, b.top + b.height/2.f);
        lbl.setPosition(sx, sy - R - 14.f);
        lbl.setStyle(sf::Text::Bold);
        win_.draw(lbl);
    }
}
// ─────────────────────────────────────────────────────────
//  PARTICULES
// ─────────────────────────────────────────────────────────

void Renderer::drawParticles() {
    for (const auto& p : particles_) {
        float t = p.life / p.life_max;
        sf::Uint8 a = sf::Uint8(std::clamp(t * 255.f, 0.f, 255.f));
        sf::CircleShape s(p.size);
        s.setFillColor({p.color.r, p.color.g, p.color.b, a});
        s.setOrigin(p.size, p.size);
        s.setPosition(p.pos);
        win_.draw(s);
    }
}


// ─────────────────────────────────────────────────────────
//  TONGS PROJECTILES
// ─────────────────────────────────────────────────────────

void Renderer::drawGrenades(const GameState& gs) {
    float scale = RING_PX / RING_RADIUS;

    for (const auto& g : gs.grenades) {
        if (!g.active) continue;

        sf::Color soleColor = (g.owner == 0)
                            ? sf::Color(60, 140, 255)   // Joueur 1 = bleu
                            : sf::Color(240, 70, 70);   // Joueur 2 = rouge

        sf::Color strapColor = (g.owner == 0)
                             ? sf::Color(25, 80, 190)   // Bride J1
                             : sf::Color(160, 30, 30);  // Bride J2

        sf::Color darkStrap = (g.owner == 0)
                            ? sf::Color(10, 45, 130)
                            : sf::Color(100, 10, 10);

        sf::Vector2f sp = toScreen(g.pos.x, g.pos.y);
        float r = std::max(7.f, GRENADE_RADIUS * scale);
        float angle = std::atan2(g.vel.y, g.vel.x) * 180.f / 3.14159265f + 90.f;
        angle += std::sin(anim_time_ * 24.f + g.pos.x * 13.f) * 12.f;

        sf::Transform tr;
        tr.translate(sp);
        tr.rotate(angle);

        sf::RenderStates st;
        st.transform = tr;

        // Ombre de la tong
        sf::CircleShape shadow(r, 32);
        shadow.setFillColor({0, 0, 0, 80});
        shadow.setOrigin(r, r);
        shadow.setScale(0.65f, 1.65f);
        shadow.setPosition(3.f, 4.f);
        win_.draw(shadow, st);

        // Semelle : forme ovale type tong
        sf::CircleShape sole(r, 32);
        sole.setFillColor(soleColor);
        sole.setOutlineColor({120, 75, 40});
        sole.setOutlineThickness(1.5f);
        sole.setOrigin(r, r);
        sole.setScale(0.58f, 1.55f);
        win_.draw(sole, st);

        // Avant plus large
        sf::CircleShape toe(r * 0.62f, 32);
        toe.setFillColor(soleColor);
        toe.setOutlineColor({120, 75, 40});
        toe.setOutlineThickness(1.2f);
        toe.setOrigin(r * 0.62f, r * 0.62f);
        toe.setScale(1.05f, 0.75f);
        toe.setPosition(0.f, -r * 0.65f);
        win_.draw(toe, st);

        // Brides en V
        sf::RectangleShape strapA({r * 0.20f, r * 1.15f});
        strapA.setFillColor(strapColor);
        strapA.setOrigin(r * 0.10f, r * 1.05f);
        strapA.setPosition(0.f, -r * 0.15f);
        strapA.setRotation(-28.f);
        win_.draw(strapA, st);

        sf::RectangleShape strapB({r * 0.20f, r * 1.15f});
        strapB.setFillColor(strapColor);
        strapB.setOrigin(r * 0.10f, r * 1.05f);
        strapB.setPosition(0.f, -r * 0.15f);
        strapB.setRotation(28.f);
        win_.draw(strapB, st);

        sf::CircleShape button(r * 0.18f, 16);
        button.setFillColor(darkStrap);
        button.setOrigin(r * 0.18f, r * 0.18f);
        button.setPosition(0.f, -r * 0.35f);
        win_.draw(button, st);
    }
}

// ─────────────────────────────────────────────────────────
//  OVERLAY VICTOIRE (flash + bannière)
// ─────────────────────────────────────────────────────────

void Renderer::drawWinOverlay(const GameState& gs) {
    if (winner_idx_ < 0) return;

    sf::Color wcol = (winner_idx_ == 0) ? P1_COL : P2_COL;

    // Flash blanc qui s'estompe (premières 0.3s)
    if (win_timer_ < 0.3f) {
        sf::Uint8 a = sf::Uint8(255 * (1.f - win_timer_ / 0.3f));
        sf::RectangleShape flash({WIN_W, WIN_H});
        flash.setFillColor({255, 255, 255, a});
        win_.draw(flash);
    }

    // Bannière qui apparaît à partir de 0.2s, scale-in
    if (win_timer_ > 0.2f) {
        float bt = std::min(1.f, (win_timer_ - 0.2f) / 0.4f);
        // easing : ease-out cubic
        float ease = 1.f - std::pow(1.f - bt, 3.f);
        float scale = 0.3f + ease * 0.7f;

        // Pulsation après apparition
        if (bt >= 1.f) {
            scale = 1.f + std::sin(anim_time_ * 4.f) * 0.04f;
        }

        // Voile sombre derrière la bannière
        sf::RectangleShape veil({WIN_W, WIN_H});
        veil.setFillColor({0, 0, 0, sf::Uint8(100 * bt)});
        win_.draw(veil);

        // Bande horizontale
        float bh = 130.f * scale;
        sf::RectangleShape banner({WIN_W, bh});
        banner.setFillColor({wcol.r, wcol.g, wcol.b, 230});
        banner.setPosition(0.f, ARENA_CY - bh / 2.f);
        win_.draw(banner);

        // Bordure or
        sf::RectangleShape top({WIN_W, 3.f});
        top.setFillColor(GOLD);
        top.setPosition(0.f, ARENA_CY - bh / 2.f);
        win_.draw(top);
        sf::RectangleShape bot({WIN_W, 3.f});
        bot.setFillColor(GOLD);
        bot.setPosition(0.f, ARENA_CY + bh / 2.f - 3.f);
        win_.draw(bot);

        // Texte principal
        std::string txt = "VICTOIRE P" + std::to_string(winner_idx_ + 1);
        unsigned size = unsigned(54 * scale);
        sf::Text t = makeText(txt, size, sf::Color::White, {0, 0});
        t.setStyle(sf::Text::Bold);
        sf::FloatRect b = t.getLocalBounds();
        t.setOrigin(b.left + b.width/2.f, b.top + b.height/2.f);
        t.setPosition(ARENA_CX, ARENA_CY - 12.f);
        win_.draw(t);

        // Sous-texte
        if (bt >= 1.f) {
            std::string sub = "Manche " + std::to_string(gs.round)
                            + "   —   [R] pour rejouer";
            sf::Text s = makeText(sub, 16, GOLD, {0, 0});
            sf::FloatRect sb = s.getLocalBounds();
            s.setOrigin(sb.left + sb.width/2.f, sb.top + sb.height/2.f);
            s.setPosition(ARENA_CX, ARENA_CY + 32.f);
            win_.draw(s);
        }

        // Confettis (toutes les ~0.15s)
        static float last_spawn = -1.f;
        if (win_timer_ - last_spawn > 0.15f && win_timer_ < 3.f) {
            last_spawn = win_timer_;
            for (int i = 0; i < 8; i++) {
                Particle p;
                p.pos      = { frand(0.f, WIN_W), -10.f };
                p.vel      = { frand(-30.f, 30.f), frand(80.f, 180.f) };
                p.life_max = frand(2.f, 4.f);
                p.life     = p.life_max;
                p.size     = frand(3.f, 6.f);
                // mix or + couleur du gagnant
                p.color = (i % 2 == 0) ? GOLD : wcol;
                particles_.push_back(p);
            }
        }
    }
}

// ─────────────────────────────────────────────────────────
//  PANNEAU (inchangé)
// ─────────────────────────────────────────────────────────

static void drawBar(sf::RenderWindow& win, float val, float maxVal,
                    sf::Vector2f pos, sf::Vector2f size, sf::Color col) {
    sf::RectangleShape bg(size);
    bg.setFillColor({60, 62, 72});
    bg.setPosition(pos);
    win.draw(bg);

    float ratio = std::clamp(val / maxVal, -1.f, 1.f);
    float barW  = std::abs(ratio) * (size.x / 2.f);
    float barX  = (ratio >= 0.f)
                  ? pos.x + size.x / 2.f
                  : pos.x + size.x / 2.f - barW;
    sf::RectangleShape bar({ barW, size.y });
    bar.setFillColor(col);
    bar.setPosition(barX, pos.y);
    win.draw(bar);

    sf::RectangleShape mid({ 1.5f, size.y + 4.f });
    mid.setFillColor({100, 102, 115});
    mid.setPosition(pos.x + size.x / 2.f - 0.75f, pos.y - 2.f);
    win.draw(mid);
}

void Renderer::drawPanel(const Robot& r, const IMUData& imu,
                          int idx, const std::string& status_msg) {
    sf::Color col = (idx == 0) ? P1_COL : P2_COL;
    float px = (idx == 0) ? 10.f : WIN_W - PANEL_W - 10.f;
    float py = 20.f, pw = PANEL_W;

    sf::RectangleShape panel({pw, WIN_H - 40.f});
    panel.setFillColor(PANEL_BG);
    panel.setOutlineColor({60, 62, 72});
    panel.setOutlineThickness(1.f);
    panel.setPosition(px, py);
    win_.draw(panel);

    std::string title = (idx == 0) ? "Joueur 1" : "Joueur 2";
    sf::Text t = makeText(title, 18, col, {px + 12.f, py + 12.f});
    t.setStyle(sf::Text::Bold);
    win_.draw(t);

    sf::RectangleShape sep({pw - 24.f, 1.f});
    sep.setFillColor({70, 72, 85});
    sep.setPosition(px + 12.f, py + 42.f);
    win_.draw(sep);

    float y = py + 54.f;
    auto row = [&](const std::string& label, const std::string& val) {
        win_.draw(makeText(label, 13, TEXT_SEC, {px + 14.f, y}));
        sf::Text vt = makeText(val, 13, TEXT_PRI, {0, 0});
        vt.setPosition(px + pw - 14.f - vt.getLocalBounds().width, y);
        win_.draw(vt);
        y += 22.f;
    };
    auto fmt = [](float v, int dec = 2) {
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(dec) << v;
        return ss.str();
    };

    win_.draw(makeText("IMU", 12, TEXT_MUT, {px + 14.f, y})); y += 20.f;
    row("Roll",  fmt(imu.roll,  1) + "°");
    row("Pitch", fmt(imu.pitch, 1) + "°");

    float bw = pw - 28.f, bh = 8.f, bx = px + 14.f;
    win_.draw(makeText("roll → Y", 11, TEXT_MUT, {bx, y})); y += 16.f;
    drawBar(win_, imu.roll, 45.f, {bx, y}, {bw, bh}, col); y += 18.f;
    win_.draw(makeText("pitch → X", 11, TEXT_MUT, {bx, y})); y += 16.f;
    drawBar(win_, imu.pitch, 45.f, {bx, y}, {bw, bh}, col); y += 22.f;

    win_.draw(makeText("Charge tong", 11, TEXT_MUT, {bx, y})); y += 16.f;
    sf::RectangleShape chargeBg({bw, 12.f});
    chargeBg.setFillColor({60, 62, 72});
    chargeBg.setPosition(bx, y);
    win_.draw(chargeBg);
    sf::RectangleShape chargeFill({bw * std::clamp(r.charge / MAX_CHARGE, 0.f, 1.f), 12.f});
    chargeFill.setFillColor(col);
    chargeFill.setPosition(bx, y);
    win_.draw(chargeFill);
    sf::Text chargeTxt = makeText(std::to_string(int(std::round(r.charge * 100.f))) + "%", 10, TEXT_PRI, {0, 0});
    chargeTxt.setPosition(bx + bw - chargeTxt.getLocalBounds().width - 4.f, y - 1.f);
    win_.draw(chargeTxt);
    y += 26.f;

    win_.draw(makeText("Dash", 11, TEXT_MUT, {bx, y})); y += 16.f;
    float dashRatio = 1.f - std::clamp(r.dash_cd / DASH_COOLDOWN, 0.f, 1.f);
    sf::RectangleShape dashBg({bw, 12.f});
    dashBg.setFillColor({60, 62, 72});
    dashBg.setPosition(bx, y);
    win_.draw(dashBg);
    sf::RectangleShape dashFill({bw * dashRatio, 12.f});
    dashFill.setFillColor(col);
    dashFill.setPosition(bx, y);
    win_.draw(dashFill);
    std::string dashText = (r.dash_cd <= 0.f) ? "OK" : std::to_string(int(std::ceil(r.dash_cd))) + "s";
    sf::Text dashTxt = makeText(dashText, 10, TEXT_PRI, {0, 0});
    dashTxt.setPosition(bx + bw - dashTxt.getLocalBounds().width - 4.f, y - 1.f);
    win_.draw(dashTxt);
    y += 26.f;

    sep.setPosition(px + 12.f, y); win_.draw(sep); y += 12.f;

    win_.draw(makeText("Position", 12, TEXT_MUT, {px + 14.f, y})); y += 20.f;
    row("x", fmt(r.pos.x));
    row("y", fmt(r.pos.y));
    win_.draw(makeText("Vitesse", 12, TEXT_MUT, {px + 14.f, y})); y += 20.f;
    row("vx", fmt(r.vel.x));
    row("vy", fmt(r.vel.y));

    sep.setPosition(px + 12.f, y); win_.draw(sep); y += 12.f;

    win_.draw(makeText("Victoires", 12, TEXT_MUT, {px + 14.f, y})); y += 20.f;
    sf::Text sc = makeText(std::to_string(r.score), 32, col, {0, 0});
    sc.setStyle(sf::Text::Bold);
    sc.setPosition(px + pw/2.f - sc.getLocalBounds().width/2.f, y);
    win_.draw(sc); y += 50.f;

    sep.setPosition(px + 12.f, y); win_.draw(sep); y += 12.f;

    win_.draw(makeText("MQTT topic", 11, TEXT_MUT, {px + 14.f, y})); y += 18.f;
    std::string topic = (idx == 0) ? "sumo/p1/imu" : "sumo/p2/imu";
    win_.draw(makeText(topic, 11, TEXT_SEC, {px + 14.f, y})); y += 18.f;
    win_.draw(makeText("{roll:f, pitch:f, clicked:b, dash:b}", 10, TEXT_MUT, {px + 14.f, y}));
}

// ─────────────────────────────────────────────────────────
//  DRAW PRINCIPAL
// ─────────────────────────────────────────────────────────

void Renderer::draw(const GameState& gs,
                    const IMUData imu[2],
                    const std::string& status_msg) {
    win_.clear(BG);
    drawArena();

    drawGrenades(gs);

    // Robots — détecte qui est tombé pour l'animation
    for (int i = 0; i < 2; i++) {
        bool is_loser = gs.round_over && (i != winner_idx_);
        float fall_t  = is_loser ? win_timer_ * 1.5f : 0.f;
        drawRobot(gs.robots[i], i, is_loser, fall_t);
    }

    drawParticles();

    drawPanel(gs.robots[0], imu[0], 0, status_msg);
    drawPanel(gs.robots[1], imu[1], 1, status_msg);

    // Header
    std::string header = "Manche " + std::to_string(gs.round)
                       + "   |   "
                       + std::to_string(gs.robots[0].score)
                       + " — "
                       + std::to_string(gs.robots[1].score);
    sf::Text hdr = makeText(header, 16, TEXT_SEC, {0, 0});
    hdr.setPosition(ARENA_CX - hdr.getLocalBounds().width / 2.f, 8.f);
    win_.draw(hdr);

    // Overlay victoire par-dessus tout
    drawWinOverlay(gs);

    win_.display();
}