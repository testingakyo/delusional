#define WIN32_LEAN_AND_MEAN
#include "kill_sound.hpp"

#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "../../includes/imgui/imgui.h"
#include "../../sdk/sdk.hpp"
#include "../../menu/config/config.hpp"

#pragma comment(lib, "winmm.lib")

namespace {
    std::filesystem::path g_folder = R"(C:\PONIKO\kill_sounds)";
    std::vector<std::filesystem::path> g_sounds;
    std::vector<char> g_audio_buffer;
    std::mt19937 g_rng{ std::random_device{}() };

    bool load_scaled_wav(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file)
            return false;
        const auto size = file.tellg();
        if (size <= 0 || size > 64 * 1024 * 1024)
            return false;
        g_audio_buffer.resize(static_cast<size_t>(size));
        file.seekg(0);
        file.read(g_audio_buffer.data(), size);
        if (!file || g_audio_buffer.size() < 44 ||
            std::memcmp(g_audio_buffer.data(), "RIFF", 4) != 0 ||
            std::memcmp(g_audio_buffer.data() + 8, "WAVE", 4) != 0)
            return false;

        unsigned short bits = 0;
        size_t data_start = 0, data_size = 0;
        for (size_t offset = 12; offset + 8 <= g_audio_buffer.size();) {
            const auto* chunk = reinterpret_cast<const unsigned char*>(g_audio_buffer.data() + offset);
            const unsigned int chunk_size = chunk[4] | (chunk[5] << 8) | (chunk[6] << 16) | (chunk[7] << 24);
            const size_t payload = offset + 8;
            if (payload > g_audio_buffer.size() || chunk_size > g_audio_buffer.size() - payload)
                break;
            if (std::memcmp(chunk, "fmt ", 4) == 0 && chunk_size >= 16)
                bits = static_cast<unsigned short>(static_cast<unsigned char>(g_audio_buffer[payload + 14]) |
                    (static_cast<unsigned char>(g_audio_buffer[payload + 15]) << 8));
            else if (std::memcmp(chunk, "data", 4) == 0) {
                data_start = payload;
                data_size = chunk_size;
                break;
            }
            offset = payload + chunk_size + (chunk_size & 1u);
        }
        if (!data_start || !data_size || !bits)
            return false;

        const float gain = static_cast<float>(std::clamp(c::misc::kill_sound_volume, 0, 100)) / 100.f;
        if (bits == 8) {
            for (size_t i = data_start; i < data_start + data_size; ++i) {
                const int centered = static_cast<int>(static_cast<unsigned char>(g_audio_buffer[i])) - 128;
                g_audio_buffer[i] = static_cast<char>(std::clamp(static_cast<int>(centered * gain) + 128, 0, 255));
            }
        }
        else if (bits == 16) {
            for (size_t i = data_start; i + 1 < data_start + data_size; i += 2) {
                short sample = static_cast<short>(static_cast<unsigned char>(g_audio_buffer[i]) |
                    (static_cast<unsigned char>(g_audio_buffer[i + 1]) << 8));
                sample = static_cast<short>(sample * gain);
                g_audio_buffer[i] = static_cast<char>(sample & 0xff);
                g_audio_buffer[i + 1] = static_cast<char>((sample >> 8) & 0xff);
            }
        }
        return true;
    }

    void scan() {
        g_sounds.clear();
        std::error_code ec;
        std::filesystem::create_directories(g_folder, ec);
        for (const auto& entry : std::filesystem::directory_iterator(g_folder, ec)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".wav") g_sounds.push_back(entry.path());
        }
    }
}

namespace features::kill_sound {
    void initialize() { scan(); }
    void shutdown() {
        PlaySoundA(nullptr, nullptr, 0);
        g_audio_buffer.clear();
    }

    void on_player_death(int attacker_user_id) {
        if (!c::misc::kill_sound_enabled || !interfaces::engine || g_sounds.empty()) return;
        const int local_index = interfaces::engine->get_local_player();
        if (local_index <= 0) return;
        player_info_t info{};
        interfaces::engine->get_player_info(local_index, &info);
        if (info.userid != attacker_user_id) return;
        std::uniform_int_distribution<size_t> pick(0, g_sounds.size() - 1);
        if (!load_scaled_wav(g_sounds[pick(g_rng)]))
            return;
        PlaySoundA(g_audio_buffer.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }

    void draw() {
        ImGui::Checkbox("enable kill sound", &c::misc::kill_sound_enabled);
        ImGui::SliderInt("kill sound volume", &c::misc::kill_sound_volume, 0, 100, "%d%%");
        ImGui::TextUnformatted("Add .wav files manually to:");
        ImGui::TextUnformatted("C:\\PONIKO\\kill_sounds");
        if (ImGui::Button("rescan kill sounds")) scan();
        ImGui::SameLine();
        ImGui::Text("%d wav file(s)", static_cast<int>(g_sounds.size()));
    }
}
