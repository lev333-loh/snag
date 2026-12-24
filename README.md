# Snag

![Snag live media preview](docs/screenshots/01-preview.png)

Minimalist media downloader for [Omarchy](https://omarchy.org/), powered by `yt-dlp` and `ffmpeg`.

Snag follows your Omarchy theme palette (dark and light), Hyprland window rounding, and system language live. Its default window stays clean and distraction-free, while a collapsible **Options** drawer (`O`) unlocks full downloader controls: 4K/1080p/720p video containers, lossless/compressed audio extraction, subtitles, SponsorBlock, playlist ranges, clip trimming, browser cookies, rate limiting, parallel queue, and custom `yt-dlp` flags.

![Snag options drawer](docs/screenshots/02-options.png)

![Snag completed download](docs/screenshots/04-completed.png)

## Features

- **1,000+ sites** via `yt-dlp`: YouTube, TikTok, X, Twitch, Instagram, Reddit, SoundCloud, and more.
- **Minimalist quick bar**: Video (`Best`, `4K`, `1440p`, `1080p`, `720p`, `480p` in `MP4`/`MKV`/`WebM`) or Audio (`MP3`, `M4A`, `Opus`, `FLAC`, `WAV`), one-click browser selector (auto-cookies + matching TLS impersonation via `curl_cffi`), plus live metadata preview on paste.
- **Full downloader options (`O`)**: subtitles & auto-subs, thumbnail/metadata/chapter embedding, SponsorBlock segment removal, playlist mode & item ranges, clip time ranges (`--download-sections`), browser TLS impersonation toggle, speed limit, parallel downloads (1–4), custom filename template, and extra `yt-dlp` flags.
- **Live Omarchy integration**: native Qt Quick + Material UI following `colors.toml`, Hyprland corner rounding, Omarchy language (with RTL support), and `xdg-desktop-portal` folder picker.

## Keyboard Shortcuts

| Keys | Action |
|------|--------|
| `Ctrl+Shift+V` | Paste URL from clipboard and inspect |
| `Ctrl+L` | Focus URL bar |
| `Ctrl+Return` | Start download |
| `O` / `Ctrl+O` | Toggle full options drawer |
| `Ctrl+D` | Choose download folder |
| `Ctrl+K` | Clear completed items |
| `?` / `F1` | Show or hide shortcuts |
| `Q` / `Ctrl+Q` | Quit |
| `Escape` | Close overlay or collapse options |

## Build and Test

```bash
./bin/build
./bin/test
cmake --install build --prefix ~/.local
```

## License

MIT — see [LICENSE](LICENSE).
