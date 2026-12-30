# Yamufra

Yamufra is a compact desktop client for [Yandex Music](https://music.yandex.com). All application
logic is written in [**Gofra**](https://github.com/gofralang/gofra) — native programming language with a thin platform
glue layer in a few small C / Objective-C shims over raylib, libcurl and AVFoundation.

<img width="1032" height="695" alt="image" src="https://github.com/user-attachments/assets/b183ea41-77ce-46ef-8a18-efd608106dba" />

## Features

- **Three sources of music**
  - **Chart** — the public Top-100 chart; works anonymously, plays
    30-second previews.
  - **Wave** — your personal radio station («My Wave»): a continuous
    stream rather than a playlist — turn it on and it just plays; scroll
    to skip to the next track; the queue refills itself at the end.
    Requires an OAuth token.
  - **Likes** — your liked-tracks feed. Requires an OAuth token.
- **Playback speed** (0.25x–2x)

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
