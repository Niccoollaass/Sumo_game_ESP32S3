#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include "game.hpp"

constexpr float WIN_W       = 900.f;
constexpr float WIN_H       = 650.f;
constexpr float ARENA_CX    = 450.f;
constexpr float ARENA_CY    = 330.f;
constexpr float RING_PX     = 250.f;
constexpr float ROBOT_PX    = 32.f;   // ↑ agrandi pour look sumo
constexpr float PANEL_W     = 200.f;

inline sf::Vector2f toScreen(float gx, float gy) {
    float scale = RING_PX / RING_RADIUS;
    return { ARENA_CX + gx * scale, ARENA_CY + gy * scale };
}

// Particule (poussière, étoiles)
struct Particle {
    sf::Vector2f pos;
    sf::Vector2f vel;
    float        life;
    float        life_max;
    float        size;
    sf::Color    color;
};

class Renderer {
public:
    explicit Renderer(sf::RenderWindow& win);

    void draw(const GameState& gs,
              const IMUData imu[2],
              const std::string& status_msg);

    // Effets à déclencher depuis main.cpp
    void triggerWin(int winner_idx);
    void triggerCollision(sf::Vector2f screen_pos, float intensity);

    // Appelé chaque frame avec dt (avant draw)
    void update(float dt);

private:
    sf::RenderWindow& win_;
    sf::Font          font_;

    // État animations
    float                 win_timer_   = 0.f;   // temps depuis victoire
    int                   winner_idx_  = -1;
    std::vector<Particle> particles_;
    float                 anim_time_   = 0.f;   // pour pulsations diverses

    // helpers
    void drawArena();
    void drawRobot(const Robot& r, int idx, bool is_loser, float fall_t);
    void drawPanel(const Robot& r, const IMUData& imu,
                   int idx, const std::string& status_msg);
    void drawParticles();
    void drawGrenades(const GameState& gs);
    void drawWinOverlay(const GameState& gs);
    sf::Text makeText(const std::string& s, unsigned size,
                      sf::Color col, sf::Vector2f pos);

    void spawnParticles(sf::Vector2f pos, int count,
                        sf::Color col, float speed);
};