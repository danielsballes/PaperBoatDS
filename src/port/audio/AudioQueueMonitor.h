#pragma once

#include <cstdint>
#include <optional>

namespace Paperboat::Audio {

// Watches the audio backend's queue as the audio thread feeds it, to catch the
// rare stutter heard on the Thor: an episode starts when the queue drops below a
// quarter of its target and ends once it is back above half. Engine-free, so the
// thresholds are unit tested; Audio.cpp logs what it reports.
class QueueMonitor {
public:
    struct Low {
        int32_t buffered = 0;
        int32_t desired = 0;
    };
    struct Recovered {
        int32_t minimum = 0;   // lowest queue seen during the episode
        uint32_t feeds = 0;    // buffers fed while it lasted
        uint32_t episodes = 0; // episodes so far, this one included
    };
    struct Event {
        std::optional<Low> low;
        std::optional<Recovered> recovered;
    };

    // Called with the queue size (in sample frames) right before each feed.
    Event Update(int32_t buffered, int32_t desired);

    bool InEpisode() const {
        return mInEpisode;
    }

private:
    bool mInEpisode = false;
    int32_t mMinimum = 0;
    uint32_t mFeeds = 0;
    uint32_t mEpisodes = 0;
};

} // namespace Paperboat::Audio
