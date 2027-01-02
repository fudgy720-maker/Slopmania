# osu!mania PS4

This project builds a 4K/7K osu!mania-style game for jailbroken PS4 systems
using the PacBrew OpenOrbis SDK and its SDL2, SDL2_image, SDL2_mixer, and SDL2_ttf ports.

## Build

The GitHub Actions workflow installs the PacBrew SDK release, then runs:

```sh
make deps && make
```

For a local build, install PacBrew's `ps4-homebrew-dev` SDK bundle and set
`OO_PS4_TOOLCHAIN` to `/opt/ps4-homebrew-sdk`. The resulting package is
`IV0000-OSUM00001_00-OSUMANIAPS400000.pkg`. Build inputs are `eboot.bin`, `sce_sys/param.sfo`,
`sce_sys/icon0.png`, `sce_module/`, and all files under `assets/`. Packaging
converts PacBrew Mesa libraries into PS4-loadable SPRX modules before bundling
them.

The build also creates `OSUM00001-UPDATE-01.01.pkg`, a smaller patch package
for updating an already installed copy with the same title ID. Install the
full package once; use the update package for subsequent builds. Increase the
patch version in `scripts/package.py` and the update filename in `Makefile`
when preparing another update.

## Optional assets

- `assets/font.ttf` — optional TrueType UI font; the built-in bitmap font is
  used when it is absent.
- `sce_sys/icon0.png` — optional custom 512x512 package icon. `make deps`
  generates a placeholder icon when one is not supplied.
- `assets/default_songs/` — optional starter beatmap folders, copied into the
  writable song library on first launch. Each `.osu` file may reference a
  background image in its `[Events]` section; the UI softly dims it behind
  the song list and playfield.

Beatmaps are scanned from `/data/osumania/Songs/`. Press Triangle in Song
Select to install `.osz` archives from `/mnt/usb0/` through `/mnt/usb7/`.

## Controls

- D-pad Up/Down: select a song
- D-pad Left/Right: adjust scroll speed
- L2/R2: adjust timing offset; Square: switch lane layout
- R1 in Song Select: open lane remapping for Standard/Alt layouts. Choose a
  lane with Up/Down, choose a profile with Left/Right, then press Cross and
  the controller button to bind. Bindings persist in
  `/data/osumania/controls.cfg`.
- Cross: start a song / return from Results
- Triangle: install USB `.osz` maps
- Lane 0-3: D-pad Left, D-pad Down, Triangle, Circle
- Options: pause or resume
