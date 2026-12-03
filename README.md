# Hay

A little music player for [Omarchy](https://omarchy.org). Drop in files or
folders, and it plays them in order, with shuffle and repeat if you want. It
follows your Omarchy theme and language, works from the keyboard, and answers
the media keys.

![Hay playing a playlist](docs/screenshot.png)

## Use

- **Add music**: drop files or folders on the window, press `O` for files or
  `F` for a folder, or start it with `hay ~/Music/Some\ Album`.
- **Media keys** and anything else that speaks MPRIS (`playerctl`, the
  Omarchy shell) control it.
- The playlist, the current track and where you were in it, the volume,
  shuffle, and repeat are all kept for next time, in
  `~/.local/state/hay/session.json`. Each track's shape is cached in
  `~/.cache/hay`.
- Tags and shapes are read with `ffprobe` and `ffmpeg`; your files are never
  changed.

## Keys

| Key | Does |
| --- | --- |
| `Space` | Play or pause |
| `N` / `P` | Next track / previous track (or restart this one) |
| `←` `→` | Back or forward 5 seconds (`Shift` for 30) |
| `+` `−` | Volume up or down |
| `M` | Mute |
| `S` | Shuffle |
| `R` | Repeat the playlist, this track, or nothing |
| `↑` `↓` (`K` `J`) | Select a track |
| `Enter` | Play the selected track |
| `Delete` | Remove the selected track |
| `Shift Delete` | Clear the playlist |
| `O` / `F` | Add files / add a folder |
| `Ctrl Z` / `Ctrl Shift Z` | Undo / redo playlist changes |
| `?` | Show every shortcut |
| `Q` | Quit |

## Build

```sh
bin/build      # build/hay
bin/test       # tests, offscreen
bin/install    # makepkg -fsi, so Hay shows up in the launcher
```

Needs `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-wayland`, and
`ffmpeg`, all part of Omarchy.

## License

MIT. See [LICENSE](LICENSE).
