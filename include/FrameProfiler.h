#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace Perf {

enum Phase : size_t {
    PhaseInput = 0,
    PhaseSimulate,
    PhasePollMusic,
    PhaseRenderBackground,
    PhaseRenderEntities,
    PhaseRenderTileRects,
    PhaseRenderEnemiesUnder,
    PhaseRenderObjects,
    PhaseRenderMapGraphics,
    PhaseRenderEnemiesOver,
    PhaseRenderScoreText,
    PhaseRenderHud,
    PhaseEndDrawing,
    PhaseCount
};

constexpr size_t PHASE_COUNT = static_cast<size_t>(PhaseCount);
constexpr size_t MAX_SYSTEMS = 16;

inline const char* phaseName(size_t phase) {
    static const char* const names[PHASE_COUNT] = {
            "input", "sim", "poll", "bg", "entities", "tileRects", "enemiesUnder",
            "objects", "mapGraphics", "enemiesOver", "scoreText", "hud", "draw"
    };
    return phase < PHASE_COUNT ? names[phase] : "?";
}

struct IntervalStats {
    size_t frames = 0;
    size_t spikes = 0;
    double avgFps = 0.0;
    double frameAvgMs = 0.0;
    double frameP50Ms = 0.0;
    double frameP95Ms = 0.0;
    double frameMaxMs = 0.0;
    std::array<double, PHASE_COUNT> phaseAvgMs{};
    std::array<double, PHASE_COUNT> phaseMaxMs{};
    size_t simTicks = 0;
    double tickAvgMs = 0.0;
    double tickMaxMs = 0.0;
    size_t systemCount = 0;
    std::array<double, MAX_SYSTEMS> systemAvgMs{};
    std::array<double, MAX_SYSTEMS> systemMaxMs{};
};

// Lightweight always-on frame profiler: aggregates frame times, per-phase
// render/logic times, per-system tick times and spike counts over a logging
// interval (e.g. the 5 s heartbeat). Memory and per-frame work are O(1) except
// one small vector push per frame used for percentiles at interval boundaries.
class FrameProfiler {
public:
    explicit FrameProfiler(double spikeThresholdMs = 25.0)
        : spikeThresholdMs_(spikeThresholdMs > 0.0 ? spikeThresholdMs : 25.0) {}

    void beginFrame() {
        currentPhaseMs_.fill(0.0);
        currentSystemMs_.fill(0.0);
        currentSystemCount_ = 0;
    }

    void addPhase(Phase phase, double ms) {
        const size_t index = static_cast<size_t>(phase);
        if (index < PHASE_COUNT) {
            currentPhaseMs_[index] += ms;
        }
    }

    void recordSystemTick(const double* systemMs, size_t count) {
        const size_t clamped = std::min(count, MAX_SYSTEMS);
        double total = 0.0;
        for (size_t i = 0; i < clamped; ++i) {
            const double value = systemMs[i];
            currentSystemMs_[i] += value;
            systemSumMs_[i] += value;
            systemMaxMs_[i] = std::max(systemMaxMs_[i], value);
            total += value;
        }
        currentSystemCount_ = std::max(currentSystemCount_, clamped);
        systemCount_ = std::max(systemCount_, clamped);
        tickTotalSumMs_ += total;
        tickMaxMs_ = std::max(tickMaxMs_, total);
        ++tickSamples_;
    }

    void recordFrame(double frameMs, size_t /*simTicksInFrame*/) {
        lastFrameMs_ = frameMs;
        lastFrameWasSpike_ = frameMs > spikeThresholdMs_;
        if (lastFrameWasSpike_) {
            ++spikeCount_;
        }
        lastFramePhaseMs_ = currentPhaseMs_;
        lastFrameSystemMs_ = currentSystemMs_;
        lastFrameSystemCount_ = currentSystemCount_;

        ++frames_;
        frameTimesMs_.push_back(frameMs);
        frameSumMs_ += frameMs;
        frameMaxMs_ = std::max(frameMaxMs_, frameMs);
        for (size_t i = 0; i < PHASE_COUNT; ++i) {
            phaseSumMs_[i] += currentPhaseMs_[i];
            phaseMaxMs_[i] = std::max(phaseMaxMs_[i], currentPhaseMs_[i]);
        }
    }

    IntervalStats consumeIntervalStats() {
        IntervalStats stats;
        stats.frames = frames_;
        stats.spikes = spikeCount_;
        stats.frameMaxMs = frameMaxMs_;
        stats.simTicks = tickSamples_;
        stats.tickAvgMs = tickSamples_ > 0 ? tickTotalSumMs_ / static_cast<double>(tickSamples_) : 0.0;
        stats.tickMaxMs = tickMaxMs_;
        stats.systemCount = systemCount_;
        if (frames_ > 0) {
            stats.frameAvgMs = frameSumMs_ / static_cast<double>(frames_);
            stats.avgFps = stats.frameAvgMs > 0.0 ? 1000.0 / stats.frameAvgMs : 0.0;
            std::vector<double> sorted = frameTimesMs_;
            std::sort(sorted.begin(), sorted.end());
            const size_t last = sorted.size() - 1;
            stats.frameP50Ms = sorted[static_cast<size_t>(last * 0.5 + 0.5)];
            stats.frameP95Ms = sorted[static_cast<size_t>(last * 0.95 + 0.5)];
            for (size_t i = 0; i < PHASE_COUNT; ++i) {
                stats.phaseAvgMs[i] = phaseSumMs_[i] / static_cast<double>(frames_);
                stats.phaseMaxMs[i] = phaseMaxMs_[i];
            }
        }
        if (tickSamples_ > 0) {
            for (size_t i = 0; i < MAX_SYSTEMS; ++i) {
                stats.systemAvgMs[i] = systemSumMs_[i] / static_cast<double>(tickSamples_);
                stats.systemMaxMs[i] = systemMaxMs_[i];
            }
        }
        resetInterval();
        return stats;
    }

    void resetInterval() {
        frames_ = 0;
        spikeCount_ = 0;
        frameTimesMs_.clear();
        frameSumMs_ = 0.0;
        frameMaxMs_ = 0.0;
        phaseSumMs_.fill(0.0);
        phaseMaxMs_.fill(0.0);
        tickSamples_ = 0;
        tickTotalSumMs_ = 0.0;
        tickMaxMs_ = 0.0;
        systemCount_ = 0;
        systemSumMs_.fill(0.0);
        systemMaxMs_.fill(0.0);
    }

    double spikeThresholdMs() const { return spikeThresholdMs_; }
    bool lastFrameWasSpike() const { return lastFrameWasSpike_; }
    double lastFrameMs() const { return lastFrameMs_; }
    const std::array<double, PHASE_COUNT>& lastFramePhaseMs() const { return lastFramePhaseMs_; }
    const std::array<double, MAX_SYSTEMS>& lastFrameSystemMs() const { return lastFrameSystemMs_; }
    size_t lastFrameSystemCount() const { return lastFrameSystemCount_; }

private:
    double spikeThresholdMs_ = 25.0;

    std::array<double, PHASE_COUNT> currentPhaseMs_{};
    std::array<double, MAX_SYSTEMS> currentSystemMs_{};
    size_t currentSystemCount_ = 0;

    std::array<double, PHASE_COUNT> lastFramePhaseMs_{};
    std::array<double, MAX_SYSTEMS> lastFrameSystemMs_{};
    size_t lastFrameSystemCount_ = 0;
    double lastFrameMs_ = 0.0;
    bool lastFrameWasSpike_ = false;

    size_t frames_ = 0;
    size_t spikeCount_ = 0;
    std::vector<double> frameTimesMs_;
    double frameSumMs_ = 0.0;
    double frameMaxMs_ = 0.0;
    std::array<double, PHASE_COUNT> phaseSumMs_{};
    std::array<double, PHASE_COUNT> phaseMaxMs_{};
    size_t tickSamples_ = 0;
    double tickTotalSumMs_ = 0.0;
    double tickMaxMs_ = 0.0;
    size_t systemCount_ = 0;
    std::array<double, MAX_SYSTEMS> systemSumMs_{};
    std::array<double, MAX_SYSTEMS> systemMaxMs_{};
};

} // namespace Perf
