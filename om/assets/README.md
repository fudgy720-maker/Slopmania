# Game assets

Drop `font.ttf` here for TrueType UI text, add `icon0.png` under `sce_sys/`
for a custom PS4 package icon, and optionally put starter beatmap folders in
`default_songs/`. Starter songs are copied to `/data/osumania/Songs/` on the
first launch when that library is empty.

Beatmap folders should contain `.osu` files and their referenced audio files.
If a map's `[Events]` section names a background image, the Song Select,
playfield, pause, and Results screens use it as a soft, dimmed backdrop with
matching accent colors.
