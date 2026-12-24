#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace features::server_browser {
    struct server_info_t {
        std::string name;
        std::string map;
        std::string address;
        std::string connect_address;
        int players = 0;
        int max_players = 0;
        bool online = true;
        bool private_server = false;
    };

    void initialize();
    void shutdown();
    void refresh();
    void on_frame();
    void draw();
    std::vector<server_info_t> snapshot();
}
