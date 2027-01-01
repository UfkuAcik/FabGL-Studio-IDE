# Changelog

All notable changes are documented here. The format follows Keep a Changelog and versions use
Semantic Versioning once public releases begin.

## [Unreleased]

## [0.1.1] - 2027-01-01

### Fixed

- Achieved 6/6 green GitHub Actions CI across Windows desktop packaging, ESP32 firmware
  compile, documentation/formatting, Linux Qt offscreen build/tests/GUI smoke, Linux ASan/UBSan
  regression checks, and Clang build/`clang-tidy` static analysis.
- Fixed destructor signal teardown UAF in `CodeEditorWidget` and `ClangdClient` by disconnecting
  outgoing signals and guarding teardown state.
- Queued `BuildRunner` `QProcess::finished` emission and stopped active `StudioPlaySession` inside
  `MainWindow::~MainWindow()` to prevent re-entrant teardown faults.
- Replaced in-place native gameplay module overwrite with atomic temp-file copy + `Move-Item` in
  `StudioSmokeTests::nativeSourceSaveRestartsPreviewAndCoalescesBuilds()` to prevent glibc
  `dlsym` corruption on Linux, and checked `pwsh` on non-Windows hosts.
- Switched `Result<T>` internal storage from `std::variant<T, Error>` to `std::optional<T>` +
  `Error`, added `NOLINTNEXTLINE` annotations on bitmask enum casts, and fixed dead-store and
  null-pointer `clang-tidy` diagnostics.
- Resolved GCC 13 `-Werror=array-bounds` on single-element vector initializer-list assignments,
  fixed `uint16_t` bitwise conversion warnings in `ProjectSaveRuntime.h`, and added missing
  `fgl_enable_sanitizers(...)` calls to `fabgl_toolchain_manager` and test module targets.
- Normalized all 283 first-party C/C++ files with `clang-format` 18.1.8 while preserving
  `<windows.h>` before `<mmsystem.h>` in `apps/player_pc/win32_audio.h`.

## [0.1.0] - 2026-12-28

### Added

- Greenfield C++20/CMake project foundation with dependency-free core build path.
- Architecture, roadmap, assumptions, risks, and initial ADRs.
- Portable ECS/scene/reflection core, scene v2 migration, input, 2D/experimental 3D physics,
  animation, native/audio mixing, hierarchical prefabs, materials, visual bytecode, UI,
  particles, navigation, profiling and persistent save storage.
- Versioned reflected C++ gameplay script API, safe starter-script generator and deterministic
  external project compile/link integration.
- Automatic fail-closed native gameplay preview restart on clean source saves/reloads, preserving
  Studio Playing/Paused or external-player kind, coalescing builds, validating module results, and
  honoring extension pre/post build lifecycle hooks.
- Deterministic 2D, raycast, pseudo-3D racer, and experimental low-poly renderers.
- Native Windows/headless PC player with WinMM output and ten deterministic project replays.
- Image/atlas/thumbnail, audio, CSV/JSON tilemap, OBJ and BDF import, GUID database/cache and
  deterministic target packs.
- Qt 6 Studio with reflected Inspector, functional Scene/Game/Code/Visual/Animator/Profiler/
  Memory/Build tools, play-state cloning, undo/redo, themes, named layouts and serial workflows.
- Transactional mixed-value multi-selection editing, trusted bounded AssetImporter/
  CustomInspector/CustomWindow product hooks, severity-aware build output, and Studio actions for
  the unified ESP32 build/deploy and individual hardware-diagnostic workflows.
- Atomic autosave/recovery, safe mode, last-project restore and explicit external-project trust.
- Schema-2 local package manager with install/list/validate/remove, locks, ownership and
  content-bound executable trust.
- Locked Arduino-ESP32/FabGL profiles, project export, diagnostic firmware, guarded upload and
  serial scripts.
- A portable allocation-free `LifecycleScheduler` (`platforms/common/LifecycleScheduler.h`) and
  `FirmwareLifecycle.h` controller wired directly into `platforms/fabgl/firmware/firmware.ino`,
  binding `ProjectAssetSdAdapter` / `DoubleWindowReader` during `AssetStreaming` (zero physical
  SD reads in render/audio hot paths), plus bounded particle and runtime-UI rendering.
- Reclaimed 20,224 B of ESP32 static DRAM without lowering capacities (`48` entities, `64` assets,
  `128` particles) by compacting `Text<Capacity>::length` to `uint16_t`, validating manifest assets
  inline during parsing, sizing external SD windows to 64 B when embedded-only (1024 B when SD
  assets are present), placing save documents in RTC slow memory, and allocating FabGL's `320x192`
  VGA DMA framebuffer before `SD.begin()`.
- Dedicated Qt regression coverage for extension `CustomWindow` open, refresh, hide, unload and
  fail-closed disabling, plus capability subset tests for `Collider2D`, `Rigidbody2D`,
  `ParticleEmitter` and `UITransform`.
- Windows `subst` long-path guard for NSIS packaging, opt-in `-ResetBeforeCapture` in
  `scripts/capture_hardware_diagnostics.ps1`, and `Win32_PnPEntity` CH340 detection in
  `tests/hardware/run_serial_soak.ps1`.

### Fixed

- Bounded Windows sharing-violation retries in `tools/asset_pipeline/src/file_io.cpp` for atomic
  file creation and commit, eliminating transient `ERROR_SHARING_VIOLATION` (`win32=32`) failures
  under parallel CTest runs with real-time antivirus scanning.
- Optional empty `-Arguments` handling in `packaging/smoke-test.ps1`.
- Latent `kBuildChecksum` typo in `firmware.ino` soak reload and `#if` guard for standalone
  diagnostic firmware compilation (`FABGL_STUDIO_HAS_PROJECT_PAYLOAD == 0`).
- Cross-platform CI, strict-warning/security/replay tests, Qt deployment, portable ZIP and pinned
  NSIS installer flow.

### Security

- Enforced separate project and package trust, bounded canonical paths, reparse/link rejection,
  program/argument process APIs, telemetry-off defaults and exact port/profile upload approval.
