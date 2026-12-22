# Titan Shift Combat v2.1 for Windows PC

This branch is for single-player A.O.T. 3 on Windows. An Xbox controller is optional. The mod has passed standalone tests and Windows x64 cross-compilation. **The v2.1 exit changes still need a playtest in A.O.T. 3.**

Already playing v2? You can [turn on the loading-screen experiment](#test-mission-and-fast-travel-loading) in your current installation. The new [Scout healing and exit shield](#returning-to-your-scout) need the v2.1 DLL.

## Update your working copy

1. Close the game. Back up your save, the working Titan Shift `dinput8.dll` and the `TitanShift` folder somewhere outside the game folder.
2. Extract the [player source ZIP](https://github.com/crinsomkilla/titan-shift/archive/refs/heads/combat-overhaul.zip) into a **new empty folder**. Do not merge it with an older download. Keep any flagged files quarantined.
3. In Visual Studio Community, open `TitanShift.vcxproj` with **File → Open → Project/Solution**. Select **Release** and **x64**, then press **Ctrl+Shift+B**. The [build instructions](README.md#build-on-windows) include an option for Build Tools users. No PowerShell scripts are needed.
4. After a successful build, copy `release\dinput8.dll` from the extracted folder beside `AOT3.exe`, replacing only your previous Titan Shift DLL. Keep your existing `TitanShift\pace.bin` and settings. For a first install, create `TitanShift` there and copy the included `pace.bin` into it. If you use a mod loader with `TitanShift.asi`, keep your loader and replace only that plugin. Use one copy of Titan Shift.
5. Check the DLL's **Properties → Details** for `Combat v2.1` or file version `1.1.4.3`. The first launch adds new settings to `TitanShift\TitanShift.ini`. If the game directory is read-only, check `%LOCALAPPDATA%\TitanShift`.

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

## Fight for the nape

1. In Attack form, try two Y smashes against one ordinary 15 m Titan. Each base hit gives 55 points toward the default 100 stagger threshold. X punches give 34. The panel shows **STAGGER** until the opening.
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
| Beast | 32 | 59 | 70 | A thrown rock deals 86. Big boulder deals 106. |
| Ymir | 25 | 43 | 60 | Claws gain 19 on limbs. Leaping bite adds 36. |
| Jaw | 27 | 47 | 71 | Limb hits gain 25. Bites add 38. |
| Cart | 19 | 35 | 46 | Machine guns deal 45 and cannon shots deal 69. |
| War Hammer | 46 | 78 | 96 | Hammer slam deals 112 and adds 22 stagger. |
| Colossal | 114 | 156 | 174 | Arm sweep deals 156. Steam deals 88 in an area. |

Variants use the move set of the body they share. Bosses take about two thirds of base impact. A 55-point body hit removes up to 12% of full HP from an eligible ordinary Titan. This direct damage stops at 25% remaining HP. The mod leaves protected targets and special health gauges alone for body damage.

A part breaks at 100 accumulated points. Steam marks the break. Each broken arm reduces damage attributed to that attacker by 30 percentage points. One damaged leg slows an eligible ordinary Titan to 75% speed and two to 50% for six seconds after a hit. An opening slows its updates to 30%. Breaking a leg or dazing the head can create an opening early.

The mod estimates contact from skeleton positions, facing and animation time. Size differences, crouching and unusual poses can make the nape hard to reach. Ordinary body hits can still use range assistance. Missing head or strike samples cannot produce a nape finish. Part damage is simulated. It does not detach meshes, guarantee a kneeling animation, remove a specific grab or complete scripted limb objectives.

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

This optional setting targets **loading screens when entering a mission, fast travelling or changing areas**. It is included in Combat v2 and v2.1 and starts off. There is no measured speedup in A.O.T. 3 yet. The separate `AutoPreload` setting prepares the selected Titan form.

1. With the game closed, open the folder containing `AOT3.exe`. Open `TitanShift` and edit `TitanShift.ini` in Notepad. If it is missing, start the mod once, close the game and check again. The fallback location is `%LOCALAPPDATA%\TitanShift\TitanShift.ini`.
2. Find the existing `[Loading]` section and change its `Mode` line. For automatic use, save it like this and restart the game.

```ini
[Loading]
Mode=2
```

Keep the game focused and travel as a Scout. No button press is needed in this mode. The mod temporarily raises eligible low-priority A.O.T. 3 resource loaders to normal priority. In `TitanShift.log`, look for `travel: interval` after travelling. A positive `eligible loaders raised to normal` count means the mod changed at least one loader. The interval measures how long the change was attempted, not the full loading screen. A zero count means no eligible thread was changed. Set `Mode=0` and restart to switch it off.

### Compare actual screen times with F5

1. After the first run, close the game and edit `Mode=1` under `[Loading]` in `TitanShift\TitanShift.ini`. Restart. F5 must be free. If you assigned it to shifting or form selection, the trial disables itself.
2. Pick one repeatable fast-travel route. Warm it up once. As a Scout, press **F5 immediately before confirming** travel and **F5 again when you regain control**. Return to your starting point without timing that leg.
3. Repeat until you have six timed trips in the same direction in one session. The mod selects **A, B, B, A, A, B**. A uses the normal game settings. B temporarily raises eligible below-normal resource threads in this copy of A.O.T. 3 to normal Windows priority. Keep the game focused and avoid shifting during a measurement.
4. Read **TRAVEL MEDIANS** or look for `travel: medians` in the log. Lower seconds are better. `0/3 active` means no assisted run changed an eligible thread. `0/6 auto` means the detector missed every trip. In either case keep `Mode=0`. If B is consistently faster, the threads were active and the detector usually recognized the route, try `Mode=2` and compare again.

Mode 2 estimates loads from a gap in normal gameplay plus a burst of process reads. It stops when gameplay returns, reads subside, focus is lost or 45 seconds elapse. Mode 1 uses manual timing for up to two minutes and the same 45-second priority limit. The mod attempts to restore only priorities it changed and logs failures. Set `Mode=0` and restart to disable the experiment.

The thread names come from the public [AOT3 VRAM Pool Fix loader notes](https://github.com/FalcoNefasto/aot3-vram-pool-fix#5-loaderpriorityboost-default-on). No second mod is required. Avoid combining loader priority changes during this comparison. These measurements cannot by themselves identify the engine bottleneck.

## Tune without rebuilding

Close the game before editing the existing keys in `TitanShift\TitanShift.ini`. Restart after changes. Keep `Health=1`, `Panel=1` and `DamageNumbers=1` in `[TitanShift]` for the first playtest.

| Section | Settings |
| --- | --- |
| Shifting | DurationSeconds, MaxCharges, RechargeSeconds, CooldownSeconds, KnockoutSeconds, ColossalCooldownSeconds, ColossalKnockoutSeconds, AutoPreload, ExitProtectionSeconds, ColossalExitProtectionSeconds, ScoutRegenPercent, ColossalCollapse |
| Combat | LimbDurability, StaggerThreshold, NapeSeconds, RearArcDegrees, StunHeightCm, BodyDamagePercent, BossNapeHits, AggroMeters, TraceHits, TraceWorld |
| Resilience | StaggerPercent, ArmoredStaggerMultiplier, ArmoredDamagePercent, ColossalDamagePercent, ColossalHeavyPercent, ColossalAttackers, ColossalGroupSeconds, ColossalHitPercent |
| Loading | Mode |

If circling takes too long, try `NapeSeconds=6`. Optional `StunTypes` and `BossTypes` accept comma-separated confirmed enemy type IDs in `[Combat]`. The game does not reliably identify special stun mechanics by abnormal status alone.

For a missed finish, set `TraceHits=1`, repeat one fight and check `combat:` lines for the move, part, neck distance, rear angle and finish. A negative `neckCm` means there was no usable neck measurement on that sample. For a failed transformation, check `form load:`, `shift:` and `drive:`. Record the mission, form and what you saw. Turn traces back off afterward. Share only relevant lines from `TitanShift\TitanShift.log` with names and personal paths removed.

See the [architecture and tests](https://github.com/crinsomkilla/titan-shift/blob/combat-overhaul/ARCHITECTURE.md) and [upstream known issues](KNOWN_ISSUES.md).
