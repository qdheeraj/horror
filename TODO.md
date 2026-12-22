# TODO — Train Appolocause (app name: **u knew**)

A horror night on a moving train, written by hand in C++ with no engine. You buy a ticket like
anybody else, sit down, and by kilometre 61 the last coach is dead and walking. Survive to
Ashapur. This file is the whole map: what exists, where every piece lives, how to build all
three targets, and what is left to do. If you can read C++ you can rebuild this game from here.

---

## 1. Where things stand

Done and green:

- Full story night, acts -1 (title) through 7 (Ashapur), all beats driven from `src/game/story.cpp`.
- Headless playthrough test: a bot plays both porter choices start to finish under ASan/UBSan —
  `./tests/run.sh` ends with `ok, 1728 simulated seconds`.
- Web build: the same C++ compiled to wasm, previewed in any desktop browser
  (`index.html` + `web/`). This is the PC preview — no APK needed.
- GitHub Actions CI (`.github/workflows/ci.yml`): three jobs — sanitizer playthrough, wasm
  build, **APK build**. The APK job produces `train-appolocause.apk` (~11.6 MB, arm64-v8a)
  as a downloadable artifact on every push.
- 16 baked characters (7 zombie variants), 12 surface layers, 32 decals, two baked fonts,
  63 assets in the web manifest.
- 6 secrets (the HUD says "of 6" and now all six exist).

Not done / open (be honest with yourself when you pick this up):

- **Icon**: image generation was rate-limited/filtered; there is no launcher icon yet. The
  manifest has none either. Add one when generation works: realistic night train, one lit
  carriage window with a figure.
- **APK never run on a real device** — CI compiles and signs it, but nobody has installed it.
  First thing to do after a push: download the artifact, sideload, check touch + audio.
- **No GitHub Pages deploy yet** — the web artifact is uploaded but Pages is not enabled.
  Enabling it is a repo setting plus a deploy job; see §11.
- Crowds are scripted (fixed spawns, `sitCrowd`, escape waves), not a dense simulation.
  It reads as busy enough in act 0 and at the station; it could be denser.
- The launcher icon, on-device performance tuning, and a second pass on zombie realism
  (more silhouette variety) are the top three quality items left.

---

## 2. Build and run

### 2.1 Headless test (the ground truth)

```sh
./tests/run.sh
```

Compiles `tests/playthrough.cpp` + all game sources against `src/platform/gl_null.cpp` with
`-fsanitize=address,undefined` and plays the whole night twice (porter kept / porter locked).
Success ends with:

```
ok, 1728 simulated seconds
```

Any crash, sanitizer report, or assert fails the run. This is also CI job `test`.

### 2.2 Web preview (the PC preview)

```sh
PYTHON=/path/to/python ./web/build.sh     # needs the `ziglang` pip package (0.17.x)
python3 -m http.server 8765 --bind 0.0.0.0
# open http://localhost:8765/
```

`web/build.sh` compiles every `src/gfx/*.cpp` + `src/game/*.cpp` + `src/platform/wasm_api.cpp`
to `web/game.wasm` and regenerates `web/manifest.txt` from `assets/` (63 files). The page
preloads every asset, then calls `_start`.

Useful URL parameters (parsed in `web/main.js`):

| param | effect |
|---|---|
| `?act=N` | skip the title, start act N (0..7) |
| `?god=1` | no damage |
| `?touch=1` | force the touch HUD even on desktop |
| `?quality=N` | 0 low, 1 medium, 2 high |

`window.__game` is the raw wasm export table — used by the screenshot probes in
`/home/user/work/br/*.js` (outside the repo). `window.__frames` counts rendered frames.

### 2.3 APK (CI, and on any machine with an Android SDK)

```sh
export ANDROID_HOME=/path/to/sdk     # needs ndk/, build-tools/, platforms/
sh android/build.sh
# -> android/build/train-appolocause.apk
```

No Gradle. The script runs NDK clang straight to `libgame.so`, packs manifest + assets with
`aapt2`, drops the .so into `lib/arm64-v8a/`, zipaligns, signs with a generated debug key.
CI job `apk` does exactly this on `ubuntu-latest` (the runner already ships the SDK/NDK).

---

## 3. Repository map

```
index.html            the preview page: canvas, loading overlay, script tags
web/
  build.sh            zig c++ -> web/game.wasm + manifest.txt
  main.js             asset preload, wasm boot, env/wasi imports, audio chain,
                      input (pointer lock / touch / keys), rAF loop, URL params
  gl.js               WebGL2 shim for the 61 GL imports (handle tables, name mapping)
  game.wasm           the compiled game (checked in so the preview works as-is)
  manifest.txt        one asset path per line, relative to assets/
src/
  core/math.h         vec/mat/quat, clamp, damp, smooth, rng
  gfx/                gl.h (GLES3 subset), renderer, text, mesh bake helpers
  game/
    game.h            Game class, enums (Key, Weapon, State, Mind, Role), Player, Actor
    game.cpp          frame loop, input, interact, combat, touch buttons, secrets
    story.cpp         startAct() per act + story() beat machine (the night, in order)
    view.cpp          render() pass, HUD, menus, phone UI, cinematic shots
    train.cpp         the train itself: coaches, doors, lamps, items, decals
    character.cpp     actor animation and behaviour helpers
    audio.cpp         every sound, synthesised (no sample files anywhere)
  platform/
    platform.h        the porting surface: readAsset, loadStore save, log, vibrate,
                      quit, isTouch — six functions, that is the whole contract
    gl_null.cpp       GLES subset that returns success without a GPU (tests)
    wasm_api.cpp      js_* imports + g_* exports for the browser
android/
  glue.h / glue.cpp   our own native-activity glue: framework callbacks -> pipe ->
                      one worker thread that runs android_main (no Java at all)
  android_main.cpp    EGL windowing, OpenSL audio, touch/key input, plat:: for Android
  AndroidManifest.xml NativeActivity, landscape, hasCode=false, lib_name=game
  build.sh            NDK clang + aapt2 + zipalign + apksigner
tests/
  playthrough.cpp     the bot: scripted route, checkpoint prints, chaos input
  run.sh              sanitizer build + run
tools/
  bake_characters.py  MakeHuman mesh -> .chr + texture atlas (16 characters)
  bake_surfaces.py    photo layers -> surface atlas + 32 decals, Hindi shaping
assets/
  chr/                .chr meshes + baked jpg/png (7 end in _z = zombie)
  tex/                12 surface layers (rexine, steel, wood, field, ...)
  font/               Barlow Condensed Medium/SemiBold (SIL OFL)
docs/ASSETS.md        where every asset came from and its licence — read before reuse
.github/workflows/ci.yml   test + web + apk
```

---

## 4. Architecture

Four layers, one direction of dependency: `platform` <- `gfx` <- `game` <- entry points.

- **The game never calls the OS.** Everything it needs from the outside goes through
  `plat::` (six functions, §2.3 of the header). Three implementations exist:
  file-based for tests, wasm/JS for the browser, Android for the APK.
- **One frame**: `Game::frame(dt)` (game.cpp) — updates clock, train, actors, story beats;
  then `Game::render()` (view.cpp) — builds a `Frame` (eye, lights, fog, letterbox), draws
  the world, then `hud()`.
- **GL access** goes through `src/gfx/gl.h`, a GLES3 subset: real headers on Android,
  the WebGL2 shim in the browser, `gl_null` in tests. Only functions in that subset are
  allowed — there are no client-side arrays, no immediate mode.
- **No exceptions, no RTTI, C++17, snprintf for all formatting.** Compile with
  `-fno-exceptions -fno-rtti`. The tone of the code is plain and direct; keep it that way.
- **Audio** is pull-based: the platform asks for float stereo blocks and hands them to
  `audio::render`. Sounds are oscillators/noise/envelopes in `audio.cpp` — adding a sound
  means adding an enum and a case, never an asset.

---

## 5. The night, act by act (`story.cpp`)

`startAct(a)` stages the act (positioning, lamps, spawns, items); `story(dt)` advances
`beat_` with `bt_` timers. `next()` = `beat_++, bt_ = 0`.

- **-1 Title.** Dark coach, two idle zombies down the aisle, red guard lamp. Menu.
- **0 Ranipur, 22:04.** Platform, booking window, queue of 9 (repeating models — the
  crowd trick), goal "Buy a ticket", then board and sit. Transition when seated at
  berth 13 (seat arg 2, S2) and player walks away in act 1... actually act 0 ends when
  seated (auto `startAct(1)`).
- **1 The night mail.** Opening cinematic (two shots, platform fly-by), the old man's
  speech about Meera, the ticket examiner ("Thirteen. Hm. Nobody ever takes thirteen."),
  Didi's kheer message at +9 s, a thud and a scream at the back of S2; walking back
  there triggers act 2.
- **2 They bite, and then they get up.** Cinematic of the S3 panic, the porter slams the
  door ("Shut it! SHUT THE DOOR!"), latch the S3 door, find a weapon, then the choice:
  **keep the bitten porter or lock him in the toilet** (`fWorkerKept` — it matters in
  act 4). Door breaks (or 45 s), everyone runs to the pantry, latch door 3, fade, act 3.
- **3 Pantry car, 23:51.** TTE: the engine door is locked and the guard has the key.
  Missed call from Ashapur Control — answer the phone: one hour until the sand siding.
  "They follow noise. Walk, don't run. Put your phone on silent." Opening the pantry
  door to leave silently flips to act 4 (direct `act_ = 4`, not `startAct`).
- **4 Going back.** The free-roam heart of the game. Objectives chain: find Meera in S3 →
  take her to the pantry (or drag her along) → guard's van: the **engine key** and the
  **sample case**. Cold guard's van, the kept-porter turns if you saved him, Didi calls,
  sleeping zombies rise (silent mode holds two of them), then unlock the engine door.
- **5 Engine, 00:47.** The driver is one of them; put him down, answer the radio:
  "Signal is green, platform one... Do not let anything through that engine door."
- **6 Distant signal, 01:09.** Hold the engine door. Waves spawn in B1 every 5–9 s.
  Latch the door, then at hold < 22 s brakes scream and the train stops.
- **7 Ashapur Jn, 01:21.** Run for the platform gate while zombies spawn along B1;
  ending card counts survivors, kills, time, secrets of 6.

Retry: dying on an act restarts it (`startAct(act_)` with a snapshot `cp` taken at the
act start), HP floored at 70.

---

## 6. Systems reference

### 6.1 Train geometry (`train.cpp`)

Coaches along +z, platform on **−x**:

| coach | z range |
|---|---|
| guard van | 0 .. 20 |
| S4 | 20.6 .. 40.6 |
| S3 | 41.2 .. 61.2 |
| S2 | 61.8 .. 81.8 |
| pantry | 82.4 .. 102.4 |
| B1 | 103 .. 123 |
| engine | 123.6 .. 143.6 |

Fixed points: ticket window `(-9.35, 1.15, 53)`, exit gate `(-9.4, 1.2, 44)`,
guard's key `(-1.2, 0.78, 2.9)`, sample case `(-1.25, 0.66, 10.8)`, driver's cab
`(.2, 1.2, engine+17)`. Doors: `T.door[0..5]` (0 = S4/platform, 2 = S3, 3 = pantry,
4 = B1, 5 = engine), each with `hp`, `latched`, `broken`, `open`. Lamps per coach:
ON / FLICKER / OFF / RED.

### 6.2 Player and controls

Desktop: WASD/arrows move, mouse look (pointer lock; first click engages, Esc releases),
Shift run, Ctrl crouch, E use, Space attack, RMB shove, P phone, Esc pause, Enter menu.
Key codes the platforms send are the `Key` enum in `game.h` (LEFT=1001 … BACK=1012;
letters are their uppercase charCode).

Touch: left 42% of the screen below 25% height is the **joystick**; buttons (ids from
`view.cpp:153-154`, dispatched by `tbtnPress`):

| id | meaning |
|---|---|
| 0 | use / hand (context) |
| 1 | attack (big, right) |
| 2 | shove |
| 3 | crouch |
| 4 | run (hold) |
| 5 | phone |
| 6 | torch |
| 7 | cycle weapon |
| 8 | settings/pause |
| 9 | drink water |
| 10 | throw handset (lures zombies) |

Center-screen tap also acts as "use" when no button is under the finger.

### 6.3 Interactables

`Interact { kind, coach, arg, p, on }` in `train.cpp`. `findUse()` scores by
`dot*2 - dist*0.35` within reach 1.75 (seats/counters 2.1). Kinds: SEAT, COUNTER,
HIDE (under berths), BELL (pantry, 7 rings = secret), DUCK, POSTER, NOTE, LOCKER
(hatch, 16 possible), LOOT (water / handset), WEAPON, CASE, KEY, REVOLVER, MEERA,
CONTROLS (driver), EXIT (station gate), DOORS.

### 6.4 Actors and AI (`game.cpp`, `game.h` `Mind`)

Humans: SIT, STAND, WALK, FLEE, COWER, FOLLOW, DOWN. Zombies: IDLE, WANDER, HUNT,
SEARCH, BANG (beating a door), STAGGER, DEAD, SLEEP, RISE, DANCE (bell), EAT.
Noise propagation is the core mechanic: `makeNoise(pos, strength)` wakes hunters;
the phone rings (unless silent), throwing a handset calls them away. Zombie roles
(`Role`) tie named characters to story positions.

### 6.5 Combat

Weapons: rod, extinguisher (spray charges), knife, revolver (6 rounds — every shot
makes noise). Swing timing via `P.swing`; grab escape is mash-use; stamina drains on
run. `god` flag (URL `?god=1`) blocks damage only.

### 6.6 Save format

One line, `plat::storeSave`, written on every act start and by `endGame`:

```
TA1 act hp battery hasBits weapon ammo charge water handsets flags
    secrets kills alive clock secretBits look volume quality invert bob
```

`sscanf` with exactly 20 conversions (see `story.cpp save()/load()`). `flags` bit order:
MeeraFound, MeeraSafe, Key, Case, WorkerKept, Ticket. `secretBits` = the 8 `secretGot`
slots. Load only restores settings + stats + act; the act restages itself via `startAct`.

### 6.7 Secrets (all six exist)

1. Ring the pantry bell **7 times** → "Last orders at the pantry car" (a dancer appears).
2. Use the rubber duck → "Inspector Batakh reports for duty".
3. Read the 1994 poster → "Seat 13, 1994".
4. Read the waybill (second read of the note) → "It was never a dog".
5. Open the locker with the chess board → "A half-finished chess game, white to move".
6. Read the poster, then **sit in berth 13** → "Somebody has been sitting here since 1994".

### 6.8 Renderer (`view.cpp`, `src/gfx/`)

Forward pass with per-frame `Frame` state: spot torch, coach lamp colours, fog, hurt
desaturation, letterbox + blur for cinematics, aberration while grabbed. Characters are
`.chr` skeletal meshes with baked texture atlases; surfaces are drawn from the baked
layer atlas with baked AO. UI is rects/lines/text drawn after the world into the same
framebuffer. Text is Barlow Condensed via stb_truetype, batched.

---

## 7. Assets and how they were made

- **Characters**: `tools/bake_characters.py` drives MakeHuman (built from source in
  `/home/user/work/mh`, `libmo.so`) to export 16 people — clothed, posed neutral, baked
  to `assets/chr/<name>.chr` + atlas. Seven zombie variants (`*_z`) are re-bakes with
  decayed skin/clothes. Runtime loads them through `plat::readAsset`.
- **Surfaces**: `tools/bake_surfaces.py` composites 12 photo-derived layers into
  `assets/tex/NN_name.jpg` and cuts 32 decals (posters, stains, graffiti). Hindi text on
  the decals is shaped with uharfbuzz + FreeType (Pillow has no raqm here).
- **Fonts**: Barlow Condensed Medium/SemiBold, SIL OFL, in `assets/font/`.
- **Everything else** — train, props, sounds — is code. The train mesh is generated in
  `train.cpp`; every sound is synthesised in `audio.cpp`.
- **Licences are not uniform.** Some upstream sources are CC0, one has AGPLv3 headers on
  the mesh/clothes files, one is unlicensed. `docs/ASSETS.md` records exactly which is
  which. Do not redistribute the `assets/chr` or `assets/tex` outputs without reading it.

---

## 8. Testing

`tests/playthrough.cpp` is the safety net:

- Boots the game headless (`gl_null`), drives it through both `fWorkerKept` branches.
- Checkpoints print with timestamps: ticket 8.2 s, boarded 24.4 s, scream 70 s,
  latch 97 s, pantry 148 s, control call 157 s, Meera safe ~183 s, key 666 s,
  engine 718 s, hold 726 s, station 826 s, ending 864 s.
- **Chaos phase**: random keys/clicks every ~0.4 s from act 1 on — the point is that
  nothing crashes, nothing asserts, and the story still reaches the end.
- `go: early act 3->4 state 2` in the log is expected (the silent pantry-door flip).

Browser smoke checks (outside the repo, puppeteer + SwiftShader): load the page, wait
for `g_state() !== 0`, screenshot, collect console errors. Fresh page per scene —
SwiftShader stalls cross-navigation on an already-running game page.

---

## 9. CI (`.github/workflows/ci.yml`)

| job | does | result |
|---|---|---|
| `test` | `./tests/run.sh`, tee to `build/playthrough.log` | artifact `playthrough-log` |
| `web` | `pip install ziglang`, `web/build.sh` | artifact `web-preview` (index.html + web/ + assets/) |
| `apk` | `sh android/build.sh`, errors surfaced as annotations | artifact `train-appolocause.apk` |

Runs on every push and PR. The apk job greps its own log into `::error::` annotations
because job logs are not always reachable from restricted networks.

---

## 10. Conventions

- Plain C++17, no exceptions, no RTTI, no Boost, no third-party runtime libs in the game.
- `snprintf`, never `std::to_string` for gameplay text (except where already used in HUD).
- Numbers in code are metres, seconds; the train cruises at 22 m/s.
- Comments explain *why*, one line where possible, no narrating the obvious.
- Commit style: short imperative subject, body in plain prose.
- The code should read like one person wrote it on purpose. No filler, no abstraction
  for its own sake.

---

## 11. If you are starting from this file

1. Clone, `./tests/run.sh`, make sure it ends `ok, 1728 simulated seconds`.
2. `pip install ziglang`, `PYTHON=python3 ./web/build.sh`, serve the repo root, play it.
3. Read `story.cpp` top to bottom — it *is* the design document for the night.
4. Push and let CI build the APK; sideload it and check touch + audio on a phone.
5. Then the remaining list from §1: icon, Pages deploy, denser crowds, on-device pass.

Pages deploy, when you get to it: add a `pages` job — upload `web-preview`, then
`actions/upload-pages-artifact` + `actions/deploy-pages` with `permissions: pages: write`,
triggered on push to `main` only. The repo setting "Source: GitHub Actions" must be on.
