#include <gtest/gtest.h>

#include "FrameProfiler.h"

TEST(FrameProfilerTest, AggregatesFramesPhasesAndSpikes) {
    Perf::FrameProfiler profiler(20.0);

    const double frameMs[4] = {10.0, 30.0, 10.0, 10.0};
    for (int f = 0; f < 4; ++f) {
        profiler.beginFrame();
        profiler.addPhase(Perf::PhaseInput, 1.0 + f);
        double systems[2] = {0.5 + f, 0.25};
        profiler.recordSystemTick(systems, 2);
        profiler.addPhase(Perf::PhaseRenderBackground, 2.0);
        profiler.recordFrame(frameMs[f], 1);
        if (f == 1) {
            EXPECT_TRUE(profiler.lastFrameWasSpike());
            EXPECT_DOUBLE_EQ(profiler.lastFrameMs(), 30.0);
            EXPECT_DOUBLE_EQ(profiler.lastFramePhaseMs()[Perf::PhaseInput], 2.0);
            EXPECT_DOUBLE_EQ(profiler.lastFrameSystemMs()[0], 1.5);
            EXPECT_EQ(profiler.lastFrameSystemCount(), 2u);
        } else {
            EXPECT_FALSE(profiler.lastFrameWasSpike());
        }
    }

    Perf::IntervalStats stats = profiler.consumeIntervalStats();
    EXPECT_EQ(stats.frames, 4u);
    EXPECT_EQ(stats.spikes, 1u);
    EXPECT_DOUBLE_EQ(stats.frameAvgMs, 15.0);
    EXPECT_DOUBLE_EQ(stats.frameMaxMs, 30.0);
    EXPECT_DOUBLE_EQ(stats.frameP50Ms, 10.0);
    EXPECT_DOUBLE_EQ(stats.frameP95Ms, 30.0);
    EXPECT_DOUBLE_EQ(stats.avgFps, 1000.0 / 15.0);
    EXPECT_DOUBLE_EQ(stats.phaseAvgMs[Perf::PhaseInput], 2.5);
    EXPECT_DOUBLE_EQ(stats.phaseMaxMs[Perf::PhaseInput], 4.0);
    EXPECT_DOUBLE_EQ(stats.phaseAvgMs[Perf::PhaseRenderBackground], 2.0);
    EXPECT_EQ(stats.phaseAvgMs[Perf::PhaseEndDrawing], 0.0);
    EXPECT_EQ(stats.simTicks, 4u);
    EXPECT_DOUBLE_EQ(stats.tickAvgMs, (0.75 + 1.75 + 2.75 + 3.75) / 4.0);
    EXPECT_DOUBLE_EQ(stats.tickMaxMs, 3.75);
    EXPECT_EQ(stats.systemCount, 2u);
    EXPECT_DOUBLE_EQ(stats.systemAvgMs[0], 2.0);
    EXPECT_DOUBLE_EQ(stats.systemMaxMs[0], 3.5);
    EXPECT_DOUBLE_EQ(stats.systemAvgMs[1], 0.25);

    Perf::IntervalStats empty = profiler.consumeIntervalStats();
    EXPECT_EQ(empty.frames, 0u);
    EXPECT_EQ(empty.avgFps, 0.0);
}

TEST(FrameProfilerTest, DefaultThresholdAndResetInterval) {
    Perf::FrameProfiler profiler;
    EXPECT_DOUBLE_EQ(profiler.spikeThresholdMs(), 25.0);
    profiler.beginFrame();
    profiler.recordFrame(25.0, 0);
    EXPECT_FALSE(profiler.lastFrameWasSpike());

    profiler.beginFrame();
    profiler.recordFrame(25.01, 0);
    EXPECT_TRUE(profiler.lastFrameWasSpike());

    Perf::IntervalStats stats = profiler.consumeIntervalStats();
    EXPECT_EQ(stats.frames, 2u);
    EXPECT_EQ(stats.spikes, 1u);

    profiler.beginFrame();
    profiler.recordFrame(5.0, 0);
    stats = profiler.consumeIntervalStats();
    EXPECT_EQ(stats.frames, 1u);
    EXPECT_EQ(stats.spikes, 0u);
    EXPECT_DOUBLE_EQ(stats.frameAvgMs, 5.0);
    EXPECT_EQ(Perf::phaseName(0), std::string("input"));
    EXPECT_EQ(Perf::phaseName(Perf::PhaseEndDrawing), std::string("draw"));
}
