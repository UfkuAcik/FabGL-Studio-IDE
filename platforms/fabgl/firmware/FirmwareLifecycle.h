#pragma once

// Portable, allocation-free firmware lifecycle controller binding the shared
// LifecycleScheduler contract to ProjectRuntime, ProjectScriptRuntime and the
// bounded double-window SD asset reader. No Arduino headers are required, so
// host tests execute the exact same phase order, clamping and no-hot-path-I/O
// contract used on the Olimex ESP32-SBC-FabGL target.

#include "BoundedStorageReader.h"
#include "ProjectRuntime.h"
#include "ProjectScriptRuntime.h"

#if defined(__has_include)
#if __has_include("LifecycleScheduler.h")
#include "LifecycleScheduler.h"
#else
#include "../../common/LifecycleScheduler.h"
#endif
#else
#include "LifecycleScheduler.h"
#endif

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace fabgl_firmware_lifecycle {

struct ExternalPackExpectation final {
    std::size_t expectedAssetCount = 0U;
    std::uint64_t expectedPayloadChecksum = 0U;
    std::uint64_t expectedBuildChecksum = 0U;
};

struct Callbacks final {
    void* context = nullptr;
    bool (*onBindPersistence)(void* context) noexcept = nullptr;
    bool (*onOpenExternalPack)(void* context,
                               fabgl_bounded_storage::Source& source) noexcept = nullptr;
    void (*onCloseExternalPack)(void* context) noexcept = nullptr;
    bool (*onAudioUpdate)(void* context, double deltaSeconds) noexcept = nullptr;
    bool (*onRenderSubmission)(void* context, double interpolationAlpha) noexcept = nullptr;
    bool (*onRender)(void* context) noexcept = nullptr;
    bool (*onPresent)(void* context) noexcept = nullptr;
    void (*onPhaseTrace)(void* context, fabgl_lifecycle::Phase phase,
                         double value) noexcept = nullptr;
};

struct Stats final {
    std::uint64_t lifecycleFrames = 0U;
    std::uint64_t fixedStepsTotal = 0U;
    std::uint64_t droppedFixedStepsTotal = 0U;
    std::uint64_t streamingPrefetchCount = 0U;
    std::uint64_t streamingPrefetchFailures = 0U;
};

template <typename EmbeddedReader, std::size_t ExternalWindowBytes = 2048U>
class RuntimeController final {
  public:
    using ExternalReader = fabgl_bounded_storage::DoubleWindowReader<ExternalWindowBytes>;
    using RoutedReader = fabgl_project_runtime::RoutedAssetReader<EmbeddedReader, ExternalReader>;

    bool initialize(const fabgl_lifecycle::Config& config, const EmbeddedReader& embeddedReader,
                    const std::size_t expectedAssetCount,
                    const std::uint64_t expectedPayloadChecksum,
                    const std::uint64_t expectedBuildChecksum, const char* expectedTargetProfile,
                    const ExternalPackExpectation& externalExpectation,
                    fabgl_project_runtime::RuntimeProject& runtime,
                    fabgl_project_scripts::Runtime& scriptRuntime,
                    const fabgl_project_scripts::GetModuleFunction getScriptModule,
                    const bool scriptsRequired, const Callbacks& callbacks,
                    fabgl_project_runtime::Failure& failure) noexcept {
        shutdown(callbacks);
        config_ = config;
        embeddedReader_ = &embeddedReader;
        expectedAssetCount_ = expectedAssetCount;
        expectedPayloadChecksum_ = expectedPayloadChecksum;
        expectedBuildChecksum_ = expectedBuildChecksum;
        expectedTargetProfile_ = expectedTargetProfile;
        externalExpectation_ = externalExpectation;
        runtime_ = &runtime;
        scriptRuntime_ = &scriptRuntime;
        getScriptModule_ = getScriptModule;
        scriptsRequired_ = scriptsRequired;
        callbacks_ = callbacks;
        failure_ = &failure;
        lastOutcome_ = fabgl_lifecycle::Outcome();
        externalBound_ = false;
        externalOpenFailed_ = false;
        externalBindFailed_ = false;
        scriptInitFailed_ = false;
        std::memset(spritePrefetched_, 0, sizeof(spritePrefetched_));
        stats_ = Stats();

        InitHooks hooks{*this};
        lastOutcome_ = fabgl_lifecycle::initialize(config_, state_, hooks);
        return lastOutcome_.ok;
    }

    fabgl_lifecycle::Outcome tick(const double frameDeltaSeconds) noexcept {
        if (runtime_ == nullptr || scriptRuntime_ == nullptr || !state_.initialized) {
            fabgl_lifecycle::Outcome failed;
            failed.ok = false;
            return failed;
        }
        TickHooks hooks{*this};
        lastOutcome_ = fabgl_lifecycle::tick(config_, state_, frameDeltaSeconds, hooks);
        if (lastOutcome_.ok) {
            ++stats_.lifecycleFrames;
            stats_.fixedStepsTotal += lastOutcome_.frame.fixedUpdateCount;
            stats_.droppedFixedStepsTotal += lastOutcome_.frame.droppedFixedUpdateCount;
        }
        return lastOutcome_;
    }

    void shutdown(const Callbacks& callbacks) noexcept {
        callbacks_ = callbacks;
        ShutdownHooks hooks{*this};
        fabgl_lifecycle::shutdown(state_, hooks);
        if (!state_.initialized && externalBound_) {
            externalReader_.setAccessAllowed(false);
            externalReader_.invalidate();
            externalBound_ = false;
            if (callbacks_.onCloseExternalPack != nullptr)
                callbacks_.onCloseExternalPack(callbacks_.context);
        }
    }

    void shutdown() noexcept {
        shutdown(callbacks_);
    }

    [[nodiscard]] RoutedReader routedReader() const noexcept {
        return RoutedReader{*embeddedReader_, externalReader_};
    }

    [[nodiscard]] const ExternalReader& externalReader() const noexcept {
        return externalReader_;
    }

    [[nodiscard]] ExternalReader& externalReader() noexcept {
        return externalReader_;
    }

    [[nodiscard]] bool externalBound() const noexcept {
        return externalBound_;
    }

    [[nodiscard]] bool externalOpenFailed() const noexcept {
        return externalOpenFailed_;
    }

    [[nodiscard]] bool externalBindFailed() const noexcept {
        return externalBindFailed_;
    }

    [[nodiscard]] bool scriptInitFailed() const noexcept {
        return scriptInitFailed_;
    }

    [[nodiscard]] bool spritePrefetched(const std::size_t entityIndex) const noexcept {
        if (entityIndex >= fabgl_project_runtime::kMaximumEntities)
            return false;
        return spritePrefetched_[entityIndex];
    }

    [[nodiscard]] const fabgl_lifecycle::State& state() const noexcept {
        return state_;
    }

    [[nodiscard]] const fabgl_lifecycle::Config& config() const noexcept {
        return config_;
    }

    [[nodiscard]] const fabgl_lifecycle::Outcome& lastOutcome() const noexcept {
        return lastOutcome_;
    }

    [[nodiscard]] const Stats& stats() const noexcept {
        return stats_;
    }

  private:
    void trace(const fabgl_lifecycle::Phase phase, const double value) const noexcept {
        if (callbacks_.onPhaseTrace != nullptr)
            callbacks_.onPhaseTrace(callbacks_.context, phase, value);
    }

    void closeExternal() noexcept {
        externalReader_.setAccessAllowed(false);
        externalReader_.invalidate();
        externalBound_ = false;
        if (callbacks_.onCloseExternalPack != nullptr)
            callbacks_.onCloseExternalPack(callbacks_.context);
    }

    void streamActiveSprites() noexcept {
        std::memset(spritePrefetched_, 0, sizeof(spritePrefetched_));
        if (!externalBound_ || runtime_ == nullptr)
            return;
        externalReader_.setAccessAllowed(true);
        for (std::size_t index = 0U; index < runtime_->scene.entityCount; ++index) {
            const auto& entity = runtime_->scene.entities[index];
            if (!entity.active ||
                (entity.components & fabgl_project_runtime::Component::Sprite) == 0U ||
                entity.sprite.isNil()) {
                continue;
            }
            const auto* asset = runtime_->findAsset(entity.sprite);
            if (asset == nullptr || !asset->external())
                continue;
            if (asset->contentSize == 0U || asset->contentSize > ExternalWindowBytes) {
                ++stats_.streamingPrefetchFailures;
                continue;
            }
            const auto offset = static_cast<std::size_t>(
                asset->contentOffset & fabgl_project_runtime::kExternalOffsetMask);
            if (externalReader_.prefetch(offset, static_cast<std::size_t>(asset->contentSize))) {
                spritePrefetched_[index] = true;
                ++stats_.streamingPrefetchCount;
            } else {
                ++stats_.streamingPrefetchFailures;
            }
        }
        externalReader_.setAccessAllowed(false);
    }

    struct InitHooks final {
        RuntimeController& self;

        bool run(const fabgl_lifecycle::Phase phase, const double value) noexcept {
            self.trace(phase, value);
            switch (phase) {
            case fabgl_lifecycle::Phase::Initialization:
                self.externalReader_.setAccessAllowed(false);
                self.externalReader_.invalidate();
                self.externalBound_ = false;
                std::memset(self.spritePrefetched_, 0, sizeof(self.spritePrefetched_));
                return true;
            case fabgl_lifecycle::Phase::ResourceLoading: {
                if (!fabgl_project_runtime::loadProject(
                        *self.embeddedReader_, self.expectedAssetCount_,
                        self.expectedPayloadChecksum_, self.expectedBuildChecksum_,
                        self.expectedTargetProfile_, *self.runtime_, *self.failure_)) {
                    return false;
                }
                if (self.externalExpectation_.expectedAssetCount > 0U) {
                    fabgl_bounded_storage::Source source;
                    if (self.callbacks_.onOpenExternalPack == nullptr ||
                        !self.callbacks_.onOpenExternalPack(self.callbacks_.context, source)) {
                        self.externalOpenFailed_ = true;
                        self.failure_->set(fabgl_project_runtime::ErrorCode::MissingAsset, 0U,
                                           "external SD asset pack unavailable");
                        return false;
                    }
                    self.externalReader_.bind(source);
                    self.externalReader_.setAccessAllowed(true);
                    const bool bound = fabgl_project_runtime::bindExternalAssetPack(
                        self.externalReader_, self.externalExpectation_.expectedAssetCount,
                        self.externalExpectation_.expectedPayloadChecksum,
                        self.externalExpectation_.expectedBuildChecksum, *self.runtime_,
                        *self.failure_);
                    const bool deferredOk =
                        bound && fabgl_project_runtime::loadDeferredRuntimeAssets(
                                     self.routedReader(), *self.runtime_, *self.failure_);
                    self.externalReader_.setAccessAllowed(false);
                    if (!deferredOk) {
                        self.externalBindFailed_ = true;
                        return false;
                    }
                    self.externalBound_ = true;
                }
                return true;
            }
            case fabgl_lifecycle::Phase::SceneLoading:
                if (self.callbacks_.onBindPersistence != nullptr &&
                    !self.callbacks_.onBindPersistence(self.callbacks_.context)) {
                    return false;
                }
                if (!self.scriptRuntime_->initialize(self.getScriptModule_, *self.runtime_,
                                                     self.scriptsRequired_)) {
                    self.scriptInitFailed_ = true;
                    return false;
                }
                return true;
            case fabgl_lifecycle::Phase::Shutdown:
                self.closeExternal();
                return true;
            default:
                return true;
            }
        }
    };

    struct TickHooks final {
        RuntimeController& self;

        bool run(const fabgl_lifecycle::Phase phase, const double value) noexcept {
            self.trace(phase, value);
            const auto dt = static_cast<float>(value);
            switch (phase) {
            case fabgl_lifecycle::Phase::FixedUpdate:
                self.runtime_->fixedUpdate(dt);
                return true;
            case fabgl_lifecycle::Phase::PhysicsUpdate:
                self.runtime_->physicsUpdate(dt);
                return true;
            case fabgl_lifecycle::Phase::VariableUpdate:
                self.scriptRuntime_->update(*self.runtime_, dt);
                self.runtime_->variableUpdate(dt);
                return true;
            case fabgl_lifecycle::Phase::AiUpdate:
                return true;
            case fabgl_lifecycle::Phase::AnimationUpdate:
                self.runtime_->animationUpdate(dt);
                return true;
            case fabgl_lifecycle::Phase::AudioUpdate:
                self.externalReader_.setAccessAllowed(false);
                return self.callbacks_.onAudioUpdate == nullptr ||
                       self.callbacks_.onAudioUpdate(self.callbacks_.context, value);
            case fabgl_lifecycle::Phase::AssetStreaming:
                self.streamActiveSprites();
                return true;
            case fabgl_lifecycle::Phase::RenderSubmission:
                self.externalReader_.setAccessAllowed(false);
                return self.callbacks_.onRenderSubmission == nullptr ||
                       self.callbacks_.onRenderSubmission(self.callbacks_.context, value);
            case fabgl_lifecycle::Phase::Rendering:
                self.externalReader_.setAccessAllowed(false);
                return self.callbacks_.onRender == nullptr ||
                       self.callbacks_.onRender(self.callbacks_.context);
            case fabgl_lifecycle::Phase::Present:
                self.externalReader_.setAccessAllowed(false);
                return self.callbacks_.onPresent == nullptr ||
                       self.callbacks_.onPresent(self.callbacks_.context);
            default:
                return true;
            }
        }
    };

    struct ShutdownHooks final {
        RuntimeController& self;

        bool run(const fabgl_lifecycle::Phase phase, const double value) noexcept {
            self.trace(phase, value);
            if (phase == fabgl_lifecycle::Phase::Shutdown)
                self.closeExternal();
            return true;
        }
    };

    fabgl_lifecycle::Config config_;
    fabgl_lifecycle::State state_;
    const EmbeddedReader* embeddedReader_ = nullptr;
    ExternalReader externalReader_;
    std::size_t expectedAssetCount_ = 0U;
    std::uint64_t expectedPayloadChecksum_ = 0U;
    std::uint64_t expectedBuildChecksum_ = 0U;
    const char* expectedTargetProfile_ = nullptr;
    ExternalPackExpectation externalExpectation_;
    fabgl_project_runtime::RuntimeProject* runtime_ = nullptr;
    fabgl_project_scripts::Runtime* scriptRuntime_ = nullptr;
    fabgl_project_scripts::GetModuleFunction getScriptModule_ = nullptr;
    bool scriptsRequired_ = false;
    Callbacks callbacks_;
    fabgl_project_runtime::Failure* failure_ = nullptr;
    fabgl_lifecycle::Outcome lastOutcome_;
    bool externalBound_ = false;
    bool externalOpenFailed_ = false;
    bool externalBindFailed_ = false;
    bool scriptInitFailed_ = false;
    bool spritePrefetched_[fabgl_project_runtime::kMaximumEntities]{};
    Stats stats_;
};

} // namespace fabgl_firmware_lifecycle
