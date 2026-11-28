# asciify — orientation for another LLM (or a newcomer)

**What it is:** an FFGL 2.1 effect for Resolume Arena/Avenue that re-draws the
incoming clip as characters. C++17 + GLSL 4.1, CMake, universal macOS `.bundle`
and a Windows `.dll`. Public, MIT, `github.com/stoatworks-labs/asciify`.

`CLAUDE.md` is the command reference — build, install, verify. This file is the
*why*: read it before touching the matching maths, the font, or the pass
structure.

---

## The one idea

**A character cell is a small picture, and the character that stands in for it
is the one whose ink is distributed most like that picture.**

Not "a brightness looked up in a ramp". The distinction is the whole plugin, and
almost every design decision below falls out of it rather than having been
arranged.

Two things are measured, on the same 8×8 grid, for the cell and for every glyph:

- **how much ink** — the mean, which is coverage
- **where the ink is** — five moments: `u`, `v`, `uv`, `u²−c`, `v²−c`

Those five are enough to tell `|` from `-` (the last two against each other),
`/` from `\` (the sign of `uv`), and `.` from `'` (the sign of `v`). The constant
`c` is the mean of `u²` over the grid, which is what makes the last two blind to
coverage — so the shape terms carry no tone and the tone term carries no shape.

**Tone is matched in absolute terms; shape is matched as a direction.** Only the
direction, because a glyph's ink is hard-edged and binary while a cell's is
soft; their shape vectors are never the same *length* even when they plainly
agree, and comparing lengths would reject every directional glyph and quietly
collapse the effect into a tone ramp.

### What falls out of that

- **Structure = 0 is exactly the classic ASCII ramp.** There is no second code
  path. Weight the direction term to nothing and the cost is coverage error
  alone, which is a nearest-neighbour lookup in a ramp.
- **Flat cells ignore Structure.** The confidence factor is the length of the
  cell's own shape vector. A cell with nothing in it has no direction to be
  wrong about, and the term fades out on its own. Nothing detects "is there an
  edge here"; there is no threshold to tune.
- **Every alphabet uses its whole range.** Tone is mapped into the measured
  `[min, max]` coverage of whatever set is selected, so the Blocks set reaches
  solid black and white and the ASCII set (whose heaviest character is `#` at
  0.31) still spans its own range instead of rendering everything dark.
- **The box-drawing set works at all.** Its characters all weigh within a hair
  of each other, so it has essentially no tone to match on and is chosen almost
  entirely on structure. Turn Structure down with it selected and the picture
  collapses — which is the clearest demonstration in the plugin of what that
  control does.

### The ramp is measured, not written down

The traditional `" .:-=+*#%@"` ordering is folklore: one person's eye applied to
one person's font. Here `FontData.cpp` draws the glyphs, `MeasureGlyph` measures
their ink, and the ordering is a consequence. Redraw a glyph and it moves.

It is not a theoretical point. On this font the measured order of the Classic
set is `.-:+=*%#@` — `-` outweighs `:`, and `%` is lighter than `#`, both
against the traditional string. `asctest --ramp` prints it.

---

## The traps

Ordered by how much time they will cost you.

**The matching maths exists twice.** In C++ in `Match.cpp`, because it has to be
readable and testable, and in GLSL in the cell shader in `Shaders.cpp`, because
it runs per cell on the GPU. Every mirrored constant and step carries a
`//= mirrored` comment. Change one, change both, and run `asctest --match` —
which is the only thing that will notice. Deliberately desyncing one constant
during development produced 296 disagreements out of 960 cells at 37× the
tolerance, so the test is not decorative.

**A GLSL uniform name that does not match the C++ is silently ignored.**
`glGetUniformLocation` returns −1 and `glUniform` on −1 is a documented no-op,
so a control can be stone dead while everything compiles, links, loads and
renders. `--match` will not catch it: it checks the GPU and the C++ agree about
the matching, and a dead uniform makes them agree perfectly on the wrong thing.
`tools/sweep.py` is what catches it.

**The cell buffer must be sampled with `GL_NEAREST`.** Its alpha channel is a
glyph index, not a quantity. Interpolate it and a pixel on a cell boundary reads
the average of two indices, which addresses a third character that neither cell
chose. `PassBuffer::Sampling` exists for this.

**The copy buffer is `GL_RGBA16F`, and that is visible in measurements.** Half
precision is a relative error of 2⁻¹¹ on every colour the cell pass reads —
invisible in the picture (an eighth of an 8-bit level) but a hundred times
larger than float noise, and enough to put a handful of cells on the wrong side
of a close decision. `asctest` models it (`toHalfAndBack`) rather than
pretending it is not there. Forcing the buffer to 32-bit float makes the two
implementations agree on every cell of a 40×24 card with no tolerance at all;
the plugin keeps 16F because 32F would double a 4K copy buffer and its mip chain
for a difference nobody can see.

**`FFGLScopedFBOBinding.h` is not in the umbrella header.** `FFGLSDK.h` includes
every other scoped binding and omits that one (SDK `b1afaf9`). Include it by
hand; the symptom is an unknown-type error on `ScopedFBOBinding` and nothing
else.

**`ffglex::FFGLFBO::Release()` leaks the colour texture.** It deletes the
framebuffer and the depth renderbuffer, then tests `depthBufferID` a second time
where it plainly meant `colorTextureID`. `PassBuffer::Destroy()` deletes it
first. This matters here rather than being pedantry: the cell buffer is
reallocated every time Columns moves, and an operator drags that.

**A ranged parameter cannot have a ranged default.** `SetParamInfo` clamps an
`FF_TYPE_STANDARD` default into 0..1 *before* returning, and `SetParamRange` can
only be called afterwards. So every host parameter here is 0..1 and the
conversions live in `Controls.cpp`.

**The plugin registers itself from a file-scope constructor.** `CFFGLPluginInfo`
is never referenced by name, so in a **STATIC** archive the linker may drop the
whole translation unit, giving a bundle that loads, exports `plugMain`, and
reports that it contains no plugins. The core is an **OBJECT** library for that
reason. Verify with `nm -gU … | grep _plugMain` plus an actual host load.

**The input texture can be bigger than the picture.** `MaxUV` is the fraction
really drawn. The copy pass resolves it once, and every pass after that works on
a texture we allocated where the picture does fill the texture.

**`flat`, `active`, `filter`, `input`, `output`, `sample` and `common` are GLSL
reserved words**, and a shader that fails to compile surfaces only at runtime,
as "the effect does nothing". The diagnostics log names which pass.

**Non-ASCII string literals are a compiler-encoding question.** The block and
box alphabets in `Alphabet.cpp` are listed by code point, not as literals, for
that reason; getting the encoding wrong does not fail the build, it silently
produces an alphabet of characters the font does not draw. `/utf-8` is set for
MSVC anyway, for the comments.

---

## Shape of the code

    source/FontData.cpp   the typeface, drawn as ASCII art. The only description
                          of the font anywhere. 123 glyphs.
    source/Font.{h,cpp}   parse it (this is where top-down art becomes bottom-up
                          GL), build the atlas, decode UTF-8.
    source/Match.{h,cpp}  the moments and the cost function. Mirrored in GLSL.
    source/Alphabet.*     which characters are in play. Lists only; no ordering.
    source/Controls.*     0..1 host parameters to physical units.
    source/Shaders.cpp    the three passes. The cell shader mirrors Match.cpp.
    source/PassBuffer.*   FFGLFBO with the leak fixed and filtering it owns.
    source/Asciify.*      the plugin: parameters, alphabet upload, the passes.
    source/Diag.*         a log file, for the shader that will not compile.
    tools/asctest/        the offline harness. See below.
    tools/sweep.py        no control is silently dead.
    tools/verify.sh       all of it.

Three passes, at three resolutions, because a character is chosen for a cell and
not for a pixel:

1. **copy** — picture size. Resolves `MaxUV`, then has mipmaps generated on it.
   The mip chain is the point: a cell may be four source pixels across or four
   hundred, and a hardware box filter is right at any ratio for one fetch.
2. **cell** — one pixel per character. Measures the cell as an 8×8 patch and
   compares it against every glyph in the alphabet. The expensive pass, running
   at a few tens of thousands of pixels rather than a few million, which is what
   makes an exhaustive search affordable.
3. **type** — output size. Looks up what its cell chose and draws that part of
   it. No decisions, so two pixels in one cell cannot disagree.

---

## What is genuinely verified, and what is assumed

**Verified, by measurement, on this machine (M4 Max, macOS 26.4):**

- **The GPU picks the character the C++ predicts.** `asctest --match` renders at
  exactly one output pixel per glyph pixel, so each cell of the frame *is* an
  8×8 glyph bitmap that can be read back and named. Across five Structure
  settings × eight character sets × three custom alphabets — 43 runs of 960
  cells — **zero disagreements**. Ties (two characters within the half-float
  step) are reported separately and are not counted as passes.
- **The font's invariants.** 123 glyphs, all inside the 128-slot atlas, no code
  point drawn twice, no two glyphs drawn identically. The last is a precondition
  of `--match` being able to attribute a rendered cell at all.
- **No dead controls.** All 19 parameters measurably change the picture (the
  Preset among them; swept again on 2026-10-19), including the text parameter,
  which `--set` cannot reach and which `asctest --custom` exists for.
- **The build is universal and exports `plugMain`** — `lipo` reports
  `x86_64 arm64`, `nm -gU` finds `_plugMain`.
- **Windows compiles**, proven by a `workflow_dispatch` run that built the macOS
  universal bundle, the Windows x64 `.dll` and the NSIS installer green before
  anything was tagged. Dispatching that workflow is the cheap way to test an
  FFGL build without publishing: the release job is gated on `refs/tags/v*`, so
  a manual run builds and skips publication.
- **The shade ramp is exact quarters.** ░▒▓█ measure 0.25/0.50/0.75/1.00. This
  was wrong first time — ░ was drawn at 0.125 and ▓ at 0.875 — and the
  lopsidedness showed up as a single knife-edge cell that `--match` failed on,
  which is how it was found.

**Verified in Resolume Arena 7.29 (macOS), 2026-11-28, all through its REST API:**

- **It loads and renders.** Arena lists 25 controls. The `FF_TYPE_TEXT` Custom Set
  is there as a `ParamString`, and `PUT /parameter/by-id/<id>` with `{"value":"01"}`
  changed the rendered alphabet to ones and zeros (Characters = Custom). The
  Ink/Paper triples show in REST as three ranges each: `Ink`, `Ink_Green`,
  `Ink_Blue`.
- **The Arena-native presets** (below) list and recall exactly.

**Verified in Resolume Arena 7.27.1 (Windows, win-lab VM, Mesa llvmpipe), 2026-11-28:**
the plugin-bench gate passes 9 of 9 (load, register, params, truncation, render,
controls, clean, alive) and `arena_presets.py check --port 18080` lists and
recalls all eight presets. ☠️ The first gate run failed Glyph Edge as "no effect
on the picture (0.07)": at the gate's 320 px frame and the default 80 columns
every glyph is minified from its 10 px slot to 4 px, where NEAREST and LINEAR
agree. Its expectation now holds `Columns: 0.19` (16 columns, 20 px cells),
where Smooth visibly differs.

**Assumed, or not yet done:**

- **Nobody has looked at its panel in Arena.** Whether the Ink/Paper triples draw
  as colour swatches and whether the groups read sensibly is still unseen: REST
  shows names and values, not widgets.
- **The OpenFX plugin is built and load-tested on Linux.** The `linux-ofx` job
  builds it in an AlmaLinux 8 container with `ASCIIFY_BUILD_FFGL=OFF` -- the
  FFGL SDK has no Linux path and its `find_package(GLEW REQUIRED)` would fail
  at configure time for a plugin that makes no GL call. `linux-load` then
  `dlopen`s the result on Rocky 8 and calls `OfxGetNumberOfPlugins` /
  `OfxGetPlugin`. That test earned its place immediately: it caught a missing
  `pthread_create`, which compiles, links and passes a glibc-version check
  before failing at load. The **FFGL** plugin remains macOS/Windows only.
- **Not timed on the GPU.** The cell pass compares every glyph in the alphabet
  against every cell — up to 95 comparisons per cell for the ASCII set, ~123 for a
  full custom alphabet. Through `asctest --pipe` (240 frames of 1080p from
  `/dev/urandom`, M4 Max) the run takes 5.2–5.4 s at 80 columns, at 320, and at 320
  with Structure 1, and the same with Mix 0: the pipe's I/O swamps the effect, so
  the settings move the cost by under about a millisecond a frame. An absolute GPU
  time still needs a timer query.
- **The `Glyph Edge` control is judged by eye.** Crisp aliases at small cell
  sizes and Smooth blurs at large ones; where the crossover sits has not been
  measured, and it is left as an explicit choice rather than being guessed from
  the cell size.

---

## Siblings

The CMake MODULE + FFGL-submodule pattern, the `Diag` logger, the offline-harness
shape and `sweep.py` all come from **porthole** and **old-cathode**, which are
the other two FFGL effects in the fleet. `PassBuffer` is old-cathode's, with the
sampling mode added. The `--pipe` frame format and the `--script` automation file
are identical across all three on purpose, so one build script can film any of
them.


## The browser demo

`demo/` is a static page at **asciify-demo.stoatworks-labs.com**: this
plugin's own GLSL, ported to WebGL2, running on clips generated in the page with
the parameters the constructor declares. It is deployed as a Cloudflare Worker
serving `demo/` as static assets (`wrangler.toml`), with **no build step** — what
is committed is what is served.

Three things about it are not visible from the files:

- **`demo/plugin.js` carries a second copy of the shader.** The demo cannot
  include a C++ file, so the GLSL from `source/Shaders.cpp` is duplicated there and
  *nothing enforces that they agree*. Change the shader and change both, or the
  page quietly goes on rendering the old maths.
- **`demo/vendor/` is vendored, not authored here.** The master is
  `stoatworks-backend/resolume-demo/`; fix it there and re-run its `sync.sh`.
  `sync.sh --check` reports drift. A fix applied to the copy fixes one plugin out
  of six.
- **Verify a deploy by content, never by status code.** A wrong page still
  answers 200.

```bash
cf-run npx wrangler deploy
curl -s 'https://asciify-demo.stoatworks-labs.com/?cb=1' | grep -o '<title>[^<]*'
```

`demo/font.js` is generated from `source/FontData.cpp` by
`demo/tools/extract_font.py`. Run it after any change to the font, and
`--check` to prove the copy is current. It is extracted rather than
retyped for the reason the font header gives: the alphabet's ordering is
*measured* off the bitmaps, so a drifted glyph silently reorders the ramp
rather than looking wrong.

The page is emphatic that it is not the plugin, and lists what it does not
reproduce in a disclosure at the foot. Keep that: it is a port, so nothing on it
is evidence about the plugin, and the offline harness in this repository is
still the only thing that measures anything.

## Factory presets

### The host owns the parameters, and a preset had to learn that

Reported against **vertigo** as its issue #2 and fixed across all seven plugins
on 2026-08-22: choosing a factory preset in Resolume did nothing and the
dropdown snapped straight back to `Custom`.

The pattern was copy-based — `applyPreset` writes the values into `params[]` and
raises `FF_EVENT_FLAG_VALUE` so the host re-reads its sliders — and it rests on
an assumption FFGL never makes. **The host owns parameter state.** It pushes its
own values back down whenever it likes, and nothing obliges it to act on a value
event. Resolume does not: it carries on restating the values it still believes
in, which are the ones from before the preset. Those restatements arrive as
`SetFloatParameter` calls carrying a changed value, so the rule "a covered
parameter changed, therefore the operator has taken over" fired on the host's
own echo, instantly, every time.

Three things now arrive through that one call while a preset is active, and only
the third is a person:

| What arrives | How it is recognised | What happens |
|---|---|---|
| the preset's own values, from a host that honoured the events | matches the preset | ignored — nothing to write |
| the values from *before* the preset, from a host that did not | matches `hostValues[]`, the host's own last word | ignored — writing it would undo the preset |
| a new value from neither | matches neither | written, and the preset falls back to Custom |

`hostValues[]` is the record of what the **host** last sent, which is not what
the plugin is rendering with, and `seedHostValues()` fills it from the defaults
on the first parameter traffic — **before `applyPreset` can run**. Seeding it
afterwards records the preset's own values as the host's opening position, so
the host's very next restatement looks like an edit; that mistake was made once
during the fix and the test caught it.

Two tolerances matter and they are not the same number. `kSame` is **1e-3**, a
host-quantisation allowance rather than a float epsilon — a host that keeps its
parameters shorter than a float hands back a number *near* ours. The pre-existing
"did a covered parameter move?" test below still works to 1e-4, which is why a
value matching the preset is **ignored rather than written**: letting a rounded
copy of our own value into `params[]` would trip that tighter test.

`asctest --presets` drives all three hosts across every preset, with no GL
involved, and runs in `tools/verify.sh`. Against the pre-fix code it fails in
exactly the "ignores value events" column.

`source/Presets.h` is one table of named looks in the host-facing 0..1
parameter space, and it drives **both** builds — the FFGL constructor and the
OFX describe each read it, so a preset cannot drift between Resolume and
Resolve. Element 0 of the dropdown is always **Custom**, which is not in the
table: it means "the sliders are the truth".

The mechanics are deliberately copy-based. Picking a preset copies the table
row into the real parameters — the FFGL side raises `FF_EVENT_FLAG_VALUE` per
changed parameter so the host re-reads its sliders, the OFX side setValues
inside one edit block so undo takes the whole preset back at once. A host that
ignores the events still renders the preset correctly and merely shows stale
knobs. Editing any covered parameter afterwards flips the dropdown back to
Custom — judged by comparing values, not by the change reason, so a host
echoing our own writes cannot un-set the preset.

A preset covers type and colour. The Custom Set string belongs to the
operator, and Mix is the wet/dry — neither is part of any look.

Verified by rendering a preset and its hand-set equivalent through the offline
harness and `ofxprobe --edit` (which delivers the set as a real user edit,
with `kOfxActionInstanceChanged`) and comparing byte-for-byte.

### Arena-native presets (1.0.7)

The same table also reaches **Resolume's own preset menu**, written by the plugin
itself the first time Arena or Avenue loads it. The machinery is the fleet kit in
`stoatworks-backend/resolume-presets/` (its README is the reference):

- `source/ArenaPresets.{h,cpp}` and `cmake/ArenaPresets.cmake` are **vendored**.
  Fix them in the backend and re-run its `sync.sh <worktree>`.
- `presets/arena.json` is **generated from `source/Presets.h`** by
  `tools/arena_presets_table.py`: each row also sets the plugin's own Preset choice
  to its name, so the two dropdowns agree. Arena-only looks live in
  `presets/arena-extra.json` (**Clear Paper**: white type, Paper Opacity 0, Preset
  Custom). `keep` is Mix; Custom Set is a string, which Arena presets here never
  carry. `presets/arena-schema.json` is harvested from Arena; `presets/arena/**.xml`
  is built and **committed**, and CMake compiles it into `asciify_core`.
- **Change a row in `Presets.h` and regenerate**: `tools/arena_presets_table.py`,
  then `arena_presets.py build <worktree>`. `tools/verify.sh` fails when
  `arena.json` is stale against the table.
- The table parser strips the `/*Ink*/`-style labels before reading numbers,
  because Ink and Paper carry three values after one label.

## Notes

`docs/NOTES.md` carries this repo's working notes — current status, decisions
already made, and the traps that have actually bitten. Read it before changing
anything non-obvious. Cross-cutting fleet knowledge lives in
[fleet-notes](https://github.com/stoatworks-labs/fleet-notes).
