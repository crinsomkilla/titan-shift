#pragma once
#include <cstdint>

// All durations use active gameplay milliseconds. Pressure uses percent of the unarmored
// health gauge, so changing Toughness changes survivability independently of stagger.
namespace Resilience {
// Group 101 can also be used by a shifter missing its own animations.
// 696 is the Young Colossus. Scripted gauges and configured exceptions belong
// to the game's AI even when the actor has an ordinary Titan's motion group.
inline bool OrdinaryTitan(uint16_t type, uint16_t group, bool scriptedGauge, bool listed) {
    return type >= 400 && type < 700 && type != 696 && group == 101 && !scriptedGauge && !listed;
}

struct Pursuit {
    enum class Focus { Idle, Form, Other };
    enum class Action { None, Request, Release };

    float homeX, homeZ;
    uint32_t asked;
    bool tried, anchored, assigned;

    // Anchor only an accepted request. Keep that first position through a
    // stagger or lost target so repeated requests cannot move the leash.
    void confirm(bool accepted, const float* enemy) {
        assigned = accepted;
        if (accepted && !anchored) {
            anchored = true;
            homeX = enemy[0];
            homeZ = enemy[2];
        }
    }

    // Coordinates and the configured radius are in cm. A null player ends
    // assisted pursuit, including when the player has already changed back.
    Action update(uint32_t now, Focus focus, float radius, const float* enemy, const float* player) {
        if (focus != Focus::Form) assigned = false;
        if (!assigned && focus != Focus::Idle) return Action::None;
        const float reach = assigned ? radius * 1.5f : radius;
        const float height = assigned ? 3750.f : 2500.f;
        bool close = player && radius > 0.f;
        if (close) {
            const float dx = player[0] - enemy[0], dz = player[2] - enemy[2];
            const float dy = player[1] - enemy[1];
            close = dx*dx + dz*dz <= reach*reach && dy > -height && dy < height;
            if (anchored) {
                const float px = player[0] - homeX, pz = player[2] - homeZ;
                const float ex = enemy[0] - homeX, ez = enemy[2] - homeZ;
                close = close && px*px + pz*pz <= reach*reach && ex*ex + ez*ez <= radius*radius;
            }
        }
        if (assigned) {
            if (close) return Action::None;
            assigned = false;
            asked = now;
            return Action::Release;
        }
        if (!close || (tried && now - asked < 1500u)) return Action::None;
        tried = true;
        asked = now;
        return Action::Request;
    }
};

struct Rules {
    int staggerPercent = 15;
    int armoredStaggerMultiplier = 3;
    int armoredDamagePercent = 50;
    int colossalDamagePercent = 5;
    int colossalHeavyPercent = 35;
    int colossalAttackers = 3;
    int colossalGroupSeconds = 4;
    int colossalHitPercent = 3;
};

// The game reports a single gauge loss for all hits since the last update.
// Count each attacking controller once and divide that loss between them.
struct Contacts {
    struct Source { uintptr_t id; float power; };
    Source sources[32];
    int count;

    void add(uintptr_t id, float power) {
        if (!id || count >= 32) return;
        for (int i = 0; i < count; ++i) if (sources[i].id == id) return;
        sources[count++] = { id, power };
    }
};

struct Result {
    float damage;               // before general Toughness / Berserk adjustments
    bool stagger;
};

struct State {
    struct Attacker { uintptr_t id; uint32_t at; };
    Attacker recent[8];
    float pressure;
    uint32_t lastHit, brokenAt;
    bool broken;

    bool stunned(uint32_t now, bool colossal) const {
        return broken && now - brokenAt < (colossal ? 1500u : 650u);
    }
    bool recovering(uint32_t now) const { return broken && now - brokenAt < 3000u; }

    int remember(uintptr_t id, uint32_t now, uint32_t span) {
        int n = 0;
        Attacker* freeSlot = nullptr;
        bool found = false;
        for (Attacker& a : recent) {
            if (!a.id || now - a.at >= span) { freeSlot = &a; continue; }
            ++n;
            if (a.id == id) { a.at = now; found = true; }
        }
        if (!found && freeSlot) { *freeSlot = { id, now }; ++n; }
        return n;
    }

    Result hit(const Rules& rules, uint32_t now, int baseType, float loss, float maxHp, const Contacts& hits) {
        if (!(loss > 0.f && maxHp > 0.f)) return { 0.f, false };
        const bool colossal = baseType == 700, armored = baseType == 710;
        const bool grace = recovering(now);
        const float share = loss / (hits.count ? hits.count : 1);
        float damage = hits.count ? 0.f : loss;
        // With no matching contact, a large gauge loss can still break stance.
        // Unknown sources never count as distinct members of a crowd.
        bool overwhelmed = colossal && !grace && !hits.count &&
                          loss * 100.f >= maxHp * rules.colossalHeavyPercent;
        for (int i = 0; i < hits.count; ++i) {
            const Contacts::Source& source = hits.sources[i];
            const float d = share * source.power;
            damage += d;
            if (!colossal || grace) continue;
            // Use individual shares, not a crowd's combined damage, to test for one heavy blow.
            if (d * 100.f >= maxHp * rules.colossalHeavyPercent) overwhelmed = true;
            if (d * 100.f >= maxHp * rules.colossalHitPercent &&
                remember(source.id, now, rules.colossalGroupSeconds * 1000u) >= rules.colossalAttackers)
                overwhelmed = true;
        }
        if (colossal) {
            if (!overwhelmed && !grace) damage *= rules.colossalDamagePercent * 0.01f;
        } else {
            const float limit = (float)rules.staggerPercent * (armored ? rules.armoredStaggerMultiplier : 1);
            if (!grace && damage > 0.f) {
                // Retain pressure for two seconds, then lose half a full meter per second.
                const uint32_t gap = now - lastHit;
                if (gap > 2000u) pressure -= limit * (gap - 2000u) / 2000.f;
                if (pressure < 0.f) pressure = 0.f;
                pressure += damage * 100.f / maxHp;
                lastHit = now;
                overwhelmed = pressure >= limit;
            }
            if (armored) damage *= rules.armoredDamagePercent * 0.01f;
        }
        if (overwhelmed) {
            pressure = 0.f;
            for (Attacker& a : recent) a = {};
            broken = true;
            brokenAt = now;
        }
        return { damage, overwhelmed };
    }
};
}
