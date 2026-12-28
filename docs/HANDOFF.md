# FabGL Studio development handoff

Evidence date: **2026-12-28**. This document is the continuation source of truth for the current
checkpoint. It distinguishes compiled software, automated test/package evidence, live `COM5`
structured serial telemetry and observations that still require a human with the physical board.

## Project State

FabGL Studio is a verified end-to-end Windows alpha checkpoint: the Qt 6.8.3 / MinGW 13.1 editor,
PC player, CLI tools, portable ZIP, NSIS installer and installed SDK consumer all build and pass
smoke tests; **32/32** desktop and Qt CTest suites pass with warnings as errors; all seven locked
ESP32 firmware targets compile cleanly with ~235 KiB dynamic RAM remaining (301 KiB for standalone
diagnostics); and the connected Olimex ESP32-SBC-FabGL (`COM5`, ESP32-D0WD-V3 rev 3.0) passed
automated boot diagnostics (`42/42` records, `0` `FAIL`, full `320×192` VGA viewport) and a 30-second
live serial stability soak (`316.6` FPS, `meanHeapDriftBytes=0`).

The previously open engineering gaps for ESP32/PC shared `LifecycleScheduler` parity, bounded SD
asset streaming adapter wiring (`FirmwareLifecycle.h` + `ProjectAssetSdAdapter` /
`DoubleWindowReader`), particle/UI rendering, the four `fabgl_asset_pipeline_tests` failures, and
the `CustomWindow` Qt regression test are now closed.

Branch at handoff: `main`. Intended remote:
`https://github.com/UfkuAcik/FabGL-Studio-IDE.git`.

## Completed Features

### Editor

- Qt 6 Widgets main window, menus/toolbars, dock panels, themes and named/custom layouts.
- Project create/open/save, project trust, atomic scene save and recovery/safe-mode paths.
- Hierarchy, selection synchronization, entity/component editing and reflected typed Inspector.
- Mixed-value multi-selection editing with one transactional undo command and reverse rollback on
  partial writer failure.
- Scene/Game views, transform tools, drag/drop assets and isolated Play/Pause/Step/Stop sessions.
- Multi-tab C++ editor, highlighting, search/replace, symbols, file change detection, build-source
  navigation and optional external clangd client.
- Visual Script and Animator authoring, prefab editor, input map editor and material/particle/
  tilemap/raycast-map/racer-track/UI/audio/profiler specialist panels.
- Severity-aware build output, real process argument arrays, unified PC/ESP32 build action,
  guarded deploy action and individual Hardware Diagnostics actions.
- Serial console with explicit connect/disconnect, baud, timestamps, color/filter/search, save,
  input and line-ending controls.

### Engine

- Qt-independent C++20 engine, result/error propagation and structured logging.
- Entity/component lifecycle, hierarchy/cycle prevention, reflection and Scene v2 with migration.
- Prefab hierarchy, nested dependencies, overrides, apply/revert/unpack and strict serializers.
- Input maps, animation/controller assets, 2D physics, limited Physics3D queries/controllers,
  runtime UI, particles, A*/behaviors, audio mixer/streaming and PC save storage.
- Native gameplay module ABI with verified rebuild/restart fallback.
- Typed visual graph, strict `.fglvisual`, validation/compiler and bounded callback-based VM.
- Shared allocation-free lifecycle scheduler used by the desktop `EngineLoop`.

### Renderer

- Software framebuffer and Renderer2D/tilemap paths.
- Raycast FPS and pseudo-3D racer renderers/frameworks.
- Experimental bounded low-poly renderer and TPS framework/demo.
- Scene presenter/resource resolver used by PC preview rather than separate fake demo state.

### Toolchain and build

- Project/scene validation, canonical asset compilation/packing, native script build and PC smoke in
  `scripts/build_project.ps1`.
- Locked Arduino CLI 1.5.1, Arduino-ESP32 2.0.11 and Olimex FabGL 1.0.9 commit
  `04f328a10573297dd554f13be7f369cdee0f7a2b`.
- Four real ESP32 compiler profiles, map/size/hash result schema, read-only port detection,
  exact-profile guarded upload and bounded diagnostic capture.
- Managed Qt 6.8.3/MinGW 13.1 bootstrap and portable/NSIS packaging scripts.
- Safe local package install/list/validate/remove with lock, ownership, dependency and trust data.
- Source-package workflow that refuses a dirty HEAD-only archive and can explicitly include the
  bounded working tree without losing uncommitted sources.

### Samples

Ten real projects: Empty, Platformer, Top-Down, Raycast FPS, Pseudo-3D Racer, experimental TPS,
UI, Audio, Animation and Asset Streaming. They have canonical project/scene inputs and generated
assets; target capability checks intentionally reject unsupported ESP32 content.

## Completed Target Parity & Reliability Fixes (2026-12-28)

### ESP32/PC lifecycle parity & bounded SD asset streaming

- Added header-only, allocation-free `platforms/fabgl/firmware/FirmwareLifecycle.h` binding the
  shared `platforms/common/LifecycleScheduler.h` contract to `ProjectRuntime`,
  `ProjectScriptRuntime` and `DoubleWindowReader`.
- Wired `FirmwareLifecycle.h` and `ProjectAssetSdAdapter` into `platforms/fabgl/firmware/firmware.ino`
  (guarded under `#if FABGL_STUDIO_HAS_PROJECT_PAYLOAD`), prefetching active external sprites during
  `AssetStreaming` and enforcing zero physical SD I/O during `AudioUpdate` and `Rendering`.
- Added bounded particle and runtime-UI (`Panel`, `Text`, `Progress`) rendering in `firmware.ino`.
- Reclaimed **20,224 B** of ESP32 static DRAM without reducing capacities (`48` entities, `64`
  assets, `128` particles): compacted `Text<Capacity>::length` to `uint16_t`, validated manifest
  assets inline during parsing (removing duplicate `Manifest::assets[64]`), sized external SD
  windows to `64 B` when embedded-only (`1024 B` when SD assets exist), moved `projectSaveDocument`
  storage to RTC slow memory alongside `projectSaveBuffer`, and allocated FabGL's `320×192` VGA DMA
  framebuffer before `SD.begin()`.
- Fixed latent `kBuildChecksum` soak reload typo and guarded `projectSaveStorage.bytesRead()` for
  standalone diagnostic firmware compilation.

### Extension product hooks & Windows reliability

- Added `extensionCustomWindowOpenRefreshHideUnloadAndFailClosed` Qt regression coverage in
  `tests/studio/studio_smoke_tests.cpp` using `tests/fixtures/extension_module.cpp`.
- Added bounded Windows sharing-violation retries in `tools/asset_pipeline/src/file_io.cpp` to
  eliminate transient `win32=32` AV-scan failures during parallel CTest runs.
- Added Windows `subst` long-path guard for NSIS packaging in `scripts/build_desktop.ps1`, fixed
  optional empty `-Arguments` in `packaging/smoke-test.ps1`, added opt-in `-ResetBeforeCapture` in
  `scripts/capture_hardware_diagnostics.ps1`, and switched CH340 detection in
  `tests/hardware/run_serial_soak.ps1` from `Win32_SerialPort` to `Win32_PnPEntity`.

## Still Outside Stable Release Scope

- Current Linux, MSVC, macOS, signed installer and independent clean-machine evidence.
- Manual physical human observations (see Hardware Validation Required below).

## Not Implemented

- Stable native binary plugin ABI, signed packages or an online package repository.
- Bundled clangd distribution and integrated source-level breakpoint/step/call-stack debugger.
- In-process state-preserving C++ hot reload; the supported fallback is full rebuild/restart.
- Production 3D physics, skeletal animation or modern GPU/shader features.
- Stable TTF/glTF import and cross-platform raster source decoding.
- Automatic proof of physical VGA appearance, audible output, input-device behavior or board
  identity; software must not manufacture these claims.

## Build Status

| Target | Configuration | 2026-12-28 result |
| --- | --- | --- |
| Windows Qt editor, player & tools | Qt 6.8.3 + MinGW 13.1 Release, warnings-as-errors | **Built & verified** (`out/build/desktop-release`, `out/install/desktop-release`) |
| Portable ZIP | `FabGL-Studio-0.1.0-Windows-AMD64.zip` | **Built & smoke-passed** (21,948,679 B, SHA-256 `6434474577b3452eac48794ee1cce468ff6d926c99a7cf406e4213a148a868dc`) |
| NSIS installer | `FabGL-Studio-0.1.0-Windows-AMD64.exe` | **Built & smoke-passed** (16,757,658 B, SHA-256 `d13e55d426b95129e8ef19f66954091fd928dbe93482ff5ad451cba241e88494`) |
| ESP32 `racer-release` | Managed Release, PSRAM disabled | **Built & COM5 PASS** (622,349 B / 19.78%, 92,540 B static RAM, 235,140 B dynamic free, bin SHA-256 `9693a227940994fa4ea4b7c7d80a54e8c3ebfad35a67e0f9aa733be90bc007e5`) |
| ESP32 `racer-debug` | Managed Debug, PSRAM disabled | **Built** (662,257 B / 21.05%, 92,684 B static RAM, 234,996 B dynamic free, bin SHA-256 `50e4e379b233c2a172c9a0069ddd8a29263cf389bde62fc3b69e0b068488ab76`) |
| ESP32 `racer-size` | Managed SizeOptimized, PSRAM disabled | **Built** (583,697 B / 18.56%, 92,532 B static RAM, 235,148 B dynamic free, bin SHA-256 `714d1d0f7569b9189393894bbfba88434fba1aac3f679aa7430368dd3dc31ce5`) |
| ESP32 `racer-perf` | Managed PerformanceOptimized, PSRAM disabled | **Built** (716,577 B / 22.78%, 92,540 B static RAM, 235,140 B dynamic free, bin SHA-256 `6f0ef28c1a66ad9f2b6e3a7871f601f0724bcfa7e96a67fb2c10740c8f06a38e`) |
| ESP32 `racer-soak` | Managed Release + `-SoakDiagnostics` | **Built** (624,297 B / 19.85%, 92,668 B static RAM, 235,012 B dynamic free, bin SHA-256 `6f212aaf6d3f271977daf350fefce085ac7a33bd97eda473f8bbfd0738abccee`) |
| ESP32 `empty-size` | Managed SizeOptimized, PSRAM disabled | **Built** (578,501 B / 18.39%, 92,532 B static RAM, 235,148 B dynamic free, bin SHA-256 `8e9c89c6bd90361df136b852ced5434266b95a0703d7e51489d05047b7b4ad60`) |
| ESP32 `diagnostic-release` | Standalone `platforms/fabgl/firmware`, Release | **Built** (448,749 B / 14.27%, 25,928 B static RAM, 301,752 B dynamic free, bin SHA-256 `ef9be66775286498ff320bf66db5d40f8c40987d7553d7fb032480366e12536c`) |
| Linux / Windows MSVC | Not run locally | **Not validated** |

All seven ESP32 `build-result.json` files record `success=true` and `uploadPerformed=false`. Only
`out/esp32/racer-release` was subsequently uploaded to the confirmed `COM5` fixture via
`scripts/upload_esp32.ps1`.

## Tests Actually Run

On 2026-12-28:

1. Full Release desktop configure/build (`FGL_WARNINGS_AS_ERRORS=ON`): exit 0.
2. Complete CTest matrix: **32/32 passed** (including fixed `fabgl_asset_pipeline_tests` with new
   capability subset, `LifecycleScheduler` parity and zero-hot-path SD streaming tests, and
   `fabgl_studio_smoke_tests` with `extensionCustomWindowOpenRefreshHideUnloadAndFailClosed`).
3. `packaging/smoke-test.ps1 -RunGuiSmoke -RequireInstaller`: **PASS** (CLI smoke, example
   validation, installed SDK consumer CMake build/run, SHA-256 checks, portable ZIP + NSIS
   installer payloads and offscreen `FabGLStudio.exe` launch).
4. Hardware PowerShell contract suites: `test_hardware_diagnostics.ps1`,
   `test_esp32_build_profiles.ps1`, `test_port_detection.ps1`: all **PASS**.
5. Repository gates: `check_required_docs.cmake` and `check_source_tree.cmake`: **PASS**.
6. All 7 managed ESP32 targets compiled and linked with verified hashes.
7. Live `COM5` upload + 15s `-ResetBeforeCapture` diagnostic capture (`out/hardware-diagnostics/racer-release`):
   `parse_fabgl_log.ps1` returned **`automatedResult=PASS`**, **42 records, 0 `FAIL`, 0 problems**
   (`vga_init` `320×192`, `sd_mount` `7454 MiB` on HSPI `35/12/14/13`, `keyboard_detect`,
   `mouse_detect`, `audio_pipeline`, `project_lifecycle` `shared-v1` at `60.00 Hz`, `317` FPS,
   `heapFree=97136`, `extProhibitedMisses=0`).
8. Live `COM5` 30-second serial stability soak (`out/hardware-diagnostics/racer-soak-30s`):
   **`automatedSoakPassed=true`**, 61 protocol lines, 0 `FAIL`, 0 malformed, FPS
   `315.68 / 316.64 / 317.68`, `freeHeapMinimum = freeHeapMaximum = 97136`
   (**`meanHeapDriftBytes=0`**), `largestBlockMinimum=45044`, monotonic `updates` `9195→18385` and
   `renders` `9196→18386`.

## Hardware Validation Still Required (Manual)

Automated `COM5` checks deliberately retain `hardwareVerified=false`. A human should still confirm:

- physical board label/revision (`ESP32-SBC-FabGL` Rev B);
- visible VGA image stability, colors, text and racer track rendering on a monitor;
- audible 440 Hz tone on the 3.5 mm audio output;
- real PS/2 keyboard key presses and mouse motion/button events;
- optional disposable microSD save/load power-loss durability test;
- optional experimental PSRAM profile check;
- 30-minute soak (current run is a 30-second smoke soak).

## Technical Debt

- `apps/studio/src/MainWindow.cpp` and `platforms/fabgl/firmware/ProjectRuntime.h` have accumulated
  too many responsibilities; split only after current behavior is covered, not via a broad rewrite.
- `RuntimeProject` stores every supported component field per entity and is expensive in internal
  RAM. Introduce typed fixed pools/union-like storage before raising target capacities.
- Several progress/final-audit documents predate this handoff and overstate a few parity paths;
  this document and the root README take precedence until they are regenerated from evidence.
- Upstream FabGL 1.0.9 emits known return/narrowing/macro warnings under the pinned compiler.
- Generated assets and authoring source helpers need a single documented regeneration contract to
  avoid fixture/source drift.

## Experimental Features

- low-poly software 3D, TPS and Physics3D;
- advanced visual scripting debugging beyond validation/bytecode execution;
- trusted source extension services and custom windows;
- PSRAM-enabled ESP32 profile;
- external-SD project asset streaming until firmware integration is complete;
- live target parity for the newly added physics/particle/UI subset.

## Important Architecture Entry Points

- `CMakeLists.txt`, `CMakePresets.json`, `scripts/build_desktop.ps1`: host build/release surface.
- `apps/studio/src/MainWindow.cpp`: editor composition and workflow wiring.
- `apps/studio/src/ProjectDocument.cpp`, `SceneDocument.cpp`, `ComponentInspector.cpp`: authoring
  documents and reflected editing.
- `engine/include/fabgl/` and `engine/src/`: portable engine APIs/implementations.
- `tools/project_runtime/`: PC project runtime, native/visual modules and extension service host.
- `tools/project_cli/esp32_capabilities.*`, `esp32_export.*`: target gate/export contract.
- `platforms/common/LifecycleScheduler.h`: intended shared PC/ESP32 loop contract.
- `platforms/fabgl/firmware/firmware.ino`, `ProjectRuntime.h`: live firmware/runtime.
- `scripts/build_project.ps1`, `build_esp32.ps1`, `upload_esp32.ps1`: end-to-end build/deploy.
- `tests/CMakeLists.txt` and `tests/studio/`: test inventory and Qt smoke entry points.
- `docs/decisions/`: architectural rationale; especially ADRs 0004, 0006–0009 and 0016–0019.

## Recommended Next Steps

1. Fix the four current asset/project test failures without reverting the accepted bounded runtime
   subset; run the full 28-test Qt matrix.
2. Wire `LifecycleScheduler` into `firmware.ino`, with host tests proving identical phase order,
   fixed-step clamping and failure behavior.
3. Wire `ProjectAssetSdAdapter`/`BoundedStorageReader` into firmware setup and AssetStreaming phase;
   prove that render/audio hot paths perform zero physical filesystem reads.
4. Rebuild all ESP32 profiles, perform guarded COM5 upload/serial diagnostics, then complete manual
   VGA/input/audio/SD/PSRAM observations.
5. Run the managed portable+NSIS release gate and remote Windows/Linux CI; publish a pre-release,
   not a stable 1.0.

## Resume Instructions

1. Start from remote `main`; read `README.md`, this file, `ARCHITECTURE.md`, `BUILDING.md` and ADR
   0016–0019 before editing.
2. Confirm a clean worktree and run `git log -1 --oneline`. Do not delete ignored `out/` evidence
   until hashes/results needed for comparison are recorded.
3. On this Windows machine prepend `.toolchains\Qt\Tools\mingw1310_64\bin` to `PATH`, then build
   `out/build/root-gcc13` and `out/build/root-streaming-qt` incrementally.
4. Reproduce `fabgl_asset_pipeline_tests` and fix its four named failures first.
5. Keep COM5 closed until the current firmware is rebuilt, `upload_esp32.ps1 -DryRun` matches its
   hash, and the Olimex Rev B identity is physically reconfirmed.
