#include "server_browser.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "../../includes/imgui/imgui.h"
#include "../../includes/nlohmann/json.hpp"
#include "../../sdk/sdk.hpp"

#pragma comment(lib, "winhttp.lib")

namespace {
    constexpr wchar_t kSavageHost[] = L"api.savagepro.com.br";
    constexpr wchar_t kSavagePath[] = L"/servers/csgo";
    constexpr wchar_t kGameTrackerHost[] = L"www.gametracker.com";
    constexpr wchar_t kGameTrackerPath[] = L"/search/csgo/BR/?query=SAVAGESERVIDORES";

    std::mutex g_mutex;
    std::vector<features::server_browser::server_info_t> g_servers;
    std::atomic_bool g_refreshing{ false };
    std::atomic_bool g_running{ true };
    std::chrono::steady_clock::time_point g_last_refresh{};
    std::chrono::steady_clock::time_point g_last_attempt{};
    std::string g_error;
    DWORD g_http_status = 0;
    std::mutex g_connect_mutex;
    std::string g_pending_connect;

    bool read_response(HINTERNET request, std::string& body) {
        DWORD available = 0;
        while (WinHttpQueryDataAvailable(request, &available) && available != 0) {
            std::string chunk(available, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(request, chunk.data(), available, &read)) return false;
            chunk.resize(read);
            body += chunk;
        }
        return true;
    }

    bool http_get(const wchar_t* host, const wchar_t* path, const wchar_t* accept,
        std::string& body, DWORD& status) {
        HINTERNET session = WinHttpOpen(L"PONIKO/servers", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!session) return false;
        WinHttpSetTimeouts(session, 4000, 4000, 4000, 4000);

        HINTERNET connection = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (!connection) {
            WinHttpCloseHandle(session);
            return false;
        }

        HINTERNET request = WinHttpOpenRequest(connection, L"GET", path, nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
        if (!request) {
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            return false;
        }

        std::wstring headers = L"User-Agent: PONIKO/1.0\r\nAccept: ";
        headers += accept;
        headers += L"\r\nOrigin: https://savagepro.com.br\r\n";
        WinHttpAddRequestHeaders(request, headers.c_str(), static_cast<DWORD>(-1L),
            WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);

        const bool sent = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) != FALSE;
        const bool received = sent && WinHttpReceiveResponse(request, nullptr) != FALSE;
        if (!received) {
            WinHttpCloseHandle(request);
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            return false;
        }

        DWORD status_size = sizeof(status);
        const bool got_status = WinHttpQueryHeaders(request,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size, WINHTTP_NO_HEADER_INDEX) != FALSE;
        const bool read = got_status && read_response(request, body);
        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return read;
    }

    std::string clean_html(const std::string& value) {
        std::string text;
        bool in_tag = false;
        for (const char c : value) {
            if (c == '<') in_tag = true;
            else if (c == '>') in_tag = false;
            else if (!in_tag) text += c;
        }
        const std::pair<const char*, const char*> entities[] = {
            { "&amp;", "&" }, { "&gt;", ">" }, { "&lt;", "<" }, { "&nbsp;", " " }
        };
        for (const auto& entity : entities) {
            std::string::size_type pos = 0;
            while ((pos = text.find(entity.first, pos)) != std::string::npos) {
                text.replace(pos, std::strlen(entity.first), entity.second);
                pos += std::strlen(entity.second);
            }
        }
        const auto first = text.find_first_not_of(" \t\r\n");
        const auto last = text.find_last_not_of(" \t\r\n");
        return first == std::string::npos ? std::string{} : text.substr(first, last - first + 1);
    }

    std::vector<std::string> cells_in_row(const std::string& row) {
        std::vector<std::string> cells;
        std::size_t pos = 0;
        while ((pos = row.find("<td", pos)) != std::string::npos) {
            const auto content_start = row.find('>', pos);
            if (content_start == std::string::npos) break;
            const auto content_end = row.find("</td>", content_start + 1);
            if (content_end == std::string::npos) break;
            cells.push_back(clean_html(row.substr(content_start + 1, content_end - content_start - 1)));
            pos = content_end + 5;
        }
        return cells;
    }

    int mix_number(const std::string& name) {
        const auto hash = name.find('#');
        if (hash == std::string::npos) return 0;
        const auto first_digit = name.find_first_of("0123456789", hash + 1);
        if (first_digit == std::string::npos) return 0;
        return std::atoi(name.c_str() + first_digit);
    }

    bool safe_address(const std::string& address) {
        if (address.empty() || address.size() > 64) return false;
        return std::all_of(address.begin(), address.end(), [](unsigned char c) {
            return std::isalnum(c) || c == '.' || c == ':' || c == '-' || c == '_';
        });
    }

    std::vector<features::server_browser::server_info_t> parse_gametracker(const std::string& body) {
        std::vector<features::server_browser::server_info_t> next;
        std::size_t row_pos = 0;
        while ((row_pos = body.find("<tr", row_pos)) != std::string::npos) {
            const auto row_end = body.find("</tr>", row_pos);
            if (row_end == std::string::npos) break;
            const auto cells = cells_in_row(body.substr(row_pos, row_end - row_pos + 5));
            row_pos = row_end + 5;
            if (cells.size() < 8) continue;

            const std::string source_name = cells[2];
            std::string upper_name = source_name;
            std::transform(upper_name.begin(), upper_name.end(), upper_name.begin(),
                [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
            const int number = mix_number(source_name);
            if (upper_name.find("MIX") == std::string::npos || number < 1 || number > 13)
                continue;

            features::server_browser::server_info_t server;
            server.name = "SAVAGESERVIDORES MIX #" + std::to_string(number);
            server.map = cells[7].empty() ? "-" : cells[7];
            server.address = cells[6];
            server.connect_address = server.address;
            const auto slash = cells[3].find('/');
            try {
				server.players = (std::max)(0, std::stoi(cells[3].substr(0, slash)));
				server.max_players = slash == std::string::npos ? 0 :
					(std::max)(0, std::stoi(cells[3].substr(slash + 1)));
            } catch (...) {
                server.players = 0;
                server.max_players = 0;
            }
            server.online = safe_address(server.connect_address);
            if (server.online) next.push_back(std::move(server));
        }
        return next;
    }

    void worker() {
        std::string body;
        DWORD savage_status = 0;
        std::vector<features::server_browser::server_info_t> next;
        const bool savage_ok = http_get(kSavageHost, kSavagePath, L"application/json", body, savage_status);

        if (savage_ok && savage_status == 200) {
            try {
                const auto payload = nlohmann::json::parse(body);
                for (const auto& group : payload) {
                    if (group.value("category", "") != "5X5") continue;
                    for (const auto& item : group.value("serversInfos", nlohmann::json::array())) {
                        const std::string source_name = item.value("name", "");
                        const int number = mix_number(source_name);
                        if (number < 1 || number > 13) continue;

                        features::server_browser::server_info_t server;
                        server.name = "SAVAGESERVIDORES MIX #" + std::to_string(number);
                        server.map = item.value("map", "-");
                        server.address = item.value("ipFormatted", item.value("ip", ""));
                        server.connect_address = server.address;
                        server.players = (std::max)(0, item.value("players", 0));
                        server.max_players = (std::max)(0, item.value("playersTotal", 0));
                        server.private_server = item.value("isPrivate", false);
                        server.online = safe_address(server.connect_address);
                        if (server.online) next.push_back(std::move(server));
                    }
                }
            } catch (...) {
                next.clear();
            }
        }

        if (next.empty()) {
            body.clear();
            DWORD gametracker_status = 0;
            if (!http_get(kGameTrackerHost, kGameTrackerPath, L"text/html", body, gametracker_status) ||
                gametracker_status != 200) {
                throw std::runtime_error("Savage API HTTP " + std::to_string(savage_status) +
                    "; GameTracker fallback HTTP " + std::to_string(gametracker_status));
            }
            next = parse_gametracker(body);
            if (next.empty()) throw std::runtime_error("GameTracker returned no MIX servers");
        }

        std::sort(next.begin(), next.end(), [](const auto& left, const auto& right) {
            return mix_number(left.name) < mix_number(right.name);
        });

        {
            std::lock_guard lock(g_mutex);
            g_servers = std::move(next);
            g_error.clear();
            g_http_status = 200;
            g_last_refresh = std::chrono::steady_clock::now();
        }
    }
}

namespace features::server_browser {
    void initialize() { g_running = true; refresh(); }
    void shutdown() { g_running = false; }

    void refresh() {
        if (!g_running || g_refreshing.exchange(true)) return;
        {
            std::lock_guard lock(g_mutex);
            g_last_attempt = std::chrono::steady_clock::now();
        }
        std::thread([] {
            try { worker(); }
            catch (const std::exception& e) {
                std::lock_guard lock(g_mutex);
                g_error = e.what();
                g_http_status = 0;
            }
            g_refreshing = false;
        }).detach();
    }

    void on_frame() {
        std::string address;
        {
            std::lock_guard lock(g_connect_mutex);
            address.swap(g_pending_connect);
        }
        if (!address.empty() && interfaces::engine) {
            const std::string command = "connect " + address;
            interfaces::engine->execute_cmd(command.c_str(), true);
        }
    }

    std::vector<server_info_t> snapshot() {
        std::lock_guard lock(g_mutex);
        return g_servers;
    }

    void draw() {
        std::string error;
        {
            std::lock_guard lock(g_mutex);
            error = g_error;
        }

        ImGui::TextUnformatted("SavageServidores API / GameTracker | CS:GO Brasil");
        ImGui::SameLine();
        if (ImGui::Button("refresh##servers")) refresh();
        ImGui::SameLine();
        ImGui::TextUnformatted(g_refreshing ? "updating..." : "live");

        if (!error.empty()) ImGui::TextColored(ImVec4(1.f, .25f, .25f, 1.f), "%s", error.c_str());

        const auto servers = snapshot();
        ImGui::Text("servers received: %d | live data", static_cast<int>(servers.size()));
        ImGui::BeginChild("server_list_scroll", ImVec2(0, 0), false,
            ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_AlwaysVerticalScrollbar);
        if (ImGui::BeginTable("server_list", 4,
            ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
            ImVec2(420.f, 0.f))) {
            ImGui::TableSetupColumn("server", ImGuiTableColumnFlags_WidthFixed, 165.f);
            ImGui::TableSetupColumn("map", ImGuiTableColumnFlags_WidthFixed, 115.f);
            ImGui::TableSetupColumn("players", ImGuiTableColumnFlags_WidthFixed, 45.f);
            ImGui::TableSetupColumn("connect", ImGuiTableColumnFlags_WidthFixed, 70.f);
            ImGui::TableHeadersRow();
            for (const auto& server : servers) {
                ImGui::TableNextRow();
                ImGui::PushID(server.connect_address.c_str());
                ImGui::TableNextColumn(); ImGui::TextUnformatted(server.name.c_str());
                ImGui::TableNextColumn(); ImGui::TextUnformatted(server.map.c_str());
                ImGui::TableNextColumn();
                const ImVec4 players_color = server.players <= 0
                    ? ImVec4(1.f, 1.f, 1.f, 1.f)
                    : (server.max_players > 0 && server.players >= server.max_players
                        ? ImVec4(1.f, .15f, .15f, 1.f)
                        : ImVec4(1.f, .85f, .1f, 1.f));
                ImGui::TextColored(players_color, "%d/%d", server.players, server.max_players);
                if (ImGui::BeginPopupContextItem("players_context")) {
                    ImGui::TextUnformatted(server.name.c_str());
                    ImGui::Separator();
                    ImGui::Text("players: %d/%d", server.players, server.max_players);
                    ImGui::Separator();
                    ImGui::TextWrapped("A fonte fornece a contagem atual, mas nao disponibiliza os nomes individuais.");
                    ImGui::EndPopup();
                }
                ImGui::TableNextColumn();
                const bool can_connect = server.online && !server.private_server && safe_address(server.connect_address);
                if (ImGui::SmallButton("connect") && can_connect) {
                    std::lock_guard lock(g_connect_mutex);
                    g_pending_connect = server.connect_address;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        ImGui::EndChild();
        if (servers.empty() && !g_refreshing) ImGui::TextUnformatted("no MIX servers received");
    }
}
