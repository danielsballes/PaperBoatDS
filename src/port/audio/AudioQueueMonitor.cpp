#include "port/audio/AudioQueueMonitor.h"

#include <algorithm>

namespace Paperboat::Audio {

QueueMonitor::Event QueueMonitor::Update(int32_t buffered, int32_t desired) {
    Event event;
    if (desired <= 0) {
        return event;
    }

    if (!mInEpisode) {
        if (buffered * 4 < desired) {
            mInEpisode = true;
            mMinimum = buffered;
            mFeeds = 1;
            mEpisodes++;
            event.low = Low { buffered, desired };
        }
        return event;
    }

    mMinimum = std::min(mMinimum, buffered);
    if (buffered * 2 > desired) {
        mInEpisode = false;
        event.recovered = Recovered { mMinimum, mFeeds, mEpisodes };
        return event;
    }
    mFeeds++;
    return event;
}

} // namespace Paperboat::Audio
