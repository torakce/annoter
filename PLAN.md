# PLAN -- Annoter 2

Living document: decisions, the target, the steps and their progress. Update it whenever a decision is taken or a step moves. History of Annoter v0.x (Python): `git show v0.4.0:PLAN.md`.

---

## 1. Product

- **Purpose:** a standalone PDF annotator for **mechanical engineering drawings**.
  - Plans are A0/A1, often heavy CATIA vector exports, sometimes over 100 MB.
  - One user, local files, no account, no network.
- **Runs anywhere he works:** no install, no admin rights.
  - Windows first. Linux and macOS must build, run and pass the tests.
- **Interoperable:** annotations are stored **inside the PDF as standard PDF annotation objects** (no sidecar file).
  - They open and print correctly in Acrobat, Foxit and MuPDF-based viewers.
  - Annotations made by those tools open in Annoter 2.

**Why the rewrite** (the user, Nov 2026):
1. **The exe is too big.** v0.4.0's onefile exe is 60 MB, while his viewer Lire is under 10 MB.
2. **Display must be as fast as Lire.** v0.4.0 already reached that through the native engine, which is kept.
3. **The interface did not satisfy him.** His words: "Trop chargée, ça manque de clarté, plein d'infos et d'options inutiles, des pb de fenêtres qui se déplacent ou ne disparaissent pas, des manques de logique sur certaines fonctions, un manque d'intuitivité en général."

The new interface is proposal 3 (section 5), which he validated after three rounds.

---

## 2. Stack

The user validated the core: C++, SDL3, Dear ImGui and MuPDF with Lire's patch and options. The smaller choices in this table are starting defaults. Change one only for a measured or practical reason, and record the reason here.

| Part | Choice | Notes |
|---|---|---|
| Language | C++17 for the app; the engine stays C (`native/`) | No exceptions across the C boundary. |
| Window, input, clipboard, file dialogs, drag and drop, high DPI | **SDL3** | One API on Windows, Linux and macOS. |
| UI | **Dear ImGui** (no docking, no viewports) | Immediate mode: no floating windows to manage. |
| GPU | SDL3's renderer (`SDL_Renderer`: Direct3D 11 on Windows, Metal on macOS, OpenGL elsewhere) with ImGui's `sdlrenderer3` backend | Least risk across the three OSes. Confirm in step 1; switch to SDL_GPU only if a measurement shows the need. |
| PDF | **MuPDF 1.28.6 with Lire's patch** (`native/patches/`), statically linked | Rendering and annotation reading/writing. Lire's options (`cmake/MuPDF.cmake`): PDF only, no JavaScript, no XPS/EPUB/HTML/SVG, no Noto fonts, CJK fallback font kept. |
| Display engine | `native/src/engine.c`, compiled into the exe | Section 3. |
| Fonts | UI: IBM Plex Sans and IBM Plex Mono (OFL, `resources/fonts/`; add Medium and SemiBold if needed). Text written into the PDF: Helvetica (base-14). | Base-14 needs no embedding and reads everywhere. |
| Build | CMake; third-party code pinned (FetchContent) and statically linked; static C/C++ runtime | Windows: **mingw-w64 only** (MSYS2 MINGW64 shell, or the cross compiler from Linux with `cmake/toolchain-mingw64.cmake`), because MuPDF is built by its own GNU Makefile, as in Lire. Pinned: SDL 3.4.20, Dear ImGui 1.93.0, doctest 2.4.12. |
| Tests | doctest (single header) + `ctest` | Headless tests for the engine, the document model, persistence and undo. |
| CI | GitHub Actions: Windows, Linux, macOS on every push; release job on a `v*` tag | The tag is created only with the user's go. |

**Settings** (recent files, theme, per-tool defaults, recent colours, window size) live in one small text file in the user's config folder (`SDL_GetPrefPath`). They are never stored next to the exe, which may sit on a read-only stick.

**Licence:** open point for the user before the first release, see section 9.

---

## 3. What is kept from v0.x

### The display engine (`native/`)

Lire's engine adapted in v0.4.0. It provides:
- one display list per page, built once by loader threads (the displayed page first);
- 512 px tiles rendered on all cores, cancelled as soon as they are useless;
- prefetch: ring around the view, next/previous zoom notch, neighbouring pages;
- memory budgets proportional to RAM;
- whole-page thumbnails.

C API: `native/include/annoter_engine.h`, version 3 (step 1 added `ann_page_annots`, the annotation count shown in the overview and the recent files). It may evolve; bump `ANN_API_VERSION` when it does.

**In Annoter 2:**
- The engine is compiled into the exe. There is no DLL and no ctypes any more. `exports.def`, `exports.map` and `build_engine.py` were removed in step 1: `cmake/MuPDF.cmake` fetches, patches and builds MuPDF (`git show v0.4.0:native/build_engine.py` for the old script).
- Tiles come out as premultiplied BGRA. Upload them as textures as they arrive. Keep them while the engine has not evicted them (`ann_poll_evicted`).
- Never block the UI thread on the engine.

**Decisions of v0.4.0 that still hold** (details in `git show v0.4.0:PLAN.md`, "Native display engine from Lire"):
- **D2 -- two display lists per page.** *Content* is expensive and built once. *Overlay* holds the annotations the app does not draw, and is cheap to rebuild.
- **D3 -- the app draws the annotations it can edit.**
  - They are hidden from the engine by PDF object number, so nothing is drawn twice and nothing leaves a ghost after a move or delete.
  - Everything else (highlights, links, form widgets, unknown types) is drawn by the engine.
- **D4 -- zoom grid.**
  - Wheel notches multiply the zoom by 2^(1/3) and snap to that grid, so tiles get reused.
  - Fit page and 100 % are exact. The engine can also render any exact zoom, but the design has no zoom-to-area command: do not add one without asking.
- **D5 -- the file is never kept open.** The engine reads it into memory, Save replaces it, and the engine reloads it.
- **D7 -- memory budgets.**
  - Tiles: RAM/12, at most 1 GB. Display lists: RAM/10, at most 2 GB.
  - Overridable with `ANNOTER_ENGINE_TILE_MB`, `ANNOTER_ENGINE_LIST_MB` and `ANNOTER_ENGINE_THREADS`, which also emulate a modest PC.
- **D9 -- thumbnails.** The engine renders them after the view and its prefetch. A running thumbnail gives way to visible tiles.

### Other things kept

- **`tools/genplans.py`** (standard library only) generates synthetic heavy plans. **The only plans allowed in tests and measurements.**
- **The bar to beat:** v0.4.0 measured on the user's PC (Windows 11, 20 logical CPUs, devicePixelRatio 1.25, window 1600 x 1000, synthetic A0 plan from `genplans.py`):

  | Action | v0.4.0 (engine) |
  |---|---:|
  | Open -> sharp page (fit) | 0.61 s |
  | Zoom to detail (fit -> 300 %) | 0.08 s |
  | 1 wheel notch | 0.01 s |
  | Pan 800 x 400 px | 0.12 s |
  | Next page | 0.02 s |
  | Back to whole page | 0.02 s |
  | Peak memory of the process | 1192 MB |

### Lessons from v0.x (do not repeat)

1. **Units.** Line widths were written in points but drawn in 150-DPI pixels, so reopened shapes looked 2.08x thicker. Keep everything in points.
2. **MuPDF pads `/Rect` by the border width.** Store the exact geometry in Annoter's own payload and prefer it when reading.
3. **Leaders.** MuPDF-based viewers ignore the `/CL` callout leader. Author the appearance stream (`/AP`) of every annotation Annoter writes, leaders included, so it looks the same in every viewer.
4. **Appearances must be vectors.** v0.x rasterized the GD&T, stamp and dimension appearances into images. Annoter 2 writes vector paths and Helvetica text, so they print sharp.
5. **Reading is bidirectional.**
   - Acrobat/Foxit annotations of a supported type open as editable items.
   - Unsupported ones are left byte-for-byte untouched and drawn by the engine.
6. **Session-only state is lost.** v0.x kept groups in memory only. Anything the user expects to find again must be in the PDF.
7. **Never keep the PDF open, and save safely.** A file held open breaks Save on Windows. Write to a temporary file in the same folder, then replace the original.

---

## 4. Budgets (check at the end of every step)

- **Exe size:** one self-contained Windows exe of **11 to 13 MB**. Report the size at each step and explain any jump. Linux and macOS builds have no separate size target.
- **Speed:** every line of the v0.4.0 table above, or better, on the same synthetic plan. No UI freeze over 50 ms during open, zoom, pan or page change.
- **Start-up:** window usable in under 0.5 s on the user's PC.
- **Modest PC:** 4 cores and 8 GB RAM must stay fluid. Emulate it with the `ANNOTER_ENGINE_*` variables.

---

## 5. Interface: proposal 3 (validated 2026-12-02)

**References:**
- `docs/design/proposal3/*.png`: static renders of the prototype, 1440 x 900, dark theme unless named otherwise.
- `docs/design/proposal3/prototype.dc.html`: the prototype's source. It holds:
  - the colour tokens of both themes (`THEMES`);
  - the icons as 24 x 24 SVG paths (`TOOLS`, `SYM`, the segmented options);
  - every size, label and shortcut, and the behaviour of each control (`renderVals`).

  It is a design-canvas file: markup with `{{holes}}`, `<sc-for>` and `<sc-if>`, plus a script. Read it as a specification, not as code to port.
- The live prototype is the user's private design canvas on claude.ai.

When the PNGs and the source disagree, the source wins. When the design is silent, ask the user rather than invent.

### Principles (from the user's feedback)

- **Only what is needed now.**
  - Options appear in context: the contextual bar, a popover, a right-click menu.
  - There are no permanent property panels or docks.
- **No floating windows.** Nothing moves and nothing stays behind. Every popover closes on Esc, on a click outside, or when its job is done.
- **One way to do each thing, and the same logic everywhere.**
  - Numbers are typed or stepped (sizes in pt, widths in mm), never S/M/L.
  - A change applies to the selection, or, with nothing selected, to the next annotation of that tool.
- **Keyboard first, mouse complete.** Ctrl+K reaches every command. Every tool has a one-letter shortcut.
- **Rejected by the user; do not bring them back:**
  - checkboxes in the annotation list;
  - the "cloud" shape;
  - the stamp tool (removed 2026-11-25);
  - an Image tool or Image button (images come only from pasting, 2026-11-25).

### Window layout (`01-review-dark.png`)

- **Top bar** (44 px), from the left:
  - **Main menu** (hamburger).
  - **Tabs:**
    - one per open PDF;
    - a dot marks unsaved changes;
    - an x closes the tab, Ctrl+W too;
    - a "+" opens a new tab, Ctrl+T too.
  - On the right:
    - **command search** (Ctrl+K);
    - **Undo** and **Redo** (Ctrl+Z, Ctrl+Y);
    - the **annotation list** button with the annotation count (F4);
    - **Save** (Ctrl+S), shown in the accent colour while there are unsaved changes and as "Saved" otherwise.
- **Tool rail** (52 px, left). Three groups with a separator line; each tooltip gives the shortcut.
  1. Select (V), Pan (H).
  2. Text (T), Arrow / line (A), Shape (R).
  3. GD&T frame (G), Dimension (D).
- **Drawing area:**
  - the page on a dotted background;
  - **one page at a time**, as in v0.x;
  - the wheel zooms around the cursor;
  - the middle button pans with any tool, the Pan tool with the left button;
  - Ctrl+0 fits the page, PgUp/PgDn change the page.
- **Contextual bar:** fixed at the top centre of the drawing area, never draggable.
  - It is shown only when a tool other than Select is active or something is selected.
  - Content, in order:
    - the tool or kind name;
    - the colours, for tools that have them;
    - the tool's controls (table below);
    - a short hint;
    - for a selection: Duplicate (Ctrl+D), Delete (Del) and More (...).
- **Bottom pill** (centred):
  - previous page;
  - "Folio n / N", which opens the all-folios overview (F3);
  - next page;
  - zoom out, zoom %, zoom in;
  - Fit.
- **Minimap** (bottom right), only when zoomed in beyond fit. It shows the page and the visible rectangle.
- **Annotation list** (F4; `04-list.png`):
  - a 300 px panel on the right, grouped by page;
  - each row shows the number, a colour dot, the text (or the kind), the drawing zone and the kind;
  - a click goes to the page, zooms on the annotation and selects it;
  - **numbers are drawn on the drawing only while the list is open.**
- **New tab / start** (`05-tabs-start.png`):
  - "Open a drawing" with a drop zone and Open file... (Ctrl+O);
  - the recent files below, each with a thumbnail, folder, page and annotation counts, and date.
  - Dropping PDFs anywhere in the window opens them in new tabs.
- **All folios** (F3): a grid of page thumbnails with an annotation-count badge. A click opens the page.
- **Main menu:**
  - Open... (Ctrl+O), Find a command... (Ctrl+K);
  - Save as... (Ctrl+Shift+S);
  - Export as images..., Export the list of annotations...;
  - Insert folios...;
  - Document properties (Alt+Enter);
  - Keyboard shortcuts (?);
  - Light / dark theme;
  - Close the tab (Ctrl+W).
- **Command palette** (Ctrl+K; `06-command-palette.png`):
  - a centred search box with a filtered list (group, label, shortcut);
  - Enter runs the first match, Esc closes.
- **Right-click on the drawing:** a menu with one item, **Paste** (Ctrl+V).
- **Themes:** dark (default) and light (`07-light-theme.png`). Use the prototype's tokens.

### Tools and their controls

Colour presets: red `#E03131`, orange `#E8590C`, green `#2F9E44`, blue `#1971C2`, black `#1C1C1B`, plus "More colours" (the colour picker, below).

**Select (V):** no bar until something is selected.

**Pan (H):** hint only.

**Text (T)** -- a click places a text; a drag from a point places a text with an arrow to that point.
- Colours.
- Size (pt).
- Width (mm), for the box and the leader.
- Box: none / box.
- End at the point: none, arrow, open arrow, dot.

**Arrow / line (A)** -- drag from end A to end B (`02-arrow.png`).
- Colours.
- Width (mm).
- Line type: continuous, dashed, thin chain (long dash, dot), chain with two dots.
- End A (start) and End B (tip): each none, arrow, open arrow or dot, with a swap button.
- **Hovering the End A or End B control highlights that end on the drawing:** a ring and an "End A" / "End B" tag.

**Shape (R)** -- drag; Shift gives a square or a circle.
- Shape: rectangle, ellipse, polyline, freehand.
- Colours.
- Width (mm).
- Line type.
- Fill: none / light.

**GD&T frame (G)** -- a click places a frame (`03-gdt.png`).
- Before placing: Text height (pt) only.
- Once selected:
  - colours;
  - text height (pt);
  - all around: off / on;
  - lines in the frame: 1 or 2.

**Dimension (D)** -- click two points, then place the line.
- Colours.
- Width (mm).
- Size (pt).
- Decimals (0 to 3).

**Image** (no tool; section below).
- Width (mm); the height follows.
- Opacity (%).
- Frame: none / thin.
- More menu: Replace the image..., Rotate 90°, Bring to front, Send to back, Lock.

**Numeric fields: one component everywhere.**
- Layout: a label, the value, the unit, and small up/down arrows.
- Typing:
  - a comma or a point is accepted as the decimal separator;
  - an out-of-range or unfinished entry stays as a draft until it is valid or the field loses focus;
  - Enter commits;
  - the Up/Down keys step.
- Text size: steps of 1 pt, range 4 to 144 pt.
- Line width:
  - the arrows step through the ISO 128 series 0.13, 0.18, 0.25, 0.35, 0.5, 0.7, 1, 1.4, 2 mm;
  - any value from 0.05 to 5 mm can be typed.
- Opacity: steps of 10 %, from 10 to 100 %.

**Line types.**
- Dash patterns are proportional to the line width (ratios from the prototype's `dashFor`):
  - dashed: 6 / 3;
  - chain: 14 / 2.5 / 1.6 / 2.5;
  - chain with two dots: 12 / 2.2 / 1.4 / 2.2 / 1.4 / 2.2.
- Check the chain line against ISO 128 proportions at the common widths.
- The line stops where a filled arrowhead starts, so no dash pokes out of the head.
- Arrowheads grow with the width.

**Colour picker** (`08-colour-picker.png`): a popover under the colours with
- a saturation / brightness square;
- a hue strip;
- the hex code (#RRGGBB, editable);
- an eyedropper that picks a colour on the drawing;
- "Recent" custom colours: up to 6, added when the picker closes on a colour that is not a preset.

The "More colours" button gets a ring when the current colour is not a preset.

**GD&T frame, edited in place.**
- A click on a cell outlines it and opens a popover under the frame:
  - **Characteristic:** the 14 ISO 1101 symbols, in rows by family:
    - Form: straightness, flatness, circularity, cylindricity;
    - Profile: line, surface;
    - Orientation: parallelism, perpendicularity, angularity;
    - Location: position, concentricity/coaxiality, symmetry;
    - Runout: circular, total.
  - **Tolerance zone:** a diameter toggle, the value, and the modifiers M, L, P, E, F, T, U (circled) and CZ.
  - **Datum n:**
    - a text field (A, or a common datum A-B, upper case);
    - datum modifiers M / L;
    - Remove.
  - **Note above the frame:** for example "4x" or "2x Ø8".
- A dashed "+" after the last datum cell adds a datum, up to 3 per line.
- Keys and buttons: Tab goes to the next cell; Esc or Enter closes; Next and Done do the same.
- A second line makes a composite frame.
- "All around" draws the circle at the leader's bend.
- Proportions from the prototype: symbol cell : tolerance cell : datum cell = 30 : 96 : 34, row height 26, with 16 pt text. The whole frame scales with the text height.

**Dimension:** behaviour as v0.x, "Linear dimension tool" in `git show v0.4.0:PLAN.md`.
- ISO 129-1 look; the value is measured on the sheet in mm.
- Aligned by default; Shift gives horizontal or vertical.
- The value stays editable and keeps following the points.

**Images** (`09-pasted-image.png`).
- **Adding an image:**
  - Ctrl+V with the mouse over the drawing pastes under the mouse;
  - right-click > Paste pastes at the click point;
  - dropping an image file on the drawing also works.
  - Size on arrival: at most 120 mm wide and 40 % of the visible area, with the image's own proportions.
- **Once placed, the image is selected:**
  - drag it to move it;
  - the four corner handles resize it and keep the proportions.
- Images sit **under** the other annotations, so an arrow can point into a picture.
- The list shows it as "Image", with the file name or "Pasted image".

**Drawing zones in the list.** The prototype computes zones from the frame of its sample sheet. For real plans, use ISO 5457: fields of about 50 mm, rows lettered from the top, columns numbered from the left, counted from the page size. Confirm with the user on synthetic frames in step 5.

### v0.x features not in the design

Do not bring these back without asking the user:
- inline tolerance runs in texts;
- sticky notes;
- polygon;
- bend points on lines;
- groups;
- smart guides;
- page rotation;
- move / resize document.

---

## 6. PDF persistence

Every annotation Annoter 2 writes:
- is a standard subtype;
- carries an **authored vector appearance stream** (`/AP /N`);
- has `/T` (author) set to "Annoter";
- has its exact parameters in a JSON payload, so it reopens editable.

**Where the payload goes:**
- v0.x put it in `/Subject` (GD&T: `/Contents` with the prefix `annoter.gdt:`) because Acrobat keeps those keys when it edits an annotation.
- Keep that approach unless a test shows a better one.
- **Read v0.x payloads too**, so PDFs annotated with v0.x stay editable. Format: `git show v0.4.0:src/annoter/services/pdf_export.py`.

| Item | PDF subtype | Notes |
|---|---|---|
| Text | FreeText, Helvetica | `/DA` font size in pt; border width = Width; no border when Box is off. |
| Text with arrow | FreeText `/IT /FreeTextCallout` + `/CL` | The leader is also in the `/AP`, for MuPDF viewers. |
| Arrow / line | Line | `/LE`: None, ClosedArrow, OpenArrow, Circle. `/BS /W` in pt; dashed and chain lines as `/BS /S /D` with `/D`. |
| Rectangle / ellipse | Square / Circle | `/IC` for the fill; "light" fill = interior colour at reduced opacity, drawn in the `/AP`. |
| Polyline | PolyLine | |
| Freehand | Ink | |
| GD&T frame | Square | Frame drawn in the `/AP` as vector paths and Helvetica text; symbols as paths. Payload: characteristic, zone, modifiers, datums, note, all-around, lines, leader. |
| Dimension | Square | Lines, ends and value drawn in the `/AP`. Payload: points, offset, orientation, ends, decimals, size. |
| Image | Stamp | Image XObject in the `/AP`. Payload: opacity, frame. The image is stored once (Flate or DCT), never resampled up. |

Round-trip tests for every row:
1. write, reopen, compare the payload and the geometry within 0.01 pt;
2. render with the engine (overlay list) and compare against the app's own drawing;
3. annotations that are not Annoter's survive a save unchanged.

---

## 7. Steps

Each step ends with:
- an exe the user can run (built by CI or on his PC);
- a short list in French of what to try;
- the budgets of section 4;
- his validation.

**Do not start the next step before he says yes.**

1. **Viewer.**
   - CMake project with SDL3, Dear ImGui and MuPDF built from source with the patch; the engine compiled in.
   - Opening a PDF: Ctrl+O, drag and drop, or the command line.
   - One page at a time; zoom on the grid with Fit and 100 %; pan with the hand or the middle button; page navigation.
   - Tabs, start screen with recent files, both themes, bottom pill, minimap, all-folios overview.
   - CI on Windows, Linux and macOS.
   - Measure section 4 against v0.4.0 on a `genplans.py` plan.
   - When this step is validated, propose to the user to merge `annoter2` into `master`.
2. **Annotations, part 1.**
   - Document model in points; undo/redo; selection, move, resize and delete.
   - Contextual bar, numeric fields, colours and colour picker.
   - Tools: Arrow / line, Shape, Text (with the arrow variant).
   - Edited annotations hidden from the engine (D3).
3. **Persistence.**
   - Save (atomic replace), Save as, unsaved-changes prompt on close.
   - Reading of foreign and v0.x annotations; the round-trip tests of section 6.
4. **GD&T frame and Dimension.**
5. **The rest of proposal 3.**
   - Image paste.
   - Annotation list with zones and numbers.
   - Command palette, right-click menu.
   - Main menu items: export as images, export the list, insert folios, document properties, keyboard shortcuts.
6. **Release 1.0.**
   - Single exe within budget, tested on Windows without admin rights from a USB stick, plus Linux and macOS builds.
   - Release notes; tag `v1.0.0` **only with the user's go**.

---

## 8. Progress

- 2026-12-02: branch `annoter2` created from `master` (v0.4.0).
  - The Python app was removed.
  - `native/`, `tools/genplans.py`, fonts and icon kept.
  - Design exported to `docs/design/proposal3/`.
- 2026-12-02: step 1 (Viewer) done on `claude/project-thread-buiels`, waiting for the user's validation. Details below.

### Step 1 -- Viewer

**Build.**
- Windows, from an MSYS2 MINGW64 shell (packages `git make mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja`):
  `cmake -S . -B build -G Ninja` then `cmake --build build`; the exe is `build/annoter.exe`.
- Linux to Windows: `cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw64.cmake`.
- Tests: `ctest --test-dir build`. CI: `.github/workflows/ci.yml` builds, tests and keeps the exe of the three OSes as run artifacts.
- The first configure clones MuPDF into `native/deps/mupdf` (about 10 minutes for the first build).

**Code layout.** `src/core/` holds what is testable without a window (zoom grid and view maths, settings file, SVG paths of the design's icons, labels). `src/app/` holds the SDL/ImGui app; `platform.cpp` is the only file with OS-dependent code (peak memory).

**Measurement.** `annoter --bench plan.pdf [--bench-out result.md]` runs the actions of the v0.4.0 table and prints time to sharp, longest frame and peak memory. In the cloud container (4 cores, software OpenGL, no GPU), on a 15-page A0 plan from `genplans.py` (31 MB):

| Action | v0.4.0 (user's PC) | Annoter 2 (container) |
|---|---:|---:|
| Open -> sharp page (fit) | 0.61 s | 0.34 s |
| Zoom to detail (fit -> 300 %) | 0.08 s | 0.10 s |
| 1 wheel notch | 0.01 s | 0.07 s |
| Pan 800 x 400 px | 0.12 s | 0.15 s |
| Next page | 0.02 s | 0.27 s |
| Back to whole page | 0.02 s | 0.07 s |
| Peak memory | 1192 MB | 462 MB |

On the user's PC (2026-12-03, same machine as the v0.4.0 reference, 15-page plan):

| Action | v0.4.0 | Annoter 2 | Longest frame |
|---|---:|---:|---:|
| Open -> sharp page (fit) | 0.61 s | 0.63 s | 44 ms |
| Zoom to detail (fit -> 300 %) | 0.08 s | 0.05 s | 23 ms |
| 1 wheel notch | 0.01 s | 0.02 s | 25 ms |
| Pan 800 x 400 px | 0.12 s | 0.03 s | **67 ms** |
| Next page | 0.02 s | 0.03 s (at fit) | 26 ms |
| Back to whole page | 0.02 s | 0.02 s | 22 ms |
| Peak memory | 1192 MB | 596 MB | |

The 67 ms frame during the pan breaks the 50 ms budget: the bench now splits the longest frame into UI, draw and present to find its cause. Open and 1 notch are within 0.01 to 0.02 s of v0.4.0.

The container has a quarter of the user's cores and draws with llvmpipe, so its longest frames (50 to 90 ms) and its times are not comparable: the user measures on his PC. "Next page" shows the next page at fit (design), where v0.4.0 kept the zoom.

**Exe size.** Windows exe 12.1 MB as built by CI (MSYS2, GCC 16; 12,090,880 bytes), 11.8 MB with the Ubuntu cross compiler: within 11 to 13 MB. The CJK fallback font alone is 3.6 MB. Linux exe 11.1 MB.

**Deviations from the plan and the design.**
- Next / previous page shows the page at fit, as the prototype does.
- 100 % is on Ctrl+1 (keyboard only, the pill has no 100 % button). The wheel zooms without Ctrl, as in v0.x.
- Controls of later steps (search, undo, redo, the annotation list, Saved, the annotation tools and most menu items) are drawn disabled, so the layout is the final one.
- IBM Plex Sans SemiBold added (titles, active tab, as in the design).
- Engine API version 3 (`ann_page_annots`).
- A password-protected PDF shows an error message: there is no password prompt in the design.
- Inactive tabs keep their tiles until the engine evicts them.
- The release job (tag `v*`) moves to step 6.

- Next: the user's validation of step 1, then the proposal to merge `annoter2` into `master`.

---

## 9. Open points for the user

- **Licence.** MuPDF is AGPL v3, unless a commercial licence is bought from Artifex.
  - An app that links it and is distributed must publish its complete source under AGPL-compatible terms.
  - The repository is public. Lire's licence can serve as a model.
  - To decide before 1.0.
- **Save over the original.** v0.x asked "Overwrite the original file?" on every Save. Keep that, or save silently with the atomic replace? Ask in step 3.
- **Drawing zones.** Confirm the ISO 5457 grid in step 5.
