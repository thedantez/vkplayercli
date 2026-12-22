# vkplayercli

Minimalist terminal TUI/CLI player for listening to music from VK (`vk.com` / `vk.ru`).

## How it works

```text
+-------------------------------------------------------------------+
|                            vk_player                              |
+-------------------------------------------------------------------+
  |
  +---> auth.cpp/.hpp
  |       1. Reads token from ~/.config/vkplayercli/config.toml
  |          (falls back to ~/.config/cmu/config.toml if missing)
  |       2. If missing/expired (error 5) or --auth is passed:
  |          opens oauth.vk.ru (app_id=6287487, scope=audio,offline)
  |          and saves the token locally with chmod 0600
  |
  +---> network.cpp/.hpp (libcurl)
  |       Calls https://api.vk.ru/method/*
  |         - audio.get / audio.getPlaylists / users.get
  |         - audio.getStreamMixAudios (VK Mix fallback & mode)
  |
  +---> parser.cpp/.hpp (nlohmann/json)
  |       Parses response.items (library/playlists)
  |       and response[] array (VK Mix stream) into Track/Playlist
  |
  +---> ui.cpp/.hpp (termios, poll, fcntl)
  |       Vim-like terminal UI: library, playlists, and VK Mix
  |       Auto-loads more tracks when scrolling near the end
  |
  +---> audio_engine.cpp/.hpp (libmpv)
          Streams audio with vo=null + background event loop
          (auto-advance to next track, pause/resume, error handling)
```

## Controls (vim-like keybindings)

| Key | Action |
| :---: | :--- |
| `j` / `k` | Move cursor down / up in list |
| `enter` | Play selected track / open playlist |
| `space` | Play / pause |
| `\` | Shuffle current tracklist |
| `m` | Toggle VK Mix (`audio.getStreamMixAudios`) / library |
| `r` | Load more tracks (in `VK MIX` mode) |
| `p` | View playlists |
| `a` | Load all tracks from library |
| `s` | Save current list to `all_tracks.txt` |
| `q` | Stop playback & quit |

## Dependencies

* C++ compiler with C++17 support (`g++` or `clang++`)
* `make`
* `libcurl`
* `mpv` (`libmpv`)
* `nlohmann-json`

### Install dependencies

**Arch-based**
```bash
sudo pacman -S base-devel mpv curl nlohmann-json
```

**Debian/Ubuntu-based**
```bash
sudo apt install build-essential libmpv-dev libcurl4-openssl-dev nlohmann-json3-dev
```

## Build & Run

```bash
git clone https://github.com/thedantez/vkplayercli
cd vkplayercli
make
./vk_player
```

### Authorization

Run with `--auth` to get or refresh your VK token:

```bash
./vk_player --auth
```

The player opens the VK OAuth page (`app_id=6287487`, `scope=audio,offline`) in your browser. After logging in, paste the redirect URL from the address bar into the terminal. The token is stored locally in `~/.config/vkplayercli/config.toml` (`chmod 600`) and is never committed to git.

> Note: VK issues tokens for `app_id=6287487` with `expires_in=86400` (24 hours). When a token expires (`error 5`), `vk_player` automatically prompts for re-authorization. If `audio.get` is unavailable, it automatically falls back to `VK MIX`.

## Configuration

* Default `owner_id`: `DEFAULT_OWNER_ID` in `main.cpp`
* Token path: `~/.config/vkplayercli/config.toml` (fallback: `~/.config/cmu/config.toml`)
