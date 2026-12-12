# H3nd-X

A little music player for [Omarchy](https://omarchy.org). There's a play
button, the music drawn around it, and a bar along the bottom; everything
else is a keypress away. It follows your Omarchy theme and language and
answers the media keys.

![H3nd-X playing a track](docs/screenshot.png)

## The rings

Around the button, the whole track: each tick is a slice of the song,
reaching out as far as that moment is loud. What has played is lit, the
rest is dim, and the ring is the seek bar: press or drag on it to go there.
The music playing right now bursts out at the playhead, and the ticks pulse
with the beat, found by analysing the track.

Behind it, two hairline rings on shorter time scales: a dial of eight bars
that turns with the beat, and a slim ring of the live spectrum drifting the
other way. A little colour drifts slowly through all of them while music
plays.

The faint icon in the bottom-left corner, or `V`, switches how the music is
drawn:

- **Round**: the rings around the button.
- **Across**: the same rings laid out as bands across the window, with the
  song as a mirrored waveform the button sits on.
- **None**: just a thin circle around the button.

The icon in the bottom-right corner, or `?`, shows what H3nd-X is and every
shortcut.

## Use

- **Add music**: drop files or folders on the window, use the `+` in the
  bar, press `O` for files or `F` for a folder, or start it with
  `h3nd-x ~/Music/Some\ Album`.
- **The playlist** opens from the bar (the title, or `L`) and slides up over
  the player; drag its top edge to make it taller or shorter. Click a track
  to play it.
- **Media keys** and anything else that speaks MPRIS (`playerctl`, the
  Omarchy shell) control it.
- The playlist, the current track and where you were in it, the volume,
  shuffle, repeat, the playlist's height and the visualization are all kept
  for next time, in `~/.local/state/h3nd-x/session.json`. Each track's shape
  and beat are cached in `~/.cache/h3nd-x`.
- Tags are read with `ffprobe` and shapes with `ffmpeg`; your files are
  never changed. H3nd-X shows no cover art.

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
| `V` | Switch the visualization: round, across, none |
| `L` | Show or hide the playlist |
| `↑` `↓` (`K` `J`), `Home` `End` | Select a track (playlist open) |
| `Enter` | Play the selected track (playlist open) |
| `Delete` | Remove the selected track (playlist open) |
| `Shift Delete` | Clear the playlist |
| `O` / `F` | Add files / add a folder |
| `Ctrl Z` / `Ctrl Shift Z` | Undo / redo playlist changes |
| `?` | About H3nd-X, and every shortcut |
| `Esc` | Close the overlay or the playlist |
| `Q` | Quit |

## Build

```sh
bin/build      # build/h3nd-x
bin/test       # tests, offscreen
bin/install    # makepkg -fsi, so H3nd-X shows up in the launcher
```

Needs `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-wayland`, and
`ffmpeg`, all part of Omarchy.

## License

MIT. See [LICENSE](LICENSE).
