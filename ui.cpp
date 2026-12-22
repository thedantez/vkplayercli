#include "ui.hpp"

namespace {
struct TerminalGuard {
	struct termios orig_t {};
	int orig_flags = 0;
	bool active = false;

	void enable() {
		if (active || !isatty(STDIN_FILENO)) return;
		if (tcgetattr(STDIN_FILENO, &orig_t) != 0) return;
		orig_flags = fcntl(STDIN_FILENO, F_GETFL, 0);
		if (orig_flags < 0) orig_flags = 0;

		struct termios t = orig_t;
		t.c_lflag &= ~(ICANON | ECHO);
		tcsetattr(STDIN_FILENO, TCSANOW, &t);
		fcntl(STDIN_FILENO, F_SETFL, orig_flags | O_NONBLOCK);
		active = true;
	}

	void disable() {
		if (!active) return;
		tcsetattr(STDIN_FILENO, TCSANOW, &orig_t);
		fcntl(STDIN_FILENO, F_SETFL, orig_flags);
		active = false;
	}

	~TerminalGuard() {
		disable();
	}
};
} // namespace

char PlayerUI::get_key(int timeout_ms) {
	struct pollfd fds;
	fds.fd = STDIN_FILENO;
	fds.events = POLLIN;
	int ret = poll(&fds, 1, timeout_ms);

	if (ret > 0 && (fds.revents & POLLIN)) {
		char buf = 0;
		if (read(STDIN_FILENO, &buf, 1) > 0) return buf;
	}
	return 0;
}

void PlayerUI::clear_console() {
	std::cout << "\033[2J\033[1;1H" << std::flush;
}

void PlayerUI::draw_header(const std::string& title) {
	int len = static_cast<int>(title.length());
	std::string line(len + 4, '-');

	std::cout << "\n\t" << line << "\n";
	std::cout << "\t| " << title << " |\n";
	std::cout << "\t" << line << "\n\n";
}

void PlayerUI::draw_tracks(const std::vector<Track>& playlist, int current_idx, int playing_idx) {
	clear_console();
	std::cout << "\n-----------------\n| VK TUI PLAYER |\n-----------------\n";
	draw_header(current_playlist_title);

	if (playlist.empty()) {
		std::cout << "    (no tracks loaded)\n";
	} else {
		int start = std::max(0, current_idx - 5);
		int end = std::min(static_cast<int>(playlist.size()), start + 15);

		for (int i = start; i < end; ++i) {
			if (i == current_idx) std::cout << "  > \033[1;37m";
			else if (i == playing_idx) std::cout << "  * ";
			else std::cout << "    ";

			std::cout << playlist[i].artist << " - " << playlist[i].title << "\033[0m\n";
		}
	}

	if (current_view == ViewState::MIX) {
		std::cout << "\n[j/k]: nav | [enter]: play | [space]: pause | [\\]: shuffle | [r]: more mix | [m]: library | [s]: save | [q]: quit\n";
	} else {
		std::cout << "\n[j/k]: nav | [enter]: play | [space]: pause | [\\]: shuffle | [m]: vk mix | [p]: playlists | [a]: all tracks | [s]: save | [q]: quit\n";
	}
	std::cout << "loaded: " << playlist.size() << " tracks | idx: " << current_idx << "\n";
	if (!status_message.empty()) {
		std::cout << "\n[" << status_message << "]\n";
	}
	std::cout << std::flush;
}

void PlayerUI::draw_playlists(const std::vector<Playlist>& playlists, int current_idx) {
	clear_console();
	std::cout << "\n-----------------\n| VK TUI PLAYER |\n-----------------\n";
	draw_header("PLAYLISTS");

	if (playlists.empty()) {
		std::cout << "    (no playlists found)\n";
	} else {
		int start = std::max(0, current_idx - 5);
		int end = std::min(static_cast<int>(playlists.size()), start + 15);

		for (int i = start; i < end; ++i) {
			if (i == current_idx) std::cout << "  > \033[1;37m";
			else std::cout << "    ";

			std::cout << playlists[i].title << "\033[0m\n";
		}
	}

	std::cout << "\n[j/k]: nav | [enter]: open | [space]: pause | [p]: tracks | [q]: quit\n";
	std::cout << "loaded: " << playlists.size() << " playlists | idx: " << current_idx << "\n";
	if (!status_message.empty()) {
		std::cout << "\n[" << status_message << "]\n";
	}
	std::cout << std::flush;
}

std::vector<Track> PlayerUI::get_all_tracks(const std::string& token, const std::string& owner_id, int& out_offset) {
	std::vector<Track> loaded_tracks;
	out_offset = 0;
	clear_console();
	int total_count = total_count_all_tracks(token, owner_id);
	if (total_count <= 0) {
		return loaded_tracks;
	}

	for (int offset = 0; offset < total_count; offset += 100) {
		clear_console();
		std::cout << "\n\tLoading all tracks: " << loaded_tracks.size() << " / " << total_count << "\n\n" << std::flush;
		std::string params = "count=100&https=1";
		if (!owner_id.empty()) params += "&owner_id=" + owner_id;
		auto json = send_request("audio.get", params, token, offset);
		int raw_count = 0;
		auto chunk = parse_music_list(json, &raw_count);
		if (raw_count == 0) break;
		out_offset = offset + raw_count;
		loaded_tracks.insert(loaded_tracks.end(), chunk.begin(), chunk.end());
	}
	clear_console();
	return loaded_tracks;
}

bool PlayerUI::save_playlist(const std::vector<Track>& playlist) {
	std::ofstream file("all_tracks.txt");
	if (!file.is_open()) {
		return false;
	}

	for (const auto& t : playlist) {
		file << t.artist << " - " << t.title << '\n';
	}

	return file.good();
}

int PlayerUI::fetch_mix_tracks(const std::string& token, std::vector<Track>& target, int batches) {
	int added = 0;
	for (int i = 0; i < batches; ++i) {
		std::string raw = send_request("audio.getStreamMixAudios", "mix_id=common&count=10&https=1", token);
		if (extract_vk_error_code(raw) != 0) {
			break;
		}
		auto chunk = parse_music_list(raw);
		if (chunk.empty()) break;

		for (auto& t : chunk) {
			bool duplicate = false;
			for (const auto& existing : target) {
				if (existing.url == t.url || (existing.artist == t.artist && existing.title == t.title)) {
					duplicate = true;
					break;
				}
			}
			if (!duplicate) {
				target.push_back(std::move(t));
				++added;
			}
		}
	}
	return added;
}

void PlayerUI::run(
	const std::vector<Track>& initial_playlist,
	const std::string& token,
	const std::string& owner_id,
	int initial_offset,
	bool start_in_mix,
	const std::string& initial_status
) {
	AudioPlayer player;
	player.start_event_loop();

	std::vector<Track> all_tracks = start_in_mix ? std::vector<Track>{} : initial_playlist;
	std::vector<Track> mix_tracks = start_in_mix ? initial_playlist : std::vector<Track>{};
	std::vector<Track> playlist_tracks;
	std::vector<Playlist> all_playlists;
	int all_tracks_offset = (!start_in_mix && initial_offset >= 0) ? initial_offset : static_cast<int>(all_tracks.size());

	current_view = start_in_mix ? ViewState::MIX : ViewState::TRACKS;
	current_playlist_title = start_in_mix ? "VK MIX" : "ALL TRACKS";
	status_message = initial_status;

	int track_idx = 0, playing_idx = -1, playlist_idx = 0;
	bool running = true;
	bool need_redraw = true;

	std::random_device rd;
	std::mt19937 g(rd());

	TerminalGuard term;
	term.enable();

	auto active_list = [&]() -> std::vector<Track>& {
		if (current_view == ViewState::VIEWPLAYLIST) return playlist_tracks;
		if (current_view == ViewState::MIX) return mix_tracks;
		return all_tracks;
	};

	auto fetch_more_tracks = [&](int count) {
		if (current_view != ViewState::TRACKS) return;
		std::string params = "count=" + std::to_string(count) + "&https=1";
		if (!owner_id.empty()) params += "&owner_id=" + owner_id;
		std::string more_ = send_request("audio.get", params, token, all_tracks_offset);
		int raw_count = 0;
		std::vector<Track> next_ = parse_music_list(more_, &raw_count);
		if (raw_count > 0) {
			all_tracks_offset += raw_count;
		}
		if (!next_.empty()) {
			all_tracks.insert(all_tracks.end(), next_.begin(), next_.end());
		}
	};

	while (running) {
		if (need_redraw) {
			if (current_view != ViewState::PLAYLISTS) {
				draw_tracks(active_list(), track_idx, playing_idx);
			} else {
				draw_playlists(all_playlists, playlist_idx);
			}
			need_redraw = false;
		}

		if (player.consume_track_error()) {
			status_message = "Playback error";
			need_redraw = true;
		}

		// Auto play next track
		if (player.is_track_finished()) {
			auto& list = active_list();
			if (!list.empty()) {
				int next_idx = (playing_idx >= 0 ? playing_idx : track_idx) + 1;
				if (current_view == ViewState::MIX && next_idx >= static_cast<int>(mix_tracks.size()) - 1) {
					fetch_mix_tracks(token, mix_tracks, 2);
				}
				if (next_idx >= static_cast<int>(list.size())) next_idx = 0;
				playing_idx = next_idx;
				track_idx = next_idx;

				player.play(list[playing_idx].url);
				status_message = "Playing: " + list[playing_idx].artist + " - " + list[playing_idx].title;
				need_redraw = true;

				if (current_view == ViewState::TRACKS && track_idx >= static_cast<int>(all_tracks.size()) - 2) {
					fetch_more_tracks(10);
				}
			}
		}

		char c = get_key(100);
		if (c != 0) {
			need_redraw = true;
			status_message.clear();

			switch (c) {
				case 's': {
					auto& list = active_list();
					if (save_playlist(list)) {
						status_message = "Saved " + std::to_string(list.size()) + " tracks to all_tracks.txt";
					} else {
						status_message = "Error saving all_tracks.txt";
					}
					break;
				}
				case 'q':
					player.stop();
					running = false;
					break;
				case 'j':
					if (current_view != ViewState::PLAYLISTS) {
						auto& list = active_list();
						if (!list.empty() && track_idx < static_cast<int>(list.size()) - 1) {
							track_idx++;
							if (current_view == ViewState::TRACKS && track_idx >= static_cast<int>(all_tracks.size()) - 5) {
								fetch_more_tracks(30);
							} else if (current_view == ViewState::MIX && track_idx >= static_cast<int>(mix_tracks.size()) - 2) {
								int added = fetch_mix_tracks(token, mix_tracks, 1);
								if (added > 0) {
									status_message = "Loaded +" + std::to_string(added) + " mix tracks";
								}
							}
						}
					} else {
						if (!all_playlists.empty() && playlist_idx < static_cast<int>(all_playlists.size()) - 1) {
							playlist_idx++;
						}
					}
					break;
				case 'k':
					if (current_view != ViewState::PLAYLISTS) {
						if (track_idx > 0) track_idx--;
					} else {
						if (playlist_idx > 0) playlist_idx--;
					}
					break;
				case '\n':
				case '\r':
					if (current_view != ViewState::PLAYLISTS) {
						auto& list = active_list();
						if (!list.empty() && track_idx >= 0 && track_idx < static_cast<int>(list.size())) {
							playing_idx = track_idx;
							player.play(list[playing_idx].url);
							status_message = "Playing: " + list[playing_idx].artist + " - " + list[playing_idx].title;
						}
					} else if (!all_playlists.empty() && playlist_idx >= 0 && playlist_idx < static_cast<int>(all_playlists.size())) {
						Playlist p = all_playlists[playlist_idx];
						std::string params = "album_id=" + p.id + "&owner_id=" + p.owner_id;
						if (!p.access_key.empty()) params += "&access_key=" + p.access_key;
						params += "&count=50&https=1";

						std::string json = send_request("audio.get", params, token, 0);
						std::vector<Track> new_tracks = parse_music_list(json);

						if (!new_tracks.empty()) {
							playlist_tracks = new_tracks;
							current_playlist_title = p.title;
							track_idx = 0;
							playing_idx = -1;
							player.stop();
							current_view = ViewState::VIEWPLAYLIST;
						} else {
							status_message = "Playlist is empty or failed to load";
						}
					}
					break;
				case 'a': {
					term.disable();
					int new_offset = 0;
					std::vector<Track> loaded = get_all_tracks(token, owner_id, new_offset);
					term.enable();
					if (!loaded.empty()) {
						all_tracks = loaded;
						all_tracks_offset = new_offset;
						current_view = ViewState::TRACKS;
						current_playlist_title = "ALL TRACKS";
						track_idx = 0;
						playing_idx = -1;
						status_message = "Loaded all " + std::to_string(all_tracks.size()) + " tracks";
					} else {
						status_message = "Failed to load all tracks (audio.get unavailable)";
					}
					break;
				}
				case 'm': {
					if (current_view == ViewState::MIX) {
						if (!all_tracks.empty()) {
							current_view = ViewState::TRACKS;
							current_playlist_title = "ALL TRACKS";
							track_idx = 0;
							playing_idx = -1;
						} else {
							status_message = "Library unavailable (audio.get restricted by VK); staying in VK Mix";
						}
					} else {
						if (mix_tracks.empty()) {
							fetch_mix_tracks(token, mix_tracks, 3);
						}
						if (!mix_tracks.empty()) {
							current_view = ViewState::MIX;
							current_playlist_title = "VK MIX";
							track_idx = 0;
							playing_idx = -1;
							status_message = "VK Mix (" + std::to_string(mix_tracks.size()) + " tracks)";
						} else {
							status_message = "Failed to load VK Mix";
						}
					}
					break;
				}
				case 'r': {
					if (current_view == ViewState::MIX) {
						int added = fetch_mix_tracks(token, mix_tracks, 2);
						if (added > 0) {
							status_message = "Loaded +" + std::to_string(added) + " mix tracks";
						} else {
							status_message = "No new mix tracks loaded";
						}
					}
					break;
				}
				case ' ':
					player.toggle_pause();
					break;
				case '\\': {
					auto& list = active_list();
					if (list.empty()) break;

					std::string current_url;
					if (playing_idx >= 0 && playing_idx < static_cast<int>(list.size())) {
						current_url = list[playing_idx].url;
					}

					std::shuffle(list.begin(), list.end(), g);

					if (!current_url.empty()) {
						for (size_t i = 0; i < list.size(); ++i) {
							if (list[i].url == current_url) {
								playing_idx = static_cast<int>(i);
								break;
							}
						}
					}

					track_idx = 0;
					status_message = "Shuffled";
					break;
				}
				case 'p':
					switch (current_view) {
						case ViewState::TRACKS:
						case ViewState::MIX: {
							std::string params = "count=20&https=1";
							if (!owner_id.empty()) params += "&owner_id=" + owner_id;
							std::string json = send_request("audio.getPlaylists", params, token, 0);
							int err = extract_vk_error_code(json);
							all_playlists = parse_playlist(json);
							if (all_playlists.empty()) {
								if (err != 0) {
									status_message = "Playlists error " + std::to_string(err) + ": " + extract_vk_error_msg(json);
								} else {
									status_message = "No playlists loaded";
								}
							}
							current_view = ViewState::PLAYLISTS;
							playlist_idx = 0;
							break;
						}
						case ViewState::PLAYLISTS:
							if (!all_tracks.empty()) {
								current_view = ViewState::TRACKS;
								current_playlist_title = "ALL TRACKS";
							} else {
								current_view = ViewState::MIX;
								current_playlist_title = "VK MIX";
							}
							track_idx = 0;
							break;
						case ViewState::VIEWPLAYLIST:
							current_view = ViewState::PLAYLISTS;
							break;
					}
					break;
			}
		}
	}
}
