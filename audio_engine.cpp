#include "audio_engine.hpp"

AudioPlayer::AudioPlayer() {
	handle = mpv_create();
	if (!handle) throw std::runtime_error("failed to create mpv handle");
	mpv_set_property_string(handle, "vo", "null");
	if (mpv_initialize(handle) < 0) {
		mpv_terminate_destroy(handle);
		handle = nullptr;
		throw std::runtime_error("failed to initialize mpv");
	}
	mpv_request_event(handle, MPV_EVENT_END_FILE, 1);
}

AudioPlayer::~AudioPlayer() {
	running = false;
	if (handle) mpv_wakeup(handle);
	if (event_thread.joinable()) event_thread.join();
	if (handle) mpv_terminate_destroy(handle);
}

void AudioPlayer::play(const std::string& url) {
	if (!handle || url.empty()) return;
	const char *cmd[] = {"loadfile", url.c_str(), NULL};
	if (mpv_command(handle, cmd) < 0) {
		track_error = true;
		return;
	}
	int pause = 0;
	mpv_set_property(handle, "pause", MPV_FORMAT_FLAG, &pause);
}

void AudioPlayer::start_event_loop() {
	event_thread = std::thread([this]() {
		while (running) {
			// mpv_wait_event timeout is in SECONDS, not milliseconds.
			mpv_event *event = mpv_wait_event(handle, 0.5);

			if (!event || event->event_id == MPV_EVENT_NONE) {
				continue;
			}

			if (event->event_id == MPV_EVENT_SHUTDOWN) break;

			if (event->event_id == MPV_EVENT_END_FILE) {
				auto end = static_cast<mpv_event_end_file *>(event->data);
				if (end) {
					if (end->reason == MPV_END_FILE_REASON_EOF) {
						track_finished = true;
					} else if (end->reason == MPV_END_FILE_REASON_ERROR) {
						track_error = true;
					}
				}
			}
		}
	});
}

bool AudioPlayer::is_track_finished() {
	return track_finished.exchange(false);
}

bool AudioPlayer::consume_track_error() {
	return track_error.exchange(false);
}

void AudioPlayer::toggle_pause() {
	if (!handle) return;
	int pause = 0;
	if (mpv_get_property(handle, "pause", MPV_FORMAT_FLAG, &pause) >= 0) {
		pause = !pause;
		mpv_set_property(handle, "pause", MPV_FORMAT_FLAG, &pause);
	}
}

void AudioPlayer::stop() {
	if (!handle) return;
	const char *cmd[] = {"stop", NULL};
	mpv_command(handle, cmd);
	mpv_wakeup(handle);
}
