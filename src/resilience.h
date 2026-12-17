#pragma once
#include <cstdint>

// All durations use active gameplay milliseconds. Pressure uses percent of the unarmored
// health gauge, so changing Toughness changes survivability independently of stagger.
namespace Resilience {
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
