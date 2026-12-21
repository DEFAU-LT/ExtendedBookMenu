# Testing Extended Book Menu (first build)

Everything below was written without running the game, so each step says what the log should show.
Logs: `Documents\My Games\Skyrim Special Edition\SKSE\` - `ExtendedBookMenu.log` (ours; lines from the
interface start with `swf:`) and `DynamicBookFramework.log`. When something is wrong, send both.

## 0. Build

1. **Dynamic Book Framework 2.1** (NewMod): `build.cmd`, then `build-swf.cmd` (book.swf has a new
   `SetFormat`). Its log should say `API v9 ready`.
2. **Extended Book Menu**: `build.cmd` (runs 7 unit tests: `7 tests, 0 failed checks`), then
   `build-swf.cmd` (MTASC: `Built ...ExtendedBookMenu.swf`). If MTASC stops with an error, send
   `build-swf.log`.
3. In MO2 enable `ExtendedBookMenu` (the build copies the DLL, the swf and `dist` there).

## 1. Start-up (main menu is enough)

`ExtendedBookMenu.log`:
- `Settings: toggle key 0x23, close key 0x18 ...`
- `Dynamic Book Framework: API v9 (everything works)` - with `older than v9` the framework is still 2.0.
- `Catalog: N looks from M books ...` and one `look i: ...` line per look.
- `Interface: skse.plugins.ExtendedBookMenu.Call registered`, `Input: keys toggle H close O ...`, `Started`.

## 2. The menu appears

Open any book.
- Log: `Interface: loading Interface/ExtendedBookMenu/ExtendedBookMenu.swf into the Book Menu (requested)`,
  then `Interface: loaded (1.0.0) after 0.xx s; stage ...` and `swf: interface built (..% of 1920x1080)`.
- If instead `has not started after 4 s`: the swf is missing or failed to load.
- Screen: top bar, format bar (right), left menu, right panel, bottom bar with keys.
- Check: does it work the same with your UI overhaul on and off (Oathvein / vanilla bookmenu.swf)?

## 3. Mouse

- Move the mouse: `swf: first mouse move seen`. Over a panel: `Interface: cursor over the menu`.
- Hover the left rows: a light band fading to the right. Click Bookmarks: the right panel changes
  (`Interface: tab(marks)`).
- Clicking a panel must NOT turn the page or start writing (`DynamicBookFramework.log`: `mouse: press on an
  add-on's interface`).

## 4. Header

- Pages / bookmarks / time update every 2 s. The time line shows the game time now; under it
  `Not written in yet` until you write, then `Last written <time>`; `Written in` shows the place.
- Click the description, type, Enter: `Book xxxxxxxx: description set`. Close and reopen the book: still there.
  Save, reload: still there (`Load: N books' descriptions and dates`).
- Click the title on a book you made (tanning rack): type, Enter: `renamed to '...': done`.
  On a normal book: the message "Only books you made can be renamed".

## 5. Format bar (while writing: press Enter on the page first)

- Select text, pick a font / size / colour / B / I / U / S / alignment. `DynamicBookFramework.log`:
  `Format font=$SkyrimBooks from an add-on: applied`. Without a selection it applies to what you type next.
- Not writing: the message "Start writing first (Enter)".
- Colour: the big swatch opens a palette and a hex field (type 6 digits, Enter). The 3 small swatches are
  the last colours used.
- Page break button: `Inserted 1 characters from an add-on at N (page break)`; writing continues on a new page.
- The vertical centre button only says it is not in this version.
- Stop writing, close and reopen: the formats are still there (saved by the framework).

## 6. Write tab

- Arrows turn pages, Undo / Redo while writing, "Start a new page here" = page break.

## 7. Bookmarks tab

- "+ Bookmark these pages", click a bookmark (turns there), x removes it. Log lines `bookmark ... added`.

## 8. Pictures tab

- Two samples (Compass, WaxSeal). `Pictures: 2 PNG in Data/Textures/DynamicBookFramework/Pictures`.
- Thumbnails should show; if not: `swf: thumbnail img://... : <error>`.
- While writing: pick one, a size, "Place on the page": `picture img://... placed 200x200: done`.

## 9. Import / Export

- Import tab: `Example.md` listed. "Add at the end" + Import: `Import: Example.md (...) added to the end of
  book ...: done`. Check the heading, bold, the right-aligned line and the new page.
- Export tab: Markdown, Export: `Export: ... to Data/SKSE/Plugins/DynamicBookFramework/Exports/<title>.md`.
  Open the file.

## 10. The book in 3D (the parts most likely to need tuning)

- First open: `Book 3D: animation sequences of the book: '...'` - **send me this line**.
- Right-button drag on the book (not on a panel): it turns. `Book 3D: book model '...' at local ...` once,
  then `turned to yaw x, pitch y`. R turns it back. If it turns around the wrong axis, set
  `[Book3D] iYawAxis / iPitchAxis` (0, 1, 2) and tell me which worked.
- O: `sequence 'Close' started` (or `has none of the sequences ...`: then tell me the sequence names from the line above).

## 11. New book tab

- Click New book: the book closes (if it has a Close sequence), slides away, and a look slides in:
  `Book 3D: look N '...' attached (radius ..., world ...)`.
- A / D (or the list): the look slides out and the next one in. The bottom bar shows A / D / Enter / Esc.
- If a look slides the wrong way or out of view: `[Book3D] iSlideAxis` / `fSlideDistance` (negative = other way).
  If it lies flat or faces away: `fLookRotateX/Y/Z`; too big / small: `fLookScale`. Tell me the values that worked.
- Title field, "Create this book" (or Enter): `Create book: '...' (FF......) looks like ..., added to the player`
  and the message "'...' is in your inventory".
- Esc or another tab: the look slides out, the book back in and opens.

## 12. Keys

- H hides / shows the menu (`Interface: hidden / shown`). While hidden, clicks reach the book again.
- While typing in our fields, letters must not reach the book (`Keys go to an add-on` in the framework log).

## Known limits of this first build

- Vertical centring on the page is not done (needs a page-level format in the framework).
- The 3D parts (turning, closing, the looks' models) depend on the book models' animations and axes: the
  log lines above are there so we can tune them.
- The looks group books by model only (texture swaps of the same model show as one look).
