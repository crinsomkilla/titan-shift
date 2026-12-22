# Titan Shift Combat v2.2 for Windows PC

For single-player A.O.T. 3 on Windows with an Xbox controller or keyboard. Combat v2.2 has passed standalone tests and Windows x64 cross-compilation. **Real animations, startup stability and loading times still need verification in game.**

**Upgrading from v2.1?** Your existing settings still work. Keep `[Loading]` on `Mode=2` if you already enabled it. The new [F5 comparison](#test-mission-and-fast-travel-loading) runs in that mode.

## Update your working copy

1. Close the game. Back up your save, the working Titan Shift `dinput8.dll` and the `TitanShift` folder somewhere outside the game folder.
2. Extract the [player source ZIP](https://github.com/crinsomkilla/titan-shift/archive/refs/heads/combat-overhaul.zip) into a **new empty folder**. Do not merge it with an older download. Keep any flagged files quarantined.
3. In Visual Studio Community, open `TitanShift.vcxproj` with **File → Open → Project/Solution**. Select **Release** and **x64**, then press **Ctrl+Shift+B**. The [build instructions](README.md#build-on-windows) include a one-command terminal option.
4. After a successful build, copy `release\dinput8.dll` from the extracted folder beside `AOT3.exe`, replacing only your previous Titan Shift DLL. Keep your existing `TitanShift\pace.bin` and settings. For a first install, create `TitanShift` there and copy the included `pace.bin` into it. If you use a mod loader with `TitanShift.asi`, keep your loader and replace only that plugin. Use one copy of Titan Shift.
5. Check the DLL's **Properties → Details** for `Combat v2.2` or file version `1.1.4.4`. The first launch adds new settings to `TitanShift\TitanShift.ini`. If the game directory is read-only, check `%LOCALAPPDATA%\TitanShift`.

To roll back, close the game and restore the previous DLL and settings together.

## Try a moving shift

| Action | Xbox controller on PC | Keyboard default |
| --- | --- | --- |
| Shift or return to Scout | Click LS and RS and hold LB and RB together | F10 |
| Previous or next form as a Scout | Hold LS and press D-pad left or right | Shift + F11 or F11 |
| First two attacks | X or Y | Left or right mouse button |

All four buttons must overlap. LS and RS alone still work for the game. Release all four before the next shift. A jump or attack held through the change needs a fresh press.

Start on clear ground, then try a jump, a sprint and an ODM swing over an open street. The moving version skips the bite, camera sequence and arrival roar. The mod checks for ground directly under your latest position when creating the Titan. It waits briefly over drops deeper than about 60 m and can correct the new body's position once while it streams in. A floor check cannot guarantee enough room for a Titan between buildings.

If the form is still loading, **SHIFT QUEUED** lasts up to eight seconds. Keep moving or press the combination again to cancel. Switching forms, disconnecting the controller, losing focus or leaving the area cancels a queued controller shift. A cold load can take longer. Press again when the form is ready. A missing model, unsafe placement or failed initial transfer should leave you human without using a charge.

## Read the move list

The names describe how the mod scores the move. The game's animation can vary by form, weapon or follow-up. The highlighted row belongs to the button you actually pressed. When a weapon changes, the old highlight clears. A queued press uses the same button on the new list if available.

| Panel or button | What to expect |
| --- | --- |
| **Tap again** | Press and release once for each swing. A quick second press can queue the next clip. |
| **LT + button** | Hold LT first, then press the other button. Release and press that button again for another move. Switching LT alone does nothing. |
| **Legs** | Targets lower limbs. Attack's B uses a low hit. Female's LB and RB target the legs. |
| **Stagger** | Extra pressure toward an opening. Armored's RT uses body contact. Jaw's grabs add pressure without guaranteeing a hold animation. |
| **Area** | Multiple opponents within the effect can take damage. Beast's B is also a radial stagger attack. |
| **Roar (no hit)** | A display move. Attack's D-pad right is the separate Berserk buff. |
| **Aimed** | Narrow forward shot. A volley deliberately spreads. Horizontal aim alone cannot establish a head or nape hit. |
| **Equip** | War Hammer changes weapons. D-pad up cycles through hammer, sword and crossbow. |
| **No contact** | The completed attack registered no hit or projectile launch. |
| **Move unavailable** | The requested action was unavailable in the current state or weapon set. |

### Check a hitbox

1. Try Attack's X facing a single opponent. Repeat with the opponent just to one side, then try a pair of opponents. A measured swing can hit both only if its path intersects both.
2. Try **LT + X** as Armored. Keep X down while releasing LT. There should be no follow-up X strike until you press X again.
3. If a move looks wrong, set `TraceHits=1` under `[Combat]` with the game closed. Restart, reproduce it once and turn tracing back off. The `move:` lines show the label, Xbox binding, action number, state and clip. Match the same action number in the `combat:` lines.
4. In a short clip, show the move list, character and enemy. Include the form, weapon, button and the visible point of impact. The log alone cannot tell us what the animation looked like.

A `gapCm` of zero means the measured path touched a body volume. A positive value estimates how far the closest sampled strike fell short. `neckCm` measures distance to the estimated nape centre. A negative value means the corresponding measurement was unavailable. The action summary covers all candidates in that action. Use the individual contact lines for a particular enemy.

## Fight for the nape

1. In Attack form, try two Y heavy strikes against one ordinary 15 m Titan. Each base hit gives 55 points toward the default 100 stagger threshold. X punches give 34. The panel shows **STAGGER** until the opening.
2. When **Nape open** appears, circle behind the Titan. The **ANGLE** cue changes from **Circle behind** to **Face its back** to **Rear lined up** as you move. It reports the angle to the opponent whose opening is shown. You still need the right distance and strike height.
3. Use a new attack within four seconds. The moving hand, high kick or bite has to pass through a small region at the back of the neck during the strike. Against a short Titan, try **D-pad up** for Attack's Ground breaker or **LB** for Armored's Ground punch. Descending punches and stomps can catch the nape on the way down.
4. For comparison, hit the chest or an arm during the opening. The panel should show that part and the remaining time. A stun, low HP, a front hit, a grab, a projectile or a blast alone cannot trigger the mod's finish. One combo cannot open and finish a defended nape on the same press.

Small ordinary and abnormal Titans can fall to one true rear nape hit. The default 120° rear arc extends 60° either side of straight behind. At 15 m and above, or for a configured special defense, you must first open the nape. Known enemy shifters and configured bosses require two nape hits in separate openings. The game can protect story objectives and run its own deaths, allied damage and flinches.

### Why forms feel different

The floating number is the move's impact power, including on a finish. These base values apply before bonuses and boss resistance. X and Y can have move-specific bonuses.

| Move set | Light | Heavy | Special | Example |
| --- | ---: | ---: | ---: | --- |
| Attack | 34 | 55 | 65 | Hardened fist deals 84. Berserk increases power by 25%. |
| Armored | 42 | 67 | 82 | A charge adds 44 stagger. A grapple adds pressure. |
| Female | 29 | 51 | 62 | A low sweep deals 72 and builds 104 stagger. |
| Beast | 32 | 59 | 70 | A thrown rock deals 86. Boulder strike deals 106. |
| Ymir | 25 | 43 | 60 | Claws gain 19 on limbs. Leaping bite adds 36. |
| Jaw | 27 | 47 | 71 | Limb hits gain 25. Bites add 38. |
| Cart | 19 | 35 | 46 | Gun burst deals 45 and cannon shots deal 69. |
| War Hammer | 46 | 78 | 96 | Hammer slam deals 112 and adds 22 stagger. |
| Colossal | 114 | 156 | 174 | Arm sweep deals 156. Steam deals 88 in an area. |

Variants use the move set of the body they share. Bosses take about two thirds of base impact. A 55-point body hit removes up to 12% of full HP from an eligible ordinary Titan. This direct damage stops at 25% remaining HP. The mod leaves protected targets and special health gauges alone for body damage.

A part breaks at 100 accumulated points. Steam marks the break. Each broken arm reduces damage attributed to that attacker by 30 percentage points. One damaged leg slows an eligible ordinary Titan to 75% speed and two to 50% for six seconds after a hit. An opening slows its updates to 30%. Breaking a leg or dazing the head can create an opening early.

The mod compares the moving hand, foot, head or charging body with the enemy's limbs and torso. It clips the path to active parts of the animation and allows for target motion. A tracked miss stays a miss. If limb tracking is completely unavailable, one nearby opponent straight ahead can take an assisted body or limb hit. War Hammer has a limited weapon reach estimate. Neither estimate can finish a nape.

Size differences, crouching and unusual poses can still make contact difficult. Part damage is simulated. It does not detach meshes, guarantee a kneeling animation, remove a specific grab or complete scripted limb objectives.

## Time, charges and survival

| Form | Active time | Recovery after leaving | Recovery after knockout |
| --- | ---: | ---: | ---: |
| Standard and Armored | 90 s | 30 s | 60 s |
| Every Colossal variant | 90 s | 90 s | 120 s |

A fresh mission starts with two shared charges. The mod spends one after it observes control of the new body. One returns per minute of active Scout play. Recovery runs at the same time. **SHIFT** shows when both requirements will be met. Returning early or selecting another form keeps the previous recovery cost. Pauses and recognized loading transitions stop the gameplay clock. Some restarts skip the game's mission boundary and may keep the previous charge count.

The first launch changes the old unversioned 30-second default to 90. Other durations stay as configured. If you deliberately chose 30, set `DurationSeconds=30` again after the update and leave `DurationVersion=2`.

- **Armored** takes half the normal damage. It takes three times as much pressure to stagger it. Closely spaced attacks can still overwhelm it.
- **Colossal** takes just 5% of normal damage until overwhelmed. One hit worth 35% of full HP before toughness, or three different attackers each contributing at least 3% within four seconds, breaks its resistance. It briefly staggers and takes normal damage for three seconds.
- At 3% form HP the mod requests a return to Scout. The game must expose a usable form health gauge for damage and knockouts.

## Returning to your Scout

While you are shifted, your Scout recovers **1% of maximum HP per second of active play**. You receive that health on return, up to full HP. For example, a Scout who shifts at 40% HP and returns after 20 seconds should have 60%. The Titan still has its own health and regeneration.

**SHIELD** counts down after a manual return, timeout or knockout. You can move and attack immediately. Normal incoming hits are filtered for **4 seconds**, or **6 seconds** after any playable Colossal. The Scout rejoins the original team on the first game update. A new shift or an area change cancels the shield. A failed shift grants no shield. The mod does not undo death flags, mission failures or scripted kills.

Bertholdt, Armin and Eren's Colossal forms now disperse in steam by default. This avoids running the abandoned body's death sequence beside the Scout. The exact cause of the reported instant death is still unknown.

| Setting in `[Shifting]` | Default | Effect |
| --- | ---: | --- |
| `ExitProtectionSeconds` | 4 | Normal exit shield, 0–15 seconds |
| `ColossalExitProtectionSeconds` | 6 | Colossal exit shield, 0–15 seconds |
| `ScoutRegenPercent` | 1 | Percent of maximum Scout HP earned per active second, 0–10 |
| `ColossalCollapse` | 0 | Set to 1 to allow the old falling body when `BodyStays=1` |

**First check** — Try manually leaving a Colossal in open space. Look for steam and the six-second countdown. Repeat near an ordinary Titan and check that normal damage returns when the countdown ends. Also try letting the timer expire.

If you die on exit, look for `recovery:` in `TitanShift\TitanShift.log`. The lines show the form, health before and after, contacts during the shield, and why protection ended. If the panel shows **HP GUARD** and the log says `hit filter=0`, the normal hit filter was unavailable. In that case the mod can correct some nonlethal HP losses on update, but a lethal hit may get through. Share just the relevant lines with personal paths removed, plus the form and how the shift ended.

## Check unusual enemies or missing danger zones

The mod now leaves normal map boundaries in place while you play as a Scout. It limits extra aggression to eligible idle ordinary Titans within 65 m and gives them a distance limit. It avoids taking over story actors that share your form. When another actor uses the same animation data, the mod avoids or releases its long-lived changes to those animations.

The cause of missing Titan clusters and the game's respawn rules are unconfirmed. This build makes no attempt to reset zones, force spawns or edit your save. For a comparison, use a known **uncleared** location in the same mission state. Avoid killing the group between checks.

1. Visit as a Scout before shifting, then check again after shifting and changing back.
2. If the group acts oddly, set `AggroMeters=0` and `AutoPreload=0` in their sections below. Restart and visit as a Scout. Re-enable one setting at a time.
3. To compare with the base game, close it, move only your Titan Shift DLL or ASI outside the game directory, relaunch and revisit. Restore the mod afterward.

With `TraceWorld=1`, the log samples the number of active enemy updates, the number within 100 m horizontally and a count of special types. A zero can also mean that nothing nearby is currently updating. These counts cannot tell whether a zone is marked complete.

## Test mission and fast-travel loading

This experiment targets **mission entry, fast travel and area-change loading screens**. `AutoPreload` separately prepares your selected Titan. The experiment cannot guarantee shorter loads.

**Already using Mode 2?** Keep it and try the F5 steps below. Otherwise close the game, edit the existing `[Loading]` section of `TitanShift\TitanShift.ini` and restart. If you cannot find the file, launch the mod once and check the game folder or `%LOCALAPPDATA%\TitanShift`.

```ini
[Loading]
Mode=2
TimerAssist=1
```

| Mode | Behaviour |
| --- | --- |
| 0 | Off, the default for a new installation. |
| 1 | Manual F5 trials only. |
| 2 | Automatic assistance plus optional F5 trials. |

### Compare actual screen times with F5

1. Pick one repeatable route and warm it up once. Stay human, keep the game focused and use the same starting point each time. F5 must be free. Assigning F5 to a shift control disables manual timing.
2. Press **F5 immediately before confirming** travel, then **F5 when you regain control**. The first timed trip is **A**, with the mod's loading assistance off. Return without timing the trip back.
3. Do the same trip again. **B** applies assistance. Read **First pair** on the panel or look for `travel: First pair` in the log. Lower seconds are better. A single pair can be skewed by cached assets or the timing of a keypress.
4. For a more reliable result, continue to six timed trips in the same session. The order is **A, B, B, A, A, B**. Read **TRAVEL MEDIANS** or `travel: medians`. In Mode 2, automatic assistance resumes between trials. Losing focus or transforming cancels a trial.

If B is consistently slower or the difference is negligible, use `Mode=0`. A result of `0/3 active` means no assisted trip changed a priority or improved the timer probe. A result of `0/6 auto` means the automatic detector missed the route.

### Understand the travel log

Automatic mode watches for a gap in Scout updates together with a rolling burst of process reads or Direct3D 12 copy submissions. During a detected load the mod can temporarily raise up to 64 recognized below-normal A.O.T. 3 resource loaders to normal priority. The previous limit was 16. Already-normal threads stay at their existing priority. With `TimerAssist=1` on Windows 10 version 2004 or newer, it measures three one-millisecond sleeps. When the median is at least 4 ms, it tries a process timer request and keeps it only if a second probe comes in below 4 ms. Set `TimerAssist=0` to test loader scheduling alone.

The worker restores changes after a load, loss of focus, shifting or 45 seconds. A manual stopwatch runs for up to two minutes. A new comparison does not require reinstalling the mod.

| Log field | Meaning |
| --- | --- |
| `interval` | How long the assistance window ran. Use F5 to time the actual trip. |
| `estimated Scout gap` | Time between observations of a playable Scout. It may include menus or other gameplay interruptions. |
| `named peak`, `raised` | Most recognized loaders in a scan, and how many were raised during the window. |
| `raised loader CPU ms` | Combined CPU time of those loaders. Multiple threads can run at once. |
| `copy submits` | Observed graphics upload submissions. `unknown` means no copy queue was observed. This count cannot establish time spent waiting for the GPU. |
| `Sleep(1) us` | Median wakeup delay in microseconds before and after the timer request. Zero means no probe result. `timer helped=1` refers only to wakeups. |
| `restore failures` | If nonzero, close the game and turn the option off before testing again. |

These diagnostics use existing counters and the mod's existing graphics callback. They do not change GPU commands or VRAM budgets. The loader names and timer idea are documented in the public [AOT3 VRAM Pool Fix notes](https://github.com/FalcoNefasto/aot3-vram-pool-fix#5-loaderpriorityboost-default-on). No other mod is required. Avoid stacking loader tweaks during comparisons.

## Diagnose a startup crash

Before launching again, keep a copy of `TitanShift\TitanShift.log`. After one restart the prior run is in `TitanShift.previous.log`. Another launch can overwrite it. Look for the version, last `startup:` marker, `fault` lines and any crash report. The last logged step alone cannot prove a cause. If startup remains unstable, restore your working DLL and settings. Remove personal paths before sharing any excerpts.

## Tune without rebuilding

Close the game before editing the existing keys in `TitanShift\TitanShift.ini`. Restart after changes. Keep `Health=1`, `Panel=1` and `DamageNumbers=1` in `[TitanShift]` for the first playtest.

| Section | Settings |
| --- | --- |
| Shifting | DurationSeconds, MaxCharges, RechargeSeconds, CooldownSeconds, KnockoutSeconds, ColossalCooldownSeconds, ColossalKnockoutSeconds, AutoPreload, ExitProtectionSeconds, ColossalExitProtectionSeconds, ScoutRegenPercent, ColossalCollapse |
| Combat | LimbDurability, StaggerThreshold, NapeSeconds, RearArcDegrees, StunHeightCm, BodyDamagePercent, BossNapeHits, AggroMeters, TraceHits, TraceWorld |
| Resilience | StaggerPercent, ArmoredStaggerMultiplier, ArmoredDamagePercent, ColossalDamagePercent, ColossalHeavyPercent, ColossalAttackers, ColossalGroupSeconds, ColossalHitPercent |
| Loading | Mode, TimerAssist |

If circling takes too long, try `NapeSeconds=6`. Optional `StunTypes` and `BossTypes` accept comma-separated confirmed enemy type IDs in `[Combat]`. The game does not reliably identify special stun mechanics by abnormal status alone.

For a missed finish, set `TraceHits=1`, repeat one fight and check `combat:` lines for the move, part, neck distance, rear angle and finish. A negative `neckCm` means there was no usable neck measurement on that sample. For a failed transformation, check `form load:`, `shift:` and `drive:`. Record the mission, form and what you saw. Turn traces back off afterward. Share only relevant lines from `TitanShift\TitanShift.log` with names and personal paths removed.

See the [architecture and tests](https://github.com/crinsomkilla/titan-shift/blob/combat-overhaul/ARCHITECTURE.md) and [upstream known issues](KNOWN_ISSUES.md).
