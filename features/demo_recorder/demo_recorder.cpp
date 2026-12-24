#include "demo_recorder.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>

#include "../../includes/imgui/imgui.h"
#include "../../sdk/sdk.hpp"
#include "../../menu/config/config.hpp"

namespace {
    bool g_recording = false;
    bool g_waiting_for_spawn = false;
    std::string g_nick = "unknown";
    std::string g_map = "-";
    std::string g_date = "-";
    std::string g_time = "-";
    std::string g_file = "-";
    int g_last_team = 0;

    std::string safe_name(const std::string& value) {
        std::string out = value.empty() ? "player" : value;
        std::replace_if(out.begin(), out.end(), [](unsigned char c) {
            return !(std::isalnum(c) || c == '_' || c == '-');
        }, '_');
        return out.substr(0, 48);
    }

    std::string compact_map_name(const std::string& value) {
        std::string out;
        for (const unsigned char c : value) {
            if (std::isalnum(c))
                out.push_back(static_cast<char>(std::tolower(c)));
        }
        return out.empty() ? "unknown" : out.substr(0, 32);
    }

    void set_timestamp() {
        const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm local{};
        localtime_s(&local, &now);
        std::ostringstream date, time;
        date << std::put_time(&local, "%d%b");
        time << std::put_time(&local, "%H-%M");
        g_date = date.str();
        g_time = time.str();
    }

    void update_nick() {
        if (!interfaces::engine) return;
        const int index = interfaces::engine->get_local_player();
        player_info_t info{};
        if (index > 0) {
            interfaces::engine->get_player_info(index, &info);
            if (info.name[0]) g_nick = info.name;
        }
    }

    void start() {
        if (g_recording || !interfaces::engine || !interfaces::engine->is_in_game()) return;
        update_nick();
        const char* level = interfaces::engine->get_level_name_short();
        if (level && level[0])
            g_map = level;
        else if (g_map.empty() || g_map == "-")
            g_map = "unknown";
        set_timestamp();
		g_file = safe_name(g_nick) + "_" + compact_map_name(g_map) + "_" + g_date + "_" + g_time;
		interfaces::engine->execute_cmd((std::string("record ") + g_file).c_str(), true);
		g_recording = true;
		g_waiting_for_spawn = false;
		if (interfaces::chat_element)
			interfaces::chat_element->chatprintf("%cRecording %s.dem", '\x07', g_file.c_str());
	}

    void stop() {
        if (!g_recording || !interfaces::engine) return;
        interfaces::engine->execute_cmd("stop", true);
        g_recording = false;
        g_waiting_for_spawn = false;
    }
}

namespace features::demo_recorder {
    void initialize() {
        g_recording = false;
        g_waiting_for_spawn = false;
        g_last_team = 0;
        g_nick = "unknown";
        g_map = g_date = g_time = g_file = "-";
    }

    void update() {
        if (!interfaces::engine) return;
        if (!interfaces::engine->is_in_game()) {
            if (g_recording) stop();
            g_last_team = 0;
            g_waiting_for_spawn = false;
            return;
        }

        update_nick();
        auto* local = player_t::get_local_player(true);
        const int team = local ? local->team() : 0;
        if (team < 2 || team > 3) {
            if (g_recording) stop();
            g_waiting_for_spawn = false;
        } else if (c::misc::auto_demo_recorder && !g_recording) {
            // Community servers can reject `record` before the first spawn.
            // Keep checking until the player is alive instead of making a
            // one-shot attempt when the team is selected during warmup.
            g_waiting_for_spawn = true;
            if (local && local->is_alive()) start();
        }
        g_last_team = team;
    }

    void on_level_init(const char* map) {
        if (g_recording) stop();
        g_map = map ? map : "unknown";
        g_last_team = 0;
        g_waiting_for_spawn = false;
    }

    void on_level_shutdown() {
        stop();
        g_last_team = 0;
        g_waiting_for_spawn = false;
    }

    void draw() {
        ImGui::Checkbox("enable automatic demo recorder", &c::misc::auto_demo_recorder);
        ImGui::TextUnformatted("The demo starts automatically after your first spawn.");
        ImGui::Separator();
        ImGui::Text("status: %s", g_recording ? "RECORDING" : (g_waiting_for_spawn ? "waiting for first spawn" : "waiting for team"));
        ImGui::Text("account nick: %s", g_nick.c_str());
        ImGui::Text("date: %s", g_date.c_str());
        ImGui::Text("time: %s", g_time.c_str());
        ImGui::Text("map: %s", g_map.c_str());
        ImGui::Text("file: %s.dem", g_file.c_str());
    }
}
