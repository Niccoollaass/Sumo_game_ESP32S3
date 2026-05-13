#include <SFML/Graphics.hpp>
#include <iostream>
#include <mutex>
#include "game.hpp"
#include "mqtt_handler.hpp"
#include "renderer.hpp"

static IMUData    g_imu[2];
static int        g_click_events[2] = {0, 0};
static int        g_dash_events[2]  = {0, 0};
static std::mutex g_imu_mutex;

int main() {
    constexpr float FPS = 60.f;
    constexpr float DT  = 1.f / FPS;

    bool fullscreen = false;
    sf::RenderWindow window;

    auto createWindow = [&]() {
        if (fullscreen) {
            window.create(sf::VideoMode::getDesktopMode(),
                          "Sumo IMU",
                          sf::Style::Fullscreen);
        } else {
            window.create(sf::VideoMode((int)WIN_W, (int)WIN_H),
                          "Sumo IMU",
                          sf::Style::Titlebar | sf::Style::Close);
        }
        window.setFramerateLimit((int)FPS);
        window.setView(sf::View(sf::FloatRect(0.f, 0.f, WIN_W, WIN_H)));
    };

    createWindow();

    Renderer  renderer(window);
    GameState gs;
    std::string status_msg;

    MQTTHandler mqtt(
        "tcp://localhost:1883",
        "sumo_game",
        [&](int player, IMUData data) {
            std::lock_guard<std::mutex> lock(g_imu_mutex);
            g_imu[player] = data;
            if (data.clicked) g_click_events[player]++;
            if (data.dash)    g_dash_events[player]++;
        }
    );

    try {
        mqtt.start();
    } catch (const mqtt::exception& e) {
        std::cerr << "[MQTT] Erreur connexion: " << e.what() << "\n";
    }

    while (window.isOpen()) {
        sf::Event ev;
        while (window.pollEvent(ev)) {
            if (ev.type == sf::Event::Closed) window.close();
            if (ev.type == sf::Event::KeyPressed) {
                if (ev.key.code == sf::Keyboard::R) {
                    gs.resetRound();
                    { std::lock_guard<std::mutex> lock(g_imu_mutex);
                      g_imu[0] = g_imu[1] = {};
                      g_click_events[0] = g_click_events[1] = 0;
                      g_dash_events[0] = g_dash_events[1] = 0; }
                    status_msg.clear();
                    renderer.triggerWin(-1);  // reset overlay
                }
                if (ev.key.code == sf::Keyboard::F11) {
                    fullscreen = !fullscreen;
                    createWindow();
                }
                if (ev.key.code == sf::Keyboard::Escape) window.close();
            }
        }

        IMUData imu_snap[2];
        int click_events[2];
        int dash_events[2];
        { std::lock_guard<std::mutex> lock(g_imu_mutex);
          imu_snap[0] = g_imu[0];
          imu_snap[1] = g_imu[1];
          click_events[0] = g_click_events[0];
          click_events[1] = g_click_events[1];
          dash_events[0] = g_dash_events[0];
          dash_events[1] = g_dash_events[1];
          g_click_events[0] = g_click_events[1] = 0;
          g_dash_events[0] = g_dash_events[1] = 0; }

        if (!gs.round_over) {
            gs.updateDashCooldowns(DT);

            for (int i = 0; i < 2; i++)
                gs.robots[i].applyIMU(imu_snap[i], DT);

            for (int i = 0; i < 2; i++) {
                while (dash_events[i]-- > 0) {
                    if (gs.dash(i, imu_snap[i])) {
                        sf::Vector2f sp = toScreen(gs.robots[i].pos.x, gs.robots[i].pos.y);
                        renderer.triggerCollision(sp, 0.8f);
                    }
                }
            }

            for (int i = 0; i < 2; i++) {
                while (click_events[i]-- > 0) {
                    if (gs.throwGrenade(i, imu_snap[i])) {
                        sf::Vector2f sp = toScreen(gs.robots[i].pos.x, gs.robots[i].pos.y);
                        renderer.triggerCollision(sp, 0.35f);
                    }
                }
            }

            // Mémorise vitesses avant collision pour détecter un choc
            Vec2 v0_before = gs.robots[0].vel;
            Vec2 v1_before = gs.robots[1].vel;
            Vec2 p0 = gs.robots[0].pos, p1 = gs.robots[1].pos;
            float dist_before = std::sqrt((p1.x-p0.x)*(p1.x-p0.x) +
                                          (p1.y-p0.y)*(p1.y-p0.y));

            gs.resolveCollision();

            // Si choc détecté → particules au point de contact + charge de grenade
            if (dist_before < ROBOT_RADIUS * 2.f) {
                float dvx = gs.robots[0].vel.x - v0_before.x;
                float dvy = gs.robots[0].vel.y - v0_before.y;
                float impact = std::sqrt(dvx*dvx + dvy*dvy);
                if (impact > 0.05f) {
                    float mx = (gs.robots[0].pos.x + gs.robots[1].pos.x) / 2.f;
                    float my = (gs.robots[0].pos.y + gs.robots[1].pos.y) / 2.f;
                    sf::Vector2f sp = toScreen(mx, my);
                    renderer.triggerCollision(sp, std::min(1.5f, impact * 2.f));
                    gs.addContactCharge(CONTACT_CHARGE_GAIN + std::min(0.22f, impact * 0.18f));
                }
            }

            int grenade_hit = gs.updateGrenades(DT);
            if (grenade_hit >= 0) {
                sf::Vector2f sp = toScreen(gs.robots[grenade_hit].pos.x, gs.robots[grenade_hit].pos.y);
                renderer.triggerCollision(sp, 1.2f);
            }

            int loser = gs.checkOutOfRing();
            if (loser >= 0) {
                int winner = 1 - loser;
                gs.robots[winner].score++;
                gs.round_over = true;
                status_msg = "P" + std::to_string(winner + 1)
                           + " remporte la manche !  [R] pour rejouer";
                renderer.triggerWin(winner);
            }
        }

        renderer.update(DT);
        renderer.draw(gs, imu_snap, status_msg);
    }

    mqtt.stop();
    return 0;
}