#include "parser.hpp"
#include <cstdint>

namespace {
std::string safe_string(const nlohmann::json& obj, const char* key, const std::string& fallback) {
	if (obj.is_object() && obj.contains(key) && obj[key].is_string()) {
		return obj[key].get<std::string>();
	}
	return fallback;
}

int64_t safe_int64(const nlohmann::json& obj, const char* key, int64_t fallback = 0) {
	if (obj.is_object() && obj.contains(key) && obj[key].is_number_integer()) {
		return obj[key].get<int64_t>();
	}
	return fallback;
}

bool log_vk_error(const nlohmann::json& j) {
	if (j.is_object() && j.contains("error") && j["error"].is_object()) {
		int code = static_cast<int>(safe_int64(j["error"], "error_code", 0));
		std::string msg = safe_string(j["error"], "error_msg", "Unknown error");
		std::cerr << "VK API error " << code << ": " << msg << "\n";
		return true;
	}
	return false;
}
} // namespace

std::vector<Track> parse_music_list(const std::string& json_raw, int* raw_count) {
	std::vector<Track> tracks;
	if (raw_count) *raw_count = 0;
	if (json_raw.empty()) return tracks;

	try {
		auto j = nlohmann::json::parse(json_raw);
		if (log_vk_error(j)) {
			return tracks;
		}

		if (j.is_object() && j.contains("response")) {
			const nlohmann::json* items = nullptr;
			if (j["response"].is_object() && j["response"].contains("items") && j["response"]["items"].is_array()) {
				items = &j["response"]["items"];
			} else if (j["response"].is_array()) {
				// Methods like audio.getStreamMixAudios return tracks directly as response array.
				items = &j["response"];
			}

			if (items) {
				if (raw_count) *raw_count = static_cast<int>(items->size());

				for (const auto& item : *items) {
					if (!item.is_object()) continue;
					Track t;
					t.artist = safe_string(item, "artist", "Unknown artist");
					t.title = safe_string(item, "title", "Unknown title");
					t.url = safe_string(item, "url", "");

					if (!t.url.empty()) {
						tracks.push_back(t);
					}
				}

				if (!items->empty() && tracks.empty()) {
					std::cerr << "VK returned " << items->size() << " tracks, but all audio URLs are empty (restricted or unsupported client).\n";
				}
			}
		}
	} catch (const nlohmann::json::exception& e) {
		std::cerr << "\nJSON parse error: " << e.what() << '\n';
	}

	return tracks;
}

std::vector<Playlist> parse_playlist(const std::string& json_raw) {
	std::vector<Playlist> playlists;
	if (json_raw.empty()) return playlists;

	try {
		auto j = nlohmann::json::parse(json_raw);
		if (log_vk_error(j)) {
			return playlists;
		}

		if (j.is_object() && j.contains("response") && j["response"].is_object() &&
			j["response"].contains("items") && j["response"]["items"].is_array()) {
			for (const auto& item : j["response"]["items"]) {
				if (!item.is_object()) continue;
				Playlist p;
				int64_t id = safe_int64(item, "id", 0);
				int64_t owner_id = safe_int64(item, "owner_id", 0);

				p.id = std::to_string(id);
				p.title = safe_string(item, "title", "Unknown title");
				p.owner_id = std::to_string(owner_id);
				p.access_key = safe_string(item, "access_key", "");

				if (id != 0) {
					playlists.push_back(p);
				}
			}
		}
	} catch (const nlohmann::json::exception& e) {
		std::cerr << "\nJSON parse error: " << e.what() << '\n';
	}

	return playlists;
}

