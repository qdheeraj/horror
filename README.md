# u knew (Train Appolocause)

A horror night on the Night Mail: buy a ticket at Ranipur, sit down, and by kilometre 61
the last coach is dead and walking. Survive until Ashapur. Hand-written C++ — no engine,
no Java, no samples: the train, the people and every sound come out of the source.

## Play the preview (no APK)

The repo root is a static site. Any PC browser works:

```sh
python3 -m http.server 8765
# open http://localhost:8765/
```

- Mouse look + WASD, E use, Space attack, P phone. Or add `?touch=1` for the phone layout.
- `?act=1..7` jumps into the night, `?god=1` makes you unkillable.

Rebuild the wasm after source changes: `pip install ziglang && PYTHON=python3 ./web/build.sh`.

## Tests

```sh
./tests/run.sh      # sanitizer build, bot plays both branches to the end
```

Ends with `ok, 1728 simulated seconds` when the night still works.

## CI and the APK

Every push runs `.github/workflows/ci.yml`: the playthrough test, the wasm build, and an
**APK** (NDK clang → `libgame.so`, packed with `aapt2`, signed). Download
`train-appolocause.apk` from the run's artifacts and sideload it — arm64-v8a, minSdk 24.
Locally: `sh android/build.sh` with `ANDROID_HOME` set.

## Read first

- `TODO.md` — the whole map: architecture, act-by-act story, systems, what's left.
- `docs/ASSETS.md` — where the baked art came from and what its licences allow.
