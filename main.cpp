#include "auth.hpp"
#include "network.hpp" //take text from vk
#include "parser.hpp" //do json to Track
#include "audio_engine.hpp" //start music play and manipulate it
#include "ui.hpp"

#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {
constexpr const char* DEFAULT_OWNER_ID = "587259366";

void print_known_vk_hint(int error_code) {
    if (error_code == 3) {
        std::cerr << "Note: VK returned error 3 (Unknown method passed) for audio.get.\n"
                  << "VK has restricted audio.* API methods for third-party/Kate Mobile tokens.\n";
    } else if (error_code == 2222) {
        std::cerr << "Note: VK returned error 2222 (API quota exceeded).\n"
                  << "The VK app client used by this token has exceeded its API request quota.\n";
    }
}

std::vector<Track> load_initial_mix(const std::string& token, int batches = 3) {
    std::vector<Track> mix_tracks;
    for (int i = 0; i < batches; ++i) {
        std::string raw = send_request("audio.getStreamMixAudios", "mix_id=common&count=10&https=1", token);
        auto chunk = parse_music_list(raw);
        if (chunk.empty()) break;

        for (auto& t : chunk) {
            bool duplicate = false;
            for (const auto& existing : mix_tracks) {
                if (existing.url == t.url || (existing.artist == t.artist && existing.title == t.title)) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                mix_tracks.push_back(std::move(t));
            }
        }
    }
    return mix_tracks;
}
} // namespace

int main(int argc, char* argv[]) {
    bool force_auth = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--auth") == 0) {
            force_auth = true;
        }
    }

    std::string my_token;
    if (force_auth) {
        if (!authorize_vk(my_token)) {
            return 1;
        }
    } else {
        my_token = load_token();
        if (my_token.empty()) {
            if (!authorize_vk(my_token)) {
                std::cerr << "Token not found after authorization.\n";
                return 1;
            }
        }
    }

    std::string my_id = DEFAULT_OWNER_ID;
    int raw_count = 0;
    std::string initial_params = std::string("count=15&https=1&owner_id=") + my_id;
    std::string music_raw = send_request("audio.get", initial_params, my_token, 0);
    int error_code = extract_vk_error_code(music_raw);

    if (error_code == 5) {
        std::cerr << "VK token is invalid or expired (error 5). Starting VK authorization...\n";
        if (authorize_vk(my_token)) {
            music_raw = send_request("audio.get", initial_params, my_token, 0);
            error_code = extract_vk_error_code(music_raw);
        }
    }

    std::vector<Track> playlist = parse_music_list(music_raw, &raw_count);
    bool start_in_mix = false;
    std::string initial_status;

    if (playlist.empty()) {
        print_known_vk_hint(error_code);
        std::cerr << "Trying VK Mix (audio.getStreamMixAudios) as fallback...\n";
        playlist = load_initial_mix(my_token, 3);
        if (playlist.empty()) {
            if (error_code == 0 && !music_raw.empty()) {
                std::cerr << "No playable tracks loaded from VK.\n";
            }
            return 1;
        }
        start_in_mix = true;
        if (error_code != 0) {
            initial_status = "audio.get unavailable (err " + std::to_string(error_code) + ") — playing VK Mix";
        } else {
            initial_status = "Switched to VK Mix";
        }
    } else {
        std::string detected_id = get_current_user_id(my_token);
        if (!detected_id.empty()) {
            my_id = detected_id;
        }
    }

    PlayerUI ui;
    ui.run(playlist, my_token, my_id, raw_count, start_in_mix, initial_status);

    return 0;
}
