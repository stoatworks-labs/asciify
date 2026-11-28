# Asciify

> **AI-assisted project.** This codebase was created with [Claude](https://claude.com/claude-code)
> (Anthropic), directed and reviewed by a human author. An offline harness drives
> the real plugin class without a host, reads the chosen characters back out of the
> frame and checks them against a separate C++ implementation, with zero
> disagreements (see [Status](#status)). It has **never been loaded into Resolume**:
> it's only been compiled, rendered and measured offline. Check it in your own rig
> before trusting it in a show.

An ASCII art renderer for [Resolume](https://resolume.com) Arena and Avenue, as
an FFGL effect. It divides the frame into character cells and swaps each one for
the character that stands in for it best, which turns out to be a more
interesting question than the usual brightness ramp lets on.

**Video:** [What it does, in 45 seconds](https://www.youtube.com/watch?v=Hzy60YIhKpg)

The [project page](https://stoatworks-labs.com/software/asciify/) has the downloads, the [user guide](https://stoatworks-labs.com/software/asciify/guide/) and the video.

![The default green terminal on the type card](docs/hero.jpg)

<sub>The repo's type card at 80 columns: a tone ramp on the left, bars at eight
angles in the middle, concentric rings on the right. Rendered by `asctest`, the
offline harness.</sub>

## It matches shape, not just brightness

Most ASCII art is a brightness ramp: measure a cell, look the value up in a
hand-written string like `" .:-=+*#%@"`, print that character. It works, and it
throws away every edge in the picture.

Asciify treats a cell as **a small picture**, and picks the character whose ink
is distributed most like it. Two things are measured, on the same 8×8 grid for
the cell and for every glyph, and then matched:

- **how much ink**, which is coverage
- **where the ink is**, as five moments of the ink distribution

That second half is enough to tell `|` from `-`, `/` from `\`, and `.` from `'`,
so edges start picking up characters that lean the right way. Nothing detects an
edge: a cell with a diagonal in it just has a shape vector pointing the same way
a slash does.

| | |
| --- | --- |
| ![Structure at zero](docs/struct0.jpg) | ![Structure at one](docs/struct1.jpg) |
| **Structure 0** — coverage alone. This is the classic ramp, and there is no separate code path for it: weight the shape term to nothing and what is left is a nearest-neighbour lookup by weight. | **Structure 1** — the match may stray up to a third of the alphabet's tonal range to get the direction right. Watch the rings and the angled bars. |

The control is the *allowance*: how far the match may depart from the correct
weight in order to get the shape right. Flat cells ignore it entirely. A cell
with no direction has nothing to be wrong about, so the term fades out on its
own rather than being gated by a threshold.

## The ramp is measured, not written down

Nothing in this plugin carries a dark-to-light ordering. The font is drawn in
`source/FontData.cpp`, every glyph's ink is measured off its bitmap, and the
ordering falls out of that. Redraw a character and it moves in the ramp; pick a
different alphabet and the tone range is re-measured to whatever that set can
actually express.

And it matters in practice. On this font the measured order of the traditional
ramp is `.-:+=*%#@`: `-` outweighs `:`, and `%` is lighter than `#`, both of
which disagree with the string everybody copies. `asctest --ramp` prints it:

```
Classic ramp: 10 characters, coverage 0.0000 .. 0.3125
  measured ink, lightest first:
   .-:+=*%#@
```

## Nine alphabets

| | |
| --- | --- |
| ![ASCII](docs/ascii.jpg) | ![Blocks](docs/blocks.jpg) |
| **ASCII** — all 95 printable characters. The default. | **Blocks** — the only set with a full tonal range, because block elements are the only characters that can reach solid. |
| ![Box drawing](docs/box.jpg) | ![Classic ramp, inverted](docs/paper.jpg) |
| **Box drawing** — almost no tonal range, so it is chosen *entirely* on structure. Turn Structure down here and the picture collapses. | **Inverted, tinted, on paper** — ink taking the clip's own colour, dark-on-light. |

Plus Letters, Digits, Symbols, the Classic ramp, Binary, and **Custom**: type
your own string, in UTF-8, and the plugin measures it like any other set.

The font was drawn by hand for this project, 123 glyphs on a 5×7 body in an 8×8
cell, so it's MIT along with everything else and nothing is vendored:

![The font atlas](docs/font.png)

## Try it in your browser

**<https://asciify-demo.stoatworks-labs.com>**

This is the GLSL from `source/Shaders.cpp`, copied across unedited and run in
WebGL2 over clips generated in the page, with the parameters this plugin's
constructor declares and the conversions its own code applies, rather than the
plugin itself. There's nothing to install, and nothing you load leaves your
machine.

The font is extracted from `source/FontData.cpp` rather than redrawn, so the ramp on the page is this font's own measured order. Drag Structure to zero and it collapses into exactly that ramp, with no separate code path.

It's a port, so it isn't evidence about the plugin: a browser isn't Resolume,
GLSL ES 3.00 isn't desktop GL 4.1 core, and nothing on that page measures
anything. The page says all that itself, in a disclosure at the bottom. The
numbers worth trusting are in [Status](#status), and they come from the offline
harness in this repo.

<!-- downloads:start -->

## Download

**[v1.0.7](https://github.com/stoatworks-labs/asciify/releases/tag/v1.0.7)** — prebuilt for macOS, Windows and Linux. Pick your platform:

<details>
<summary><b>macOS</b> — Universal (Apple Silicon + Intel)</summary>

| Build | Download | Size |
| --- | --- | --- |
| Universal (Apple Silicon + Intel) · .dmg disk image | [`asciify-1.0.7-macos-universal.dmg`](https://github.com/stoatworks-labs/asciify/releases/download/v1.0.7/asciify-1.0.7-macos-universal.dmg) | 271 KB |
| Universal (Apple Silicon + Intel) · .zip archive | [`asciify-macos-universal.zip`](https://github.com/stoatworks-labs/asciify/releases/latest/download/asciify-macos-universal.zip) | 225 KB |
| Universal (Apple Silicon + Intel) · .zip archive (OpenFX — Resolve, Vegas, Nuke) | [`asciify-ofx-macos-universal.zip`](https://github.com/stoatworks-labs/asciify/releases/latest/download/asciify-ofx-macos-universal.zip) | 248 KB |

</details>

<details>
<summary><b>Windows</b> — x64</summary>

| Build | Download | Size |
| --- | --- | --- |
| x64 · .exe installer | [`asciify-1.0.7-windows-x86_64-setup.exe`](https://github.com/stoatworks-labs/asciify/releases/download/v1.0.7/asciify-1.0.7-windows-x86_64-setup.exe) | 268 KB |
| x64 · .zip archive | [`asciify-windows-x86_64.zip`](https://github.com/stoatworks-labs/asciify/releases/latest/download/asciify-windows-x86_64.zip) | 144 KB |
| x64 · .zip archive (OpenFX — Resolve, Vegas, Nuke) | [`asciify-ofx-windows-x86_64.zip`](https://github.com/stoatworks-labs/asciify/releases/latest/download/asciify-ofx-windows-x86_64.zip) | 78 KB |

</details>

<details>
<summary><b>Linux</b> — x64</summary>

| Build | Download | Size |
| --- | --- | --- |
| x64 · .zip archive (OpenFX — Resolve, Vegas, Nuke) | [`asciify-ofx-linux-x86_64.zip`](https://github.com/stoatworks-labs/asciify/releases/latest/download/asciify-ofx-linux-x86_64.zip) | 717 KB |

</details>

All builds, checksums and release notes: [github.com/stoatworks-labs/asciify/releases](https://github.com/stoatworks-labs/asciify/releases).

macOS builds are signed and notarised and open normally. The Windows builds are unsigned, so SmartScreen warns once.

<!-- downloads:end -->

## OpenFX — Resolve, Vegas, Nuke, Natron

The same effect also builds as an OpenFX plugin, for DaVinci Resolve (Edit and
Color pages, and Fusion), Vegas Pro, Nuke and Natron, though it hasn't been run in
any of them yet (see [Status](#status)). It's the same
matching: the OpenFX build links the same font, alphabets and moment maths the
harness tests.

Grab the `asciify-ofx-*` zip for your platform from the release and copy
`Asciify.ofx.bundle` into the standard OpenFX folder, then restart the host:

```
macOS    /Library/OFX/Plugins/
Windows  C:\Program Files\Common Files\OFX\Plugins\
Linux    /usr/OFX/Plugins/
```


The macOS build is signed and notarised. See [UNSIGNED.md](docs/UNSIGNED.md).

There's a **[user guide](docs/USER-GUIDE.md)** if you'd rather be told which
two controls matter than read the whole list.

## Controls

**Type**

| Control | What it does |
| --- | --- |
| **Columns** | 8 to 320 characters across, logarithmically. Rows follow from the output aspect so cells stay square and the characters are not stretched. |
| **Characters** | Which alphabet is in play. ASCII, Letters, Digits, Symbols, Classic ramp, Binary, Blocks, Box drawing, Custom. |
| **Custom Set** | The string used when Characters is set to Custom. UTF-8; block and box characters work. Anything the font cannot draw is skipped, and an empty result falls back to ASCII rather than rendering a blank frame. |
| **Structure** | How far the match may stray from the correct weight to get the shape right, as a fraction of the alphabet's range. 0 is the classic tone ramp. |
| **Tone** | Gamma, 4 down to ¼, with 1 in the centre of the slider. |
| **Contrast** | ¼ to 4 about mid grey, with 1 in the centre. |
| **Invert** | Dark parts of the clip get the heavy characters — printing on paper rather than glowing on a tube. |
| **Dither** | Ordered dither of exactly one quantisation step, which breaks up the banding a small alphabet leaves in a gradient. |

**Colour**

| Control | What it does |
| --- | --- |
| **Tint** | Fades the ink from the Ink colour to the clip's own colour in that cell. |
| **Ink** | The characters. |
| **Paper** | What shows behind them. |
| **Paper Opacity** | 0 leaves the background transparent, so only the characters composite. |

**Output**

| Control | What it does |
| --- | --- |
| **Glyph Edge** | Crisp keeps the glyph's own pixels — what a character on a screen actually was. Smooth filters them, which is what you want when the cells are small enough to shimmer. |
| **Mix** | Wet/dry. The null for the whole effect. |

**Preset**

At the bottom of the effect: seven named looks. Picking one sets the type and colour
controls; Custom Set and Mix are yours and a preset leaves them alone. Touch a control
it set and the dropdown drops back to **Custom**.

| Preset | What it is |
| --- | --- |
| **Green Terminal** | A green phosphor terminal: ASCII, light on dark. |
| **Amber Terminal** | The same in amber. |
| **Typewriter** | The classic tone ramp in dark ink on cream paper, heavy characters where the picture is dark. |
| **Newsprint** | Finer and denser, black on newsprint, more dither. |
| **Binary Cascade** | Ones and zeros in green. |
| **Teletext Mosaic** | Block graphics in the picture's own colours. |
| **Blueprint** | Box drawing, pale on blueprint blue, with Structure high so lines follow edges. |

Transparent parts of the clip stay transparent: an ASCII render of nothing is
nothing, not a field of spaces on black.

## Presets in Resolume's own menu

Resolume's preset menu for the effect (the dropdown at the top of its panel) carries the
same seven, plus one of its own: **Clear Paper**, white type with Paper Opacity at 0, so
only the characters land on the layer below. The seven set the plugin's Preset control to
match, so the two dropdowns agree; none of them touch Custom Set or Mix.

There is nothing to install. The first time Arena or Avenue loads the plugin it writes
them into `Documents/Resolume Arena/Presets/Video Effects/SW Asciify/`, before Resolume
reads that folder, so they're there on the first launch. They're ordinary Resolume
presets: the plugin only ever replaces one it wrote and you haven't changed, so an edited
preset keeps your edit and a deleted one stays deleted. Delete the whole folder to get
them all back, or set `STOATWORKS_ARENA_PRESETS=off` to stop the plugin writing anything.

The preset XML is committed under `presets/arena/` and compiled into the plugin. Its
source is `presets/arena.json`, generated from `source/Presets.h` by
`tools/arena_presets_table.py` and built by `stoatworks-backend/resolume-presets`.

## Install

Drop the bundle (macOS) or the `.dll` (Windows) into Resolume's extra effects
folder and restart Resolume:

- macOS — `~/Documents/Resolume Arena/Extra Effects/`
- Windows — `Documents\Resolume Arena\Extra Effects\`

Use `Resolume Avenue` in place of `Resolume Arena` for Avenue. The effect appears
as **SW Asciify**.

## Build

Needs CMake 3.15+, a C++17 compiler, and the FFGL SDK, which is a submodule.

```bash
git clone --recursive https://github.com/stoatworks-labs/asciify
cd asciify
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build          # straight into Resolume's plugin folder
```

macOS builds universal (arm64 + x86_64) by default; add
`-DCMAKE_OSX_ARCHITECTURES=arm64` for a faster development build. Windows needs
GLEW, which `vcpkg.json` declares.

`CLAUDE.md` is the short command reference. `AGENTS.md` is the one to read before
changing anything: it has the design invariants and the traps.

## Status

**Verified, by measurement, offline:**

- **The GPU picks the character the C++ predicts.** `asctest --match` renders at
  exactly one output pixel per glyph pixel, so every cell of the frame *is* an
  8×8 glyph bitmap that can be read back and named, and then compared against an
  independent CPU implementation of the same matching. Across five Structure
  settings × eight character sets × three custom alphabets, 43 runs of 960
  cells: **zero disagreements**. That path goes through the mip chain, the tone
  curve, the dither, the moment measurement, the search, and the atlas
  addressing, so it's a stronger check than it looks.
- **No control is silently dead.** All 19 parameters measurably change the
  picture (`tools/sweep.py`), including the text parameter and the Preset.
- **The font's invariants**: 123 glyphs inside a 128-slot atlas, no duplicate
  code points, no two glyphs drawn identically (`asctest --font`).
- **The macOS build is universal and exports `plugMain`**: `lipo` reports
  `x86_64 arm64`.
- **It compiles on Windows.** A `workflow_dispatch` run of the release workflow
  builds the macOS universal bundle, the Windows x64 `.dll` and the NSIS
  installer, all green. The release job is gated on a `v*` tag, so that run
  publishes nothing. It's the cheap way to check a build.
- **The OpenFX plugin builds on Linux, and is known to load there.** CI builds
  it in an AlmaLinux 8 container (glibc 2.28, the floor Resolve's supported
  Rocky 8 provides) and then, in a separate Rocky 8 container, `dlopen`s the
  shipped `.ofx` and calls the entry points a host calls first. It reports
  itself as `com.stoatworks.asciify`. The **FFGL** plugin is still not built
  for Linux, because Resolume has no Linux build to load it.

**Verified in Resolume Arena 7.29 on macOS (1.0.7):**

- **It loads and renders.** Arena lists all 25 controls, Custom Set among them as a
  text control, and setting Custom Set through Arena's REST API to `01` turned the
  picture into ones and zeros. Arena's API shows Ink and Paper as three ranges each
  (Ink, Ink_Green, Ink_Blue).
- **All eight presets in Resolume's own menu are listed, and each recalls exactly the
  values asked for**, the plugin's Preset control included (`arena_presets.py check`),
  and a contact sheet of all eight through Arena's own output looked right.

**Verified in Resolume Arena 7.27.1 on Windows (1.0.7):** on a VM with software
rendering (Mesa llvmpipe), through the plugin-bench gate. 9 of 9 checks pass: it
loads, all 25 controls match in name, order, type, range and default, it renders,
every control that should move the picture does, and Arena logs no shader
errors. Glyph Edge only shows where a glyph is drawn larger than its 10 px atlas
slot, so it is checked at 16 columns. All eight presets list and recall exactly
there too.

**Not verified:**

- **Nobody has looked at its panel in Arena.** Everything above went through Arena's
  REST API, so whether Ink and Paper draw as colour swatches and how the groups read
  is still unseen.
- **I haven't run the OpenFX plugin in a host, on Linux or anywhere else.** The load test renders
  no frame and drives no host, so whether the effect works in Resolve on Linux
  is still open.
- **Not timed on the GPU.** Through `asctest --pipe` on an M4 Max, 240 frames of
  1080p take the same 5.2 to 5.4 s at 80 columns, at 320, and at 320 with Structure
  at 1, so the settings don't move the cost by more than about a millisecond a
  frame. The pipe's own I/O is most of that time, so it isn't an absolute figure.

Run `tools/verify.sh` to reproduce all of the above in one go.

## Diagnostics

From where you're sitting, a shader that won't compile looks just like an effect
that does nothing, with no message anywhere. So the plugin keeps a log:

    macOS    ~/Library/Logs/asciify/asciify.YYYY-MM-DD.log
    Windows  %LOCALAPPDATA%\asciify\logs\asciify.YYYY-MM-DD.log

It records which of the three passes failed, and the GL vendor, renderer and
version next to it. There's no crash handler, because a plugin has no business
deciding what happens when Resolume dies.

<!-- attributions:start -->
This project is built on other people's work — see [ATTRIBUTIONS.md](ATTRIBUTIONS.md).
<!-- attributions:end -->

## Licence

MIT. See [LICENSE](LICENSE). The font in `source/FontData.cpp` was drawn for this
project and is covered by the same licence. The [FFGL SDK](https://github.com/resolume/ffgl)
is Resolume's, under its own terms.
