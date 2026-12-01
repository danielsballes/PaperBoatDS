#include "port/audio/AudioQueueMonitor.h"

#include <gtest/gtest.h>

using Paperboat::Audio::QueueMonitor;

namespace {
constexpr int32_t kDesired = 1680;
}

TEST(AudioQueueMonitor, StaysQuietWhileTheQueueIsHealthy) {
    QueueMonitor monitor;
    for (int32_t buffered : { 1680, 1432, 900, 488, 421 }) {
        const QueueMonitor::Event event = monitor.Update(buffered, kDesired);
        EXPECT_FALSE(event.low.has_value()) << buffered;
        EXPECT_FALSE(event.recovered.has_value()) << buffered;
    }
    EXPECT_FALSE(monitor.InEpisode());
}

TEST(AudioQueueMonitor, ReportsOnceWhenTheQueueRunsLow) {
    QueueMonitor monitor;
    const QueueMonitor::Event first = monitor.Update(419, kDesired);
    ASSERT_TRUE(first.low.has_value());
    EXPECT_EQ(first.low->buffered, 419);
    EXPECT_EQ(first.low->desired, kDesired);
    EXPECT_TRUE(monitor.InEpisode());

    // Still low, or back between the two thresholds: no new report.
    for (int32_t buffered : { 0, 100, 600, 840 }) {
        const QueueMonitor::Event event = monitor.Update(buffered, kDesired);
        EXPECT_FALSE(event.low.has_value()) << buffered;
        EXPECT_FALSE(event.recovered.has_value()) << buffered;
    }
}

TEST(AudioQueueMonitor, ReportsTheRecoveryWithTheMinimumAndLength) {
    QueueMonitor monitor;
    monitor.Update(300, kDesired);
    monitor.Update(0, kDesired);
    monitor.Update(500, kDesired);
    const QueueMonitor::Event event = monitor.Update(841, kDesired);
    ASSERT_TRUE(event.recovered.has_value());
    EXPECT_EQ(event.recovered->minimum, 0);
    EXPECT_EQ(event.recovered->feeds, 3u);
    EXPECT_EQ(event.recovered->episodes, 1u);
    EXPECT_FALSE(monitor.InEpisode());
}

TEST(AudioQueueMonitor, CountsEpisodes) {
    QueueMonitor monitor;
    for (int i = 0; i < 3; i++) {
        monitor.Update(10, kDesired);
        const QueueMonitor::Event event = monitor.Update(kDesired, kDesired);
        ASSERT_TRUE(event.recovered.has_value());
        EXPECT_EQ(event.recovered->episodes, static_cast<uint32_t>(i + 1));
    }
}

TEST(AudioQueueMonitor, IgnoresAnUnknownTarget) {
    QueueMonitor monitor;
    EXPECT_FALSE(monitor.Update(0, 0).low.has_value());
    EXPECT_FALSE(monitor.Update(0, -1).low.has_value());
    EXPECT_FALSE(monitor.InEpisode());
}
