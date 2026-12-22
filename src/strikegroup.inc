// One shared resolver for melee, aimed shots, radial attacks, hail and throws.
// A sweep can span several frames but each enemy takes it only once.
static int StrikeAround(uint8_t* me, float reach, int mode, const float* head, bool land, float clipTime) {
    if (!(reach > 0.f) || mode < 0 || mode > 4) return 0;
    int n = 0;
    __try {
        CombatBlow attack = {};
        attack.id = (uint32_t)g_blowId;
        attack.source = (Combat::Source)mode;
        attack.move = Combat::MoveFor(g_run.id);
        attack.kind = g_run.kind;
        attack.form = BaseOf(CharType(me));
        attack.action = g_attackId;
        attack.moveId = g_run.id;
        attack.berserk = Berserk();
        attack.origin = CombatPosition(me);
        attack.heading = {head[0], 0.f, head[1]};
        attack.reach = reach;
        if (mode == Combat::Melee) {
            attack.path = SwingPath(me, g_run.id, clipTime);
            if (attack.form == 780) attack.path.extension = Combat::WeaponExtension(g_run.id, (int)g_wpn);
            g_run.sampled |= attack.path.observed;
            g_run.moved |= attack.path.moving();
            float f[2];
            if (Facing(me, f)) attack.heading = {f[0], 0.f, f[1]};
        }
        uint8_t* pool = *(uint8_t**)(me + 0xae0);
        if (!pool) return 0;
        CombatTarget first = {};
        float firstD = 1e9f;
        g_run.near_ = 1e9f;
        for (int li = 0; li < 2; ++li) {
            uint8_t* list = *(uint8_t**)(pool + 8 * li);
            if (!list) continue;
            const uint64_t count = *(uint64_t*)(list + 0xaf0);
            if (count > 350) continue;
            for (uint64_t i = 0; i < count; ++i) {
                uint8_t* ch = *(uint8_t**)(list + 8 * i);
                CombatTarget t;
                if (ch == me || !EnemyTarget(ch, t)) continue;
                const Combat::Point delta = CombatPosition(ch) - attack.origin;
                const float d = sqrtf(delta.x * delta.x + delta.z * delta.z);
                const float cosine = d > 1.f ? Combat::Dot(delta, attack.heading) / d : 1.f;
                if (d < g_run.near_) {
                    g_run.near_ = d;
                    g_run.side = cosine;
                }
                if (mode == Combat::Area) {
                    if (d <= reach && fabsf(delta.y) < 4000.f && CombatHit(t, attack)) ++n;
                } else if (mode == Combat::Melee) {
                    if (!(d <= reach && fabsf(delta.y) < 2500.f)) continue;
                    if (attack.path.observed || attack.path.moving()) {
                        // Allow a real sideways sweep. Reject a hand drifting
                        // behind the shifter during wind-up or recovery.
                        if (cosine >= -0.10f && CombatHit(t, attack, false)) ++n;
                    } else {
                        const float score =
                            Combat::AssistScore(attack.path, land, delta, attack.heading, reach);
                        if (score >= 0.f && score < firstD) {
                            first = t;
                            firstD = score;
                        }
                    }
                } else if (InFlightPath(attack, delta)) {
                    if (mode == Combat::Volley) {
                        if (FlyAdd(t, attack, d)) ++n;
                    } else if (d < firstD) {
                        first = t;
                        firstD = d;
                    }
                }
            }
        }
        if (first.ch && (mode == Combat::Throw ? FlyAdd(first, attack, firstD) : CombatHit(first, attack))) {
            ++n;
            if (mode == Combat::Melee) g_run.assisted = true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return n;
}
