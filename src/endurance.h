// The game thread marks battle frames. The worker owns the charge budget.
// Durations in the INI are in seconds, all elapsed values are in milliseconds.
#pragma once
#include <stdint.h>

struct BattleClock {
    uint32_t elapsed = 0, last = 0;
    bool playing = false, pendingMission = true;

    // Called on a pool update. A pause may stop the updates entirely, so also
    // discard the first long gap on resume. Never rewind elapsed between missions.
    bool frame(uint32_t now, bool active, bool betweenMissions) {
        if (betweenMissions) pendingMission = true;
        const bool newMission = active && pendingMission;
        if (newMission) pendingMission = false;
        const uint32_t dt = now - last;
        if (playing && active && dt <= 250) elapsed += dt;
        last = now;
        playing = active;
        return newMission;
    }
};

struct ShiftBudget {
    static int durationSetting(int saved, int version) {
        return version < 2 && saved == 30 ? 90 : saved;
    }
    int duration = 90, capacity = 2, recharge = 60;
    int normal = 30, knockout = 60, colossal = 90, colossalKnockout = 120;

    int charges = 2;
    uint32_t remaining = 0, recovery = 0, progress = 0;
    bool shifted = false, large = false;

    void reset() {
        charges = capacity;
        remaining = recovery = progress = 0;
        shifted = large = false;
    }

    static int seconds(uint32_t ms) { return (int)((ms + 999) / 1000); }
    uint32_t nextCharge() const { return charges == capacity ? 0 : recharge * 1000u - progress; }
    int waitSeconds() const {
        const uint32_t emptyWait = charges ? 0 : nextCharge();
        return seconds(recovery > emptyWait ? recovery : emptyWait);
    }

    // Call only after the selected form has successfully taken control.
    bool enter(bool isColossal) {
        if (shifted || waitSeconds() || charges == 0) return false;
        shifted = true;
        large = isColossal;
        remaining = duration * 1000u;
        --charges;
        return true;
    }
    void leave(bool knockedOut) {
        if (!shifted) return;
        recovery = 1000u * (large ? (knockedOut ? colossalKnockout : colossal)
                                  : (knockedOut ? knockout : normal));
        remaining = 0;
        shifted = large = false;
    }

    // Return the warning threshold just crossed, once. Partial progress
    // towards the next charge is preserved when a spare charge is spent.
    int advance(uint32_t dt) {
        if (shifted) {
            const uint32_t before = remaining;
            remaining = dt >= remaining ? 0 : remaining - dt;
            if (remaining && before > 5000 && remaining <= 5000) return 5;
            if (remaining && before > 10000 && remaining <= 10000) return 10;
        } else {
            recovery = dt >= recovery ? 0 : recovery - dt;
            const uint32_t cost = recharge * 1000u;
            while (charges < capacity && dt >= cost - progress) {
                dt -= cost - progress;
                ++charges;
                progress = 0;
            }
            if (charges < capacity) progress += dt;
        }
        return 0;
    }
};
