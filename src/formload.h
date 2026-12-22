#pragma once
#include "transfer.h"

namespace Transfer {
enum class LoadResult { Idle, Loading, Ready, Failed };
struct FormRequest {
    Actor scout;
    uint32_t token, start;
    int type, group;
    bool matches(const Actor& next, int nextType, int nextGroup) const {
        return type == nextType && group == nextGroup && scout.same(next);
    }
};
struct LoadProgress {
    uint32_t token = 0, last = 0, bankAt = 0;
    bool requested = false, foundBank = false;

    bool poll(uint32_t id, uint32_t now) {
        if (token != id) { *this = {}; token = id; }
        else if (now - last < 100u) return false;
        last = now;
        return true;
    }

    bool complete(uint32_t now, bool bank, int models) {
        if (!bank) { foundBank = false; return false; }
        if (!foundBank) { foundBank = true; bankAt = now; }
        // Only a fully loaded profile can skip a resource request. Once the
        // game has accepted one, optional linked models get another 6 s.
        return models == 2 || (requested && models == 1 && now - bankAt >= 6000u);
    }
};
struct ShiftQueue {
    Actor scout = {};
    uint32_t start = 0;
    int type = 0;
    bool fromPad = false;
    uint32_t padGeneration = 0;
    void clear() { *this = {}; }
    bool active() const { return type != 0; }
    bool keep(const Actor& player, int selected, uint32_t now, bool focused, bool padLive) const {
        return active() && focused && (!fromPad || padLive) && type == selected &&
            scout.same(player) && now-start < 8000u;
    }
};
} // namespace Transfer
