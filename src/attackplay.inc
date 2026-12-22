// The driven form requests a move, waits for its actual clip and resolves active frames.
static float WindPace(int type, int kind, float w0, float w1,
                      bool whole = false) { // speed that brings the blow down after a fixed time
    const float at = w0 + (w1 - w0) * 0.35f;
    const bool col = BaseOf(type) == 700;
    if (kind == 4) return 1.0f;
    if (kind == 5) return 2.4f;
    if (type == 780) {
        const float want = kind == 1 ? 0.42f : kind == 2 ? 0.75f : 0.95f, k = at / want;
        return k < 1.f ? 1.f : k > 2.1f ? 2.1f : k;
    }
    const float want = col         ? (kind == 1 ? 3.0f : 4.0f)
                       : kind == 1 ? 0.60f
                       : kind == 2 ? 0.95f
                                   : 1.30f,
                k = at / want,
                top = col     ? 2.6f
                      : whole ? (std::max)(1.35f, (std::min)(2.2f, at / 2.6f))
                      : kind == 1
                          ? 1.45f
                          : 1.35f; // whole: a state that cannot begin late (the throw after a pick-up)
    return k < 1.f ? 1.f : k > top ? top : k;
}
static const FormAtk* AtkOf(int type) {
    return FormMoves(BaseOf(type), (int)g_wpn);
}
static void MoveNotice(LONG message) {
    const DWORD now = CombatNow();
    const LONG previous = g_combatNotice;
    if ((previous == 13 || previous == 15 || previous >= 17) && (LONG)(g_noticeUntil - now) > 0) return;
    g_noticeUntil = now + 1100;
    InterlockedExchange(&g_combatNotice, message);
}
static int TakeMove(const FormAtk* f) {
    const int row = g_moveInput.take(f);
    if (!row) MoveNotice(-2);
    return row;
}

struct WinPatch {
    float* w;
    float a, b;
};
static std::vector<WinPatch> g_barPatch; // also in g_gravPatch, which puts everything back at the end
static void BarsOn(bool on) {
    for (const WinPatch& p : g_barPatch) __try {
            p.w[0] = on ? p.a : 1e9f;
            p.w[1] = on ? p.b : 1e9f;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
}
static volatile LONG g_barsOn = 0;
static void TraceAttackEnd() {
    if (g_run.on && g_run.hit && g_run.kind < 4 && !g_run.none && !g_run.total) MoveNotice(-1);
    if (g_traceCombat && g_run.on)
        CombatLog("move: action=%u end, move=%u state=%u sampled=%d moving=%d assisted=%d hits or "
                  "launches=%d closest=%s gapCm=%.0f neckCm=%.0f",
                  g_attackId, g_run.id, g_run.seen, (int)g_run.sampled, (int)g_run.moved, (int)g_run.assisted,
                  g_run.total, g_miss.gap < 0.f ? "none" : kCombatText[1 + g_miss.nearest], g_miss.gap,
                  g_miss.neck);
}
static bool AttackStart(uint8_t* slot0, uint8_t* me, int kind) { // kind: 1.. = row of the move table
    const int type = BaseOf((int)*(uint16_t*)(me + 0x44));
    const FormAtk* f = NativeGroup(type) != 101 ? AtkOf(type) : nullptr;
    uint32_t id = (uint32_t)g_atkForce;
    const int row = kind - 1;
    kind = 1;
    const bool first = row < 0 && g_roarAsk;
    if (first) {
        id = (uint32_t)InterlockedExchange(&g_roarAsk, 0);
        kind = 4;
    }
    const AtkMove* binding = f && row >= 0 && row < kMoves && f->m[row].ids[0] ? &f->m[row] : nullptr;
    uint64_t t = 0;
    if (binding) {
        kind = binding->kind;
        if (!id)
            t = g_combos[row].choose(*f, row, GetTickCount(), id,
                                     [&](uint32_t candidate) { return FindTransitionTo(slot0, candidate); });
    }
    if (!id) {
        if (f || first) return false;
        id = 2010125;
    }
    if (!binding || g_atkForce) t = FindTransitionTo(slot0, id);
    if (!t) {
        if (binding) MoveNotice(-2);
        CombatLog("attack: no way into state %u from here", id);
        return false;
    }
    float w0 = 0.45f, w1 = 0.9f;
    const HitInfo* hi = nullptr;
    uint8_t* destination = nullptr;
    __try {
        destination = *(uint8_t**)(t + 0xd8);
        if (destination) hi = HitOf(type, *(int*)(destination + 4), id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        destination = nullptr;
    }
    if (!destination) {
        if (binding) MoveNotice(-2);
        return false;
    }
    bool none = false, timed = false;
    if (hi) {
        w0 = hi->w0;
        w1 = hi->w1;
        none = w0 < 0.f;
    } else {
        timed = NodeWindow(destination, &w0, &w1);
        if (!timed) none = f && kind < 4;
    }
    if (none) {
        w0 = 1.5f;
        w1 = 1.6f;
    }
    float r0 = 0.f, r1 = 0.f;
    const bool roar = kind == 4 && NodeRoar(destination, &r0, &r1);
    if (roar) {
        w0 = r0;
        w1 = r1;
        none = false;
        if (type != 780 && r0 > 1.45f) g_askStart = r0 - 1.35f;
    } // he breathes in for a good second, no longer (the War Hammer Titan makes her weapon first)
    if (w0 > (BaseOf(type) == 700 ? 40.f : 12.f)) {
        timed = false;
        w0 = 0.6f;
        w1 = 1.2f;
    }
    if (kind == 5)
        g_askStart = w0 - 2.35f; // a weapon forms: from the first spark on
    else if (
        BaseOf(type) != 700 && !g_atkForce && kind != 4 &&
        !none) { // very long wind-ups (the War Hammer's special strikes 5.8 s into its clip): begin late enough that the blow lands in time
        const bool wh = type == 780;
        const float at = w0 + (w1 - w0) * 0.35f,
                    want = wh          ? (kind == 1   ? 0.55f
                                          : kind == 2 ? 0.90f
                                                      : 1.25f)
                           : kind == 1 ? 1.0f
                           : kind == 2 ? 1.6f
                                       : 2.6f,
                    full = at - want * (wh ? 2.1f : 1.35f),
                    late = hi && hi->make > 0.f && g_wpn != hi->wpn ? (std::min)(full, hi->make) : full;
        if (late > 0.15f) g_askStart = late;
    }
    if (first) {
        BarsOn(true);
        g_barsOn = 1;
    } else if (g_barsOn) {
        g_barsOn = 0;
        BarsOn(false);
    }
    AskT(slot0, t);
    TraceAttackEnd();
    g_miss = {};
    g_realWindows = timed && !roar ? g_nodeWindows : Combat::Windows{};
    if (!++g_attackId) ++g_attackId;
    g_run = {};
    g_run.on = true;
    g_run.id = id;
    g_run.start = GetTickCount();
    g_run.w0 = w0;
    g_run.w1 = w1;
    g_run.kind = kind;
    g_run.lastClip = -1.f;
    g_run.none = none;
    g_run.open = !hi && !none && !roar && g_winOpen;
    g_run.roar = roar;
    g_runOn = 1;
    InterlockedIncrement(&g_blowId);
    g_pace = none ? 1.6f : roar && type == 780 ? 1.7f : WindPace(type, kind, w0, w1);
    g_moveHot = HighlightKey(f, row);
    g_run.berserk = binding && IsBerserk(type, binding->vk);
    g_glide[0] = g_vel[0];
    g_glide[1] = g_vel[1];
    g_glideT = 0.f;
    g_atkActive = 1;
    g_atkSavedTeam = -1; // he is the Titans' enemy all the time (DriveOn)
    const bool shot = hi && (hi->mode == 1 || hi->mode >= 3),
               aim = ChooseHeading(me,
                                   kind >= 4 || (hi && hi->mode == 2) ? 0.f
                                   : shot                             ? 25000.f
                                                                      : (hi  ? hi->reach
                                                                         : f ? f->reach
                                                                             : 1500.f) *
                                                                            1.5f,
                                   shot);
    g_lunge = kind >= 4 || none || (hi && hi->mode)
                  ? 0.f
                  : (f ? f->reach : 1500.f) * (g_camRun || g_speedNow > 1500.f ? 0.85f : 0.50f);
    if (g_traceCombat && binding)
        CombatLog("move: action=%u form=%d set=%d key=%s pad=%s label=%s move=%u kind=%d", g_attackId, type,
                  f->type, binding->key, PadName(PadOf(binding->vk), 1), binding->name, id, kind);
    CombatLog(none ? "attack: %s, state %u, the blow follows later (%.1f, %.1f), speed %.2f%s"
                   : "attack: %s, state %u, hit window %.2f - %.2f s, speed %.2f%s",
              row >= 0 && row < kMoves && f && f->m[row].ids[0] && !g_atkForce ? f->m[row].name
              : roar                                                           ? "Roar"
                                                                               : "test",
              id, w0, w1, g_pace, aim ? ", aimed at a Titan" : "");
    return true;
}
static bool g_locoBreak = false; // the recovery after a blow may be cut short by walking off
static int g_redoN = 0;
static volatile DWORD g_redoT =
    0; // a weapon change that a fall broke off (the old weapon is dissolved, the new one not made yet) begins again as soon as he stands; at most twice (NOTES 57)
static void AttackEnd(uint8_t* me) {
    TraceAttackEnd();
    if (g_barsOn) {
        g_barsOn = 0;
        BarsOn(false);
    }
    if (g_run.on && g_run.kind == 5) {
        if (g_run.hit)
            g_redoN = 0;
        else if (g_run.seen && g_redoN < 2) {
            g_redoN++;
            g_redoT = GetTickCount() + 2500;
        }
    }
    g_run.on = false;
    g_runOn = 0;
    g_pace = 1.f;
    g_headDone = true;
    g_moveHot = -1;
    if (g_atkActive) { // the Scout always stands on the same side as his Titan: the blows of the form really hurt everything on the other side
        g_atkActive = 0;
        ClearTarget(me);
        if (g_atkSavedTeam >= 0) {
            SetTeam(me, g_atkSavedTeam);
            if (g_playerChar) SetTeam(g_playerChar, g_atkSavedTeam);
        }
        g_atkSavedTeam = -1;
    }
}
// Once per frame for the driven Titan. Returns true while a blow is being played (the stick is ignored then).
static bool AttackFrame(uint8_t* slot0, uint8_t* me, float dt, bool moveHeld, bool staggered) {
    FlyTick(me);
    const bool focus = GameHasFocus(), kl = g_scrAttack != 0;
    const FormAtk* moves = AtkOf((int)*(uint16_t*)(me + 0x44));
    bool keyboard = false;
    g_moveInput.frame(
        moves, focus, PadDown(), (uint32_t)g_padGeneration,
        [](int vk) { return (GetAsyncKeyState(LayoutVk(vk)) & 0x8000) != 0; }, keyboard);
    if (keyboard) g_padUi = 0;
    if (staggered) {
        if (g_run.on) AttackEnd(me);
        g_moveInput.clear();
        return false;
    }
    const LONG sk = InterlockedExchange(&g_scrKey, 0);
    if (sk > 0)
        g_moveInput.script((int)sk);
    else if (sk < 0) {
        if (!moves) g_moveInput.script(1);
        for (int i = 0; moves && i < kMoves && moves->m[i].vk; ++i)
            if (moves->m[i].kind == -sk) {
                g_moveInput.script(i + 1);
                break;
            }
    }
    if (g_jumping) {
        if (g_run.on) AttackEnd(me);
        return false;
    } // a blow asked for in the air follows the landing
    if (!g_run.on) {
        if (g_roarAsk) return AttackStart(slot0, me, 0);
        if (g_redoT && !g_moveInput.ready()) {
            uint8_t* n0 = *(uint8_t**)slot0;
            const int c0 = n0 ? *(int*)(n0 + 4) : 5050;
            if ((int)(GetTickCount() - g_redoT) > 0)
                g_redoT = 0;
            else if (c0 != 5050 && !((c0 == 5055 || c0 == 5065) && ClipT(slot0) < 0.3f)) {
                g_redoT = 0;
                if (const FormAtk* f = AtkOf((int)*(uint16_t*)(me + 0x44)))
                    for (int i = 0; i < kMoves && f->m[i].vk; i++)
                        if (f->m[i].kind == 5) {
                            g_moveInput.script(i + 1);
                            CombatLog("weapon: the change was broken off, he does it again");
                            break;
                        }
            }
        } else if (g_moveInput.ready())
            g_redoT = 0;
        if (!g_moveInput.ready()) {
            if (kl)
                g_moveInput.script(1);
            else
                return false;
        }
        const int k = TakeMove(moves);
        return k && AttackStart(slot0, me, k);
    }
    uint32_t cur = 0;
    int clip = 0;
    uint8_t* nd = nullptr;
    __try {
        nd = *(uint8_t**)slot0;
        if (nd) {
            cur = *(uint32_t*)nd;
            clip = *(int*)(nd + 4);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        nd = nullptr;
    }
    const bool pending = g_openW != nullptr;
    const int type = BaseOf((int)*(uint16_t*)(me + 0x44));
    const FormAtk* ff = AtkOf(type);
    const float all = (GetTickCount() - g_run.start) / 1000.f;
    bool land = false;
    const bool rest = clip >= 5000 && clip < 6000;
    if (!g_run.seen && (g_run.rejected || !nd || !cur || (cur != g_run.id && rest))) {
        if (!g_run.rejected && all <= 0.7f) return true;
        MoveNotice(-2);
        CombatLog("attack: state %u was not taken (still in %u)", g_run.id, cur);
        AttackEnd(me);
        return false;
    }
    if (nd && cur && !pending && cur != g_run.seen) {
        if (g_run.berserk && cur == g_run.id) {
            g_run.berserk = false;
            BerserkStart();
        }
        // The previous state's unfinished wind-up cannot land in a new clip.
        if (cur != g_run.id) g_realWindows = {};
        const HitInfo* hf = cur != g_run.id && !rest ? HitOf(type, clip, cur) : nullptr;
        if (hf && (uint32_t)hf->clip == cur) { // the state the pick-up leads into: the throw itself
            g_run.none = hf->w0 < 0.f;
            g_run.open = false;
            g_run.w0 = g_run.none ? 1.5f : hf->w0;
            g_run.w1 = g_run.none ? 1.6f : hf->w1;
            g_run.hit = false;
            g_run.stop = 0.f;
            g_run.froze = false;
            InterlockedIncrement(&g_blowId);
            g_pace = g_run.none ? 1.6f : WindPace(type, g_run.kind, g_run.w0, g_run.w1, true);
            if (hf->mode) {
                ChooseHeading(me, hf->mode == 2 ? 0.f : hf->reach, hf->mode != 2);
                g_lunge = 0.f;
            }
            CombatLog("attack: goes on in state %u, hit window %.2f - %.2f s, speed %.2f", cur, g_run.w0,
                      g_run.w1, g_pace);
        } else if (
            cur != g_run.id && !rest &&
            !hf) { // a follow-up state: with a hit window of its own it lands its own blow (some blows start in an empty state that leads on at once)
            float w0, w1;
            const float gone = (std::max)(0.f, g_run.lastClip);
            if (NodeWindow(nd, &w0, &w1) && w0 < (BaseOf(type) == 700 ? 40.f : 12.f)) {
                g_realWindows = g_nodeWindows;
                const bool combo = g_run.hit;
                g_run.w0 = w0;
                g_run.w1 = w1;
                g_run.hit = false;
                g_run.none = false;
                g_run.open = g_winOpen;
                g_run.stop = 0.f;
                InterlockedIncrement(&g_blowId);
                g_pace = WindPace(type, g_run.kind, w0, w1, true);
                if (combo) {
                    ChooseHeading(me, (ff ? ff->reach : 1500.f) * 1.5f);
                    g_lunge = (ff ? ff->reach : 1500.f) * 0.45f;
                }
            } else if (!g_run.none) {
                g_run.w0 = (std::max)(0.05f, g_run.w0 - gone);
                g_run.w1 = (std::max)(0.05f, g_run.w1 - gone);
                if (g_run.hit) g_run.w1 = 0.f;
            }
        }
        if (g_traceCombat && !rest)
            CombatLog("move: action=%u state=%u clip=%d window=%.2f-%.2f spans=%u", g_attackId, cur, clip,
                      g_run.w0, g_run.w1, g_realWindows.incomplete ? 0u : g_realWindows.count);
        g_run.seen = cur;
        g_run.virt = 0.f;
        g_run.lastClip = -1.f;
        g_run.still = 0.f;
    }
    if (!g_run.hit) AimFrame(me, dt);
    const float previousClip = g_run.lastClip;
    float t = 0.f;
    // Fall back to elapsed animation time when the clip clock stalls.
    if (g_run.seen) {
        const float ct = ClipT(slot0);
        g_run.virt += dt * g_pace * BerserkSpeed();
        g_run.still = ct == g_run.lastClip ? g_run.still + dt : 0.f;
        g_run.lastClip = ct;
        t = g_run.still > 0.35f ? (std::max)(ct, g_run.virt) : ct;
    }
    if (g_run.stop > 0.f) {
        g_run.stop -= dt;
        if (g_run.stop <= 0.f)
            g_pace = !g_run.hit            ? WindPace(type, g_run.kind, g_run.w0, g_run.w1)
                     : BaseOf(type) == 700 ? 2.2f
                                           : 1.3f;
    } // end of the short freeze on impact: recover briskly
    const bool out =
        rest && g_run.seen &&
        all > 0.25f; // back in a standing / walking state: the blow is over (or was knocked out of him)
    const bool liveClip = !out && nd && !pending && g_run.seen && g_run.seen == cur && !rest;
    if (liveClip && !g_run.hit && !g_run.none && t >= g_run.w0 + (g_run.w1 - g_run.w0) * 0.35f) {
        g_run.hit = true;
        land = true;
    }
    // the new weapon is there: now, not earlier, the flags of the old ones go (while the game dissolves their models it still looks at them), and the new one counts at once instead of at the end of the clip
    if (liveClip && !g_run.hid && type == 780)
        if (const HitInfo* hd = HitOf(type, clip, cur))
            if (hd->drop) {
                g_run.hid = true;
                WpnHide(*(uint8_t**)(me + 0xb00), hd->drop & ~(hd->wpn ? 1 << (hd->wpn - 1) : 0));
            }
    if (liveClip && !g_run.dropped && type == 780)
        if (const HitInfo* hd = HitOf(type, clip, cur))
            if (hd->drop && t >= (hd->make > 0.f ? hd->make + 1.30f : hd->w1 + 0.05f)) {
                g_run.dropped = true;
                WpnDrop(me, hd->drop, hd->wpn);
            }
    {
        const HitInfo* hi = HitOf(type, clip, cur);
        const int mode = hi ? hi->mode : 0;
        const float reach = (hi ? hi->reach : ff ? ff->reach : 1500.f) * BerserkReach() * g_atkReach;
        const bool blow = liveClip && g_strikeOn && g_run.kind < 4 && !g_run.none;
        const bool active =
            blow && Combat::ProbeAt((Combat::Source)mode, previousClip, t, g_run.w0, g_run.w1,
                                    g_run.open && (Combat::RamMove(g_run.id) || Combat::BiteMove(g_run.id) ||
                                                   Combat::MoveFor(g_run.id) == Combat::Grapple),
                                    land);
        const int n = active ? StrikeAround(me, reach, mode, g_head, land, t) : 0;
        g_run.total += n;
        if (n && !g_run.froze && mode != 3 && mode != 4) {
            g_run.froze = true;
            g_run.stop = g_run.kind == 1 ? 0.06f : 0.10f;
            g_pace = 0.06f;
            Shake(FormH() * (g_run.kind == 1 ? 0.010f : 0.018f));
        }
        if (land) {
            if (!g_run.total && blow && g_run.near_ < 6000.f)
                CombatLog("attack: blow lands %.2f s after the button (0 hit; the nearest Titan is %.1f m "
                          "away, %.0f degrees off)",
                          all, g_run.near_ / 100.f,
                          acosf((std::max)(-1.f, (std::min)(1.f, g_run.side))) * 57.3f);
            else
                CombatLog("attack: blow lands %.2f s after the button (%d hit)", all, g_run.total);
            if (!g_run.froze) {
                g_pace = g_run.kind == 4 ? 1.15f : BaseOf(type) == 700 ? 2.2f : 1.3f;
                Shake(FormH() * (g_run.kind == 1 || g_run.kind == 5 ? 0.002f
                                 : g_run.kind == 4                  ? 0.012f
                                                                    : 0.005f));
            }
        }
    }
    if (g_run.roar && g_run.seen && !out) {
        if (t >= g_run.w0 && t < g_run.w1) Shake(FormH() * 0.007f);
        if (t >= g_run.w0 - 0.15f) g_pace = 1.f;
    }
    const bool done =
        g_run.hit && (g_run.kind != 4 || g_run.roar) && g_run.stop <= 0.f &&
        t > g_run.w1 + 0.10f; // from here on the next blow, a step or a jump may cut the recovery short
    if (g_moveInput.ready() && (out || done)) {
        // The weapon can change during this very update.
        const int k = TakeMove(AtkOf(type));
        if (k && AttackStart(slot0, me, k)) return true;
    }
    if (out || (!g_run.none && t > g_run.w1 + 6.f) || all > 25.f) {
        AttackEnd(me);
        g_locoBreak = false;
        return false;
    }
    if (!done) return true;
    g_locoBreak = moveHeld;
    return false;
}
