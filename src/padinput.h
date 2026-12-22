#pragma once
#include <atomic>
#include <stdint.h>

enum : uint32_t { PB_X = 1, PB_Y = 2, PB_A = 4, PB_B = 8, PB_LB = 16, PB_RB = 32, PB_LT = 64, PB_RT = 128, PB_L3 = 256, PB_R3 = 512, PB_BACK = 1024, PB_START = 2048, PB_UP = 1u << 12, PB_RIGHT = 1u << 13, PB_DOWN = 1u << 14, PB_LEFT = 1u << 15 };

static inline uint32_t PadShiftMask(int family) {
    return PB_L3 | PB_R3 | (family == 2 ? 0u : PB_LB | PB_RB);
}

// One controller at a time. Only the game poll changes held buttons. The
// worker can consume a complete press after all four buttons have gone up.
class PadInput {
    static constexpr uint32_t kButtons = 0xffffu;
    static constexpr uint32_t kConnected = 1u << 16;
    static constexpr uint32_t kPollMs = 300;
    static constexpr uint32_t kPressMs = 500;  // consume a short press even if released between worker updates
    std::atomic<uint64_t> sample{0};  // latest poll time (high word), connected flag and visible buttons
    std::atomic<uint64_t> press{0};   // one pending request, encoded as time + 1 so tick zero is valid
    uint32_t held = 0;
    bool latched = false;

    static bool live(uint64_t value, uint32_t now) {
        return (value & kConnected) && now - uint32_t(value >> 32) < kPollMs;
    }

public:
    void disconnect() {
        press.store(0);
        sample.store(0);
        latched = false;
        held = 0;
    }

    // Returns the buttons to hide from the Scout. Two Xbox sticks on their
    // own still belong to the game. Once complete, wait for a neutral grip
    // before rearming so a bouncing bumper cannot immediately change back.
    uint32_t poll(uint32_t now, uint32_t raw, int family, bool enabled, bool changing) {
        const uint32_t mask = PadShiftMask(family);
        if (!(raw & mask)) latched = false;
        const bool complete = (raw & mask) == mask;
        const bool first = complete && !latched;
        if (complete) latched = true;
        const bool accept = enabled && !changing;
        // A chord already held on reconnect or focus return is not a press.
        const bool fire = first && accept && live(now);
        if (!accept) press.store(0);

        // Do not let the last held bumper, a jump or an attack from the
        // Scout become a Titan move. Each action returns on its own release.
        held &= raw;
        if (changing || !enabled || first) held |= raw & ~(PB_BACK | PB_START);
        if (latched) held |= raw & mask;
        sample.store(enabled ? (uint64_t(now) << 32) | kConnected | (raw & ~held) : 0);
        if (fire) press.store(uint64_t(now) + 1);
        return latched && enabled ? mask : 0u;
    }

    bool live(uint32_t now) const { return live(sample.load(), now); }
    uint32_t buttons(uint32_t now) const {
        const uint64_t value = sample.load();
        return live(value, now) ? uint32_t(value) & kButtons : 0u;
    }

    bool consume(uint32_t now, bool enabled) {
        const uint64_t event = press.exchange(0);
        return event && enabled && now - uint32_t(event - 1) < kPressMs && live(now);
    }
};
