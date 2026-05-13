#pragma once
#include "game.hpp"
#include <functional>
#include <string>
#include <mqtt/async_client.h>

using IMUCallback = std::function<void(int player_id, IMUData data)>;

bool parseIMUPayload(const std::string& payload, IMUData& out);
int  topicToPlayerId(const std::string& topic);

class MQTTHandler {
public:
    MQTTHandler(const std::string& broker_url,
                const std::string& client_id,
                IMUCallback on_imu);

    void start();
    void stop();

private:
    mqtt::async_client   client_;
    mqtt::connect_options conn_opts_;
    IMUCallback          on_imu_;
};