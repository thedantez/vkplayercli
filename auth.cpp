#include "auth.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sys/stat.h>

namespace {
constexpr const char* VK_AUTH_URL =
    "https://oauth.vk.ru/authorize?client_id=6287487&display=page"
    "&redirect_uri=https://oauth.vk.ru/blank.html"
    "&scope=audio,offline"
    "&response_type=token&v=5.199";

std::string get_cmu_config_path() {
    const char* home = std::getenv("HOME");
    if (!home || home[0] == '\0') {
        return "";
    }
    return std::string(home) + "/.config/cmu/config.toml";
}

std::string read_token_from_file(const std::string& path) {
    if (path.empty()) return "";
    std::ifstream file(path);
    if (!file.is_open()) return "";

    std::string line;
    std::regex token_regex(R"(token\s*=\s*"([^\"]+)\")");
    std::smatch match;

    while (std::getline(file, line)) {
        if (std::regex_search(line, match, token_regex)) {
            return match[1].str();
        }
    }
    return "";
}

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}
} // namespace

std::string get_player_config_path() {
    const char* home = std::getenv("HOME");
    if (!home || home[0] == '\0') {
        return "";
    }
    return std::string(home) + "/.config/vkplayercli/config.toml";
}

std::string load_token() {
    std::string own_token = read_token_from_file(get_player_config_path());
    if (!own_token.empty()) {
        return own_token;
    }
    // Fallback to cmu token if user hasn't authorized vkplayercli separately yet.
    return read_token_from_file(get_cmu_config_path());
}

bool save_token(const std::string& token) {
    std::string path = get_player_config_path();
    if (path.empty()) {
        std::cerr << "HOME environment variable is not set\n";
        return false;
    }

    std::filesystem::path p(path);
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    if (ec) {
        std::cerr << "Failed to create config directory: " << ec.message() << "\n";
        return false;
    }

    std::ofstream file(path, std::ios::trunc);
    if (!file.is_open()) {
        std::cerr << "Failed to write config file: " << path << "\n";
        return false;
    }

    file << "token = \"" << token << "\"\n";
    file.close();
    if (!file) {
        std::cerr << "Failed to flush config file: " << path << "\n";
        return false;
    }

    // Restrict token file permissions to owner read/write (0600).
    chmod(path.c_str(), S_IRUSR | S_IWUSR);
    return true;
}

std::string parse_token_from_url(const std::string& raw_input) {
    std::string input = trim(raw_input);
    if (input.empty()) return "";

    std::regex token_regex(R"((?:^|[?#&])access_token=([^&#\s]+))");
    std::smatch match;
    if (std::regex_search(input, match, token_regex)) {
        return match[1].str();
    }
    return "";
}

bool authorize_vk(std::string& token_out) {
    std::cout << "Opening browser for VK authorization (scope=audio,offline)...\n"
              << "If the browser does not open, visit this URL manually:\n"
              << VK_AUTH_URL << "\n\n";

    std::string open_cmd = std::string("xdg-open '") + VK_AUTH_URL + "' >/dev/null 2>&1 &";
    int rc = std::system(open_cmd.c_str());
    (void)rc;

    std::cout << "Paste the redirect URL (or access_token=...) from your browser: " << std::flush;
    std::string input;
    if (!std::getline(std::cin, input)) {
        std::cerr << "\nNo input received.\n";
        return false;
    }

    std::string token = parse_token_from_url(input);
    if (token.empty()) {
        std::cerr << "Token not found in the provided URL.\n";
        return false;
    }

    if (!save_token(token)) {
        return false;
    }

    std::cout << "Token saved to " << get_player_config_path() << "\n";
    token_out = token;
    return true;
}
