#include "mqtt_handler.hpp"
#include <stdexcept>
#include <iostream>

bool parseIMUPayload(const std::string& payload, IMUData& out) {
    try {
        auto findValueStart = [&](const std::string& key) -> size_t {
            size_t pos = payload.find("\"" + key + "\"");
            if (pos == std::string::npos) throw std::runtime_error("key not found: " + key);
            pos = payload.find(':', pos);
            if (pos == std::string::npos) throw std::runtime_error("no colon after " + key);
            return pos + 1;
        };
        auto extractFloat = [&](const std::string& key) -> float {
            return std::stof(payload.substr(findValueStart(key)));
        };
        auto extractBoolOptional = [&](const std::string& key) -> bool {
            size_t keyPos = payload.find("\"" + key + "\"");
            if (keyPos == std::string::npos) return false;
            size_t pos = payload.find(':', keyPos);
            if (pos == std::string::npos) return false;
            std::string v = payload.substr(pos + 1);
            v.erase(0, v.find_first_not_of(" \t\n\r"));
            return v.rfind("true", 0) == 0 || v.rfind("1", 0) == 0;
        };

        out.roll    = extractFloat("roll");
        out.pitch   = extractFloat("pitch");
        out.clicked = extractBoolOptional("clicked");
        out.dash    = extractBoolOptional("dash");
        return true;
    } catch (const std::exception& e) {
        std::cerr << "[MQTT] parse error: " << e.what() << std::endl;
        return false;
    }
}

int topicToPlayerId(const std::string& topic) {
    if (topic == "sumo/p1/imu") return 0;
    if (topic == "sumo/p2/imu") return 1;
    return -1;
}

MQTTHandler::MQTTHandler(const std::string& broker_url,
                         const std::string& client_id,
                         IMUCallback on_imu)
    : client_(broker_url, client_id)
    , on_imu_(std::move(on_imu))
{
    conn_opts_.set_clean_session(true);
    conn_opts_.set_keep_alive_interval(20);

    // Lambda direct — plus fiable que l'heritage mqtt::callback sur Paho 1.2
    client_.set_message_callback([this](mqtt::const_message_ptr msg) {
        const std::string& topic   = msg->get_topic();
        const std::string& payload = msg->to_string();

        std::cout << "[MQTT] recu  topic='" << topic
                  << "'  payload='" << payload << "'" << std::endl;

        int player = topicToPlayerId(topic);
        if (player < 0) return;

        IMUData data;
        if (parseIMUPayload(payload, data)) {
            std::cout << "[MQTT] OK  roll=" << data.roll
                      << "  pitch=" << data.pitch
                      << "  clicked=" << (data.clicked ? "true" : "false")
                      << "  dash=" << (data.dash ? "true" : "false")
                      << std::endl;
            on_imu_(player, data);
        } else {
            std::cerr << "[MQTT] parse FAILED: '" << payload << "'" << std::endl;
        }
    });
}

void MQTTHandler::start() {
    std::cout << "[MQTT] Connexion..." << std::endl;
    client_.connect(conn_opts_)->wait();
    std::cout << "[MQTT] Connecte. Subscribe sur sumo/+/imu" << std::endl;
    client_.subscribe("sumo/+/imu", 0)->wait();
    std::cout << "[MQTT] Subscribe OK" << std::endl;
}

void MQTTHandler::stop() {
    client_.disconnect()->wait();
    std::cout << "[MQTT] Deconnecte." << std::endl;
}