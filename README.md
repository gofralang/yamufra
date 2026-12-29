# Yamufra

Yamufra is a compact desktop client for Yandex Music. All application
logic is written in **Gofra** — a programming language that compiles
straight to native Apple Silicon machine code — with a thin platform
glue layer (text rendering, HTTPS, audio) in a few small C /
Objective-C shims over raylib, libcurl and AVFoundation.

## Features

- **Three sources of music**
  - **Chart** — the public Top-100 chart; works anonymously, plays
    30-second previews.
  - **Wave** — your personal radio station («My Wave»): a continuous
    stream rather than a playlist — turn it on and it just plays; scroll
    to skip to the next track; the queue refills itself at the end.
    Requires an OAuth token.
  - **Likes** — your liked-tracks feed. Requires an OAuth token.
- **Real playback.** Tracks travel through Yandex Music's download flow
  (`download-info` → signed `get-mp3` link) into a local cache
  (`yamufra-cache/`); replaying a cached track is instant.
- **Player bar** — play/pause, previous/next, seek bar, likes; plus a
  drop-down **volume** slider and **playback speed** (0.25x–2x), both
  remembered across tracks.
- Dark theme in the spirit of Yandex Music; Cyrillic text renders via
  the system TTF font.

## Build & run

Requirements: macOS on Apple Silicon, Homebrew `raylib` + `curl`, and
the `gofra` compiler in `PATH`.

```bash
./build.sh     # compiles the shims and the app -> ./yamufra
./yamufra      # run from the project directory
```

Optional: put your Yandex OAuth token into
`~/Library/Application Support/Yamufra/YM_TOKEN` (the app creates that
directory itself; `chmod 600` recommended) to unlock **Wave** and **Likes**.
Without a token only the anonymous **Chart** is available.
