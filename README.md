# Extended Book Menu

A menu on the open book, for Skyrim SE / AE (SKSE). A Dynamic Book Framework add-on, like Side Notes.

- **Top bar**: the book's title (rename books you made) and its own description, pages, bookmarks, the
  game's time now and when / where you last wrote in it.
- **Format bar**: font, size, bold / italic / underline / cross out, text colour (palette, any hex colour,
  the last three used), alignment, page break. Works on the selection, or on what you type next.
- **Left menu**: Write (pages, undo / redo, new page), Bookmarks, Pictures (PNGs placed on the page),
  New book (every book look the game has: the open book closes and slides away, the looks slide in),
  My library: *Books* kept for every character on this PC (text, look, description, sketches; also set out on the
  bookshelves of the houses you own), and *Text files*: a `.md` file brought in, or the
  open book saved as one.
- **Bottom bar**: every key, always shown.
- **The book itself**: right-button drag turns it (R turns it back), Ctrl + right-button drag moves it (Ctrl+R puts it back),
  O closes / opens it, T makes it see-through (to draw what is behind it; opacity in the settings).

The interface is its own movie, loaded into the Book Menu's movie, so it works over any `bookmenu.swf`
(vanilla, Dear Diary, Oathvein, Nordic...): nothing is replaced.

## Requirements

- SKSE64, Address Library for SKSE Plugins
- Dynamic Book Framework **2.1** or later (API v9). With 2.0 the reading tools work; formats, page
  breaks, pictures, undo and clicks on the menu while writing need 2.1.

## Settings

In game: SKSE Menu Framework > Extended Book Menu (optional; changes show live), or
`Data/SKSE/Plugins/ExtendedBookMenu.ini`.

## Keys (`Data/SKSE/Plugins/ExtendedBookMenu.ini`)

| Key | Default | |
|---|---|---|
| iToggleKey | 35 (H) | show / hide the menu (Tab would close the book) |
| iCloseKey | 24 (O) | close / open the book |
| iPrevLookKey / iNextLookKey | 30 / 32 (A / D) | New book: the previous / next look |
| iSeeThroughKey | 20 (T) | the book see-through / solid (`fSeeThroughOpacity`; `fBookOpacity` always) |
| R / Ctrl+R | | the book turned back / back to its default size and place |

`[Book3D]` sets how the book turns and slides (axes, speed, distance) and how a look's model faces you;
`[Pictures]` the picture folder and sizes. `bDebug` logs every step (for bug reports).

## Files

- Pictures: PNG files in `Documents\My Games\Skyrim Special Edition\ExtendedBookMenu\Pictures`, also added
  while the game runs (they are copied to `Data/Textures/DynamicBookFramework/Pictures`, where two samples come
  with the mod).
- My library: one `.ebmbook` file per book in
  `Documents\My Games\Skyrim Special Edition\ExtendedBookMenu\Library`.
- My library, Text files: `.md` files in `Data/SKSE/Plugins/DynamicBookFramework/Imports` (an example included) are brought
  in; books are saved to `.../Exports`. `#` headings, `**bold**`, `*italic*`, `![200x120](img://...)` pictures,
  `<p align="center">` alignment, a line of `---` for a new page. Fonts, sizes, colours and sketches have no Markdown form.

## Building

Same setup as the other mods (sibling folders under `Repos/`: `Shared/CommonLibSSE-NG`, `NewMod` for the
framework's API header and core text library).

1. `build.cmd`: the plugin, and the Markdown unit tests (`EBMTests`).
2. `build-swf.cmd`: `Interface/ExtendedBookMenu/ExtendedBookMenu.swf` from `swf/src/ExtendedBookMenu.as`
   with MTASC (the same compiler as the framework's book.swf; it is looked for in `..\NewMod\swf\tools\mtasc`).
3. `package.cmd`: the release zip.

Compile check without Windows: `DBF_FOLDER=../NewMod sh tools/compilecheck/check.sh`.

How it fits together:

```
src/Main.cpp            start-up, co-save ('EBMN': descriptions and dates)
src/engine/Dbf          the framework's API, our book menu add-on, its events
src/engine/Overlay      loads the swf into the Book Menu, skse.plugins.ExtendedBookMenu.Call(command, ...)
src/engine/Input        keys for our fields / the looks, toggle and close keys, the right-button drag
src/engine/Book3D       the book model: turned, closed / opened, slid away; the looks' models
src/engine/Catalog      the looks: one per book model the game's books use
src/engine/Files        the .md import / export, pictures (PNG size, the game's image loader)
src/engine/Meta         description, last written (time, place) per book
src/core/Markdown       .md <-> book HTML (unit tested)
swf/src/ExtendedBookMenu.as  the interface, drawn in code
```

## Tabs for other mods

Other SKSE plugins can add a tab to the menu's left column, with their own panel (a swf loaded into the
side panel) drawn with the menu's kit: see `include/ExtendedBookMenuAPI.h` (copy it into your plugin)
and `swf/src/EbmAddons.as` (the kit: buttons, labels, icons, toasts, footer keys). Sketching's Sketch
tab is one.

## License

Extended Book Menu
Copyright (C) 2026 DEFAU7LT

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <https://www.gnu.org/licenses/>.

The full text is in [LICENSE](LICENSE). Built with [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG)
(GPL-3.0-or-later with its Modding Exception and GPL-3.0 Linking Exception). `external/SKSEMenuFramework/SKSEMenuFramework.h` is LGPL-2.1
(its own LICENSE is beside it).
