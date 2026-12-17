# The launcher's pictures and files

Since launcher 2.5.0 nothing here was made by an AI model. Every picture is either cut from a real screenshot of one of
the rebuilds or drawn by code from plain shapes, and the launcher makes no sounds. Each file below says how it is made.

## Cut from screenshots: the covers and banners

`cover_<game>.png` (384x384, square) and `banner_<game>.png` (960x356) for each game in the catalog: mw3, pm, mw1,
mw1r, chi, chr and mcg. `tools/package/launcher_art.py` makes them from the screenshots listed in
`catalog/art-sources.json`, which names each screenshot's repo, commit, path and SHA-256 (and, for a shot taken for the
launcher, the release tag it was taken with and how). The script refuses a screenshot listed without them. It crops
each one (a cover is the square of the screenshot's full height, a banner a wide box), scales it with Lanczos, and
writes the result here and to `catalog/art`. There is no retouching. `catalog/art/PROVENANCE.json` records where each
file came from and how it was cut. The launcher carries these files so it can draw them before it fetches a catalog.
The catalog also serves them, checked against their SHA-256.

## Drawn by code

`tools/package/launcher_drawn.py` draws these with Pillow at four times their size and scales them down. Running it
with `--check` says whether the files here are exactly what it draws.

| file | size | what |
| --- | --- | --- |
| emblem.png | 256x256 | A pointed-top hexagon with a light steel rim, a dark steel face, and an amber chevron under an amber bar. It sits next to BATTLETECH in the top bar and the headers. |
| cog.png | 168x168 | A gear with eight square teeth, in white (the stylesheet tints it). It is the gear button's icon. |
| download.png | 136x112 | An arrow pointing down into an open tray, in white. It is the UPDATE half of a split button. |
| check.png | 130x110 | A tick made of two thick rounded strokes, in white. It marks UPDATE ALL's ticked rows, tinted amber. |
| fade.png | 256x1 | White, with its alpha rising from left to right. The stylesheet tints it to the banner's ground, so the screenshot fades into the words. |

The ground, the panels and the header's and footer's bands are flat colors and 1 px rules set in `ui/launcher.rcss`.
No picture is behind them.

## Fonts

`font.ttf` is Saira Condensed Bold and `font_body.ttf` is Saira Condensed Medium. Both are by the Saira Project
Authors, unchanged, under the SIL Open Font License 1.1 (`font-OFL.txt`; "Saira" is its reserved name), from
github.com/google/fonts `ofl/sairacondensed`. These are not ours.

## The rest

- `ui/launcher.rml` and `ui/launcher.rcss`: the screens and their look (docs/launcher.md, How it is drawn).
- `sources.json`: where the launcher looks for its catalog, and the signing keys (docs/launcher.md, Where the launcher looks).
- `launcher-settings.json`: the settings' defaults (docs/launcher-config.md).

## Before 2.5.0

Launchers before 2.5.0 read a game's badge from the catalog; 2.5.0 reads its cover.
