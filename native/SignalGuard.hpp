#pragma once
#include <cstdint>

// All times are monotonic milliseconds. Zero means no frame has been seen.
struct StudioSignalGuard {
    uint64_t armedAt = 0;
    bool switched = false;
    bool update(bool eligible, uint64_t now, uint64_t lastFrame, uint64_t timeout) {
        if (!eligible) {
            armedAt = 0;
            switched = false;
            return false;
        }
        if (!armedAt) armedAt = now;
        const auto start = lastFrame > armedAt ? lastFrame : armedAt;
        if (switched || now < start || now - start < timeout) return false;
        switched = true;
        return true;
    }
};
