# First combat playtest

This is a single-player experiment based on the working Xbox branch. It has passed standalone combat tests and Windows x64 cross-compilation. It still needs testing in A.O.T. 3.

## Install over the Xbox version

1. Exit the game. Back up your save, your working Titan Shift DLL and the TitanShift folder somewhere outside the game directory.
2. Extract this source ZIP to a new folder. Open a terminal in the folder containing release.ps1 and run the command below.
3. Wait for `built release\dinput8.dll`. Copy that file into the same place you installed the previous Titan Shift DLL. Only replace your Titan Shift file. If you already use a loader with TitanShift.asi, keep that name and loader. Keep the existing TitanShift folder, pace.bin and settings.
4. Try a repeatable mission first. To roll back, close the game and restore the backed-up DLL and settings.

```powershell
powershell -ExecutionPolicy Bypass -File release.ps1
```

## Try this in a mission

- **Controls** — LS + RS + LB + RB transforms and changes back. LS plus D-pad left or right cycles forms while human. The keyboard defaults remain F10 and F11.
- **First fight** — Use the Attack form. Face a 15 m Titan and land two heavy hits with Y or three light hits with X. Look for **Nape open**. Move behind it, face its back, get close and press Y again within four seconds. Try a frontal follow-up for comparison. A spent opening can be earned again.
- **Smaller enemies** — Try a centred overhead strike from behind a 3 m or 7 m Titan. Small abnormals have the same rule unless a special defense is configured or the game protects the target. An exposed nape is always required for the mod to finish enemies of 15 m or taller. Known enemy shifters require two successful nape attacks in separate openings. Protected objectives are excluded.
- **Legs and arms** — Try the Female form's LB low sweep or RB low kick. A broken leg temporarily slows eligible ordinary enemies. A broken arm reduces incoming damage the mod can attribute to that enemy by 30 percentage points per arm. Steam marks a break. The small floating numbers show impact points. They are separate from HP.
- **Counterattacks** — Let a nearby idle Titan engage. The mod can ask ordinary Titans within 65 m to target you. Existing targets and scripted AI take priority. Watch the HP readout. A depleted form should eject you at 3% health.
- **Endurance** — Time one full shift and try pausing. A fresh mission starts with two shared charges. Each successful shift costs one. Recover one per minute of active Scout play. A cooldown runs concurrently. The SHIFT timer accounts for both limits. Switching forms or returning early keeps the recovery cost of the form you just used.

| Form | Active time | Recovery | Knockout recovery |
| --- | ---: | ---: | ---: |
| Standard and Armored | 30 s | 30 s | 60 s |
| Every Colossal | 30 s | 90 s | 120 s |

Armored takes half the usual damage and tolerates three times the stagger pressure. Colossal takes 5% of the usual damage until one severe hit or a group overwhelms it. The defaults are a hit worth 35% of full health before toughness, or three different attackers each dealing at least 3% within four seconds. The mod interrupts control briefly and exposes the Colossal to normal damage for three seconds. The transformation blast builds stagger once per enemy. Area attacks cannot perform nape finishes.

## What's experimental

- The mod estimates contact from skeleton positions, move type and facing. Close, aligned upper-body heavy attacks get assistance inside a 120-degree rear arc. Directional shots use horizontal aim. Unusual poses or a placeholder height can give imperfect results.
- Limb durability, pressure and boss phases are tracked by the mod. This version does **not** detach meshes, force a native knockdown, disable specific grab animations or satisfy scripted limb objectives. Direct HP damage is restricted to ordinary enemies with a matching health record and stops at 25%. Other hits still build pressure or damage parts. Independent game damage, allied attacks, scripted deaths and native flinches are still possible.
- Stagger slows the simulation of eligible ordinary enemies during the opening. The game decides whether to accept target requests. Enemies with special stun mechanics are not automatically identified by abnormal status. Test story bosses separately. See [known issues](KNOWN_ISSUES.md).
- The timer uses mission updates and known menu and scene states. A restart that skips both HQ and the pre-mission screen might keep the previous charge count.

## Tune without rebuilding

After the first start, close the game and open `TitanShift\TitanShift.ini` in Notepad. Edit the existing entries and restart. Keep `Health=1` and `Panel=1` in the original section for the first test. The old BlowsToKill value is ignored. A custom legacy cooldown is imported once when the new setting is absent.

| Section | Settings to try |
| --- | --- |
| Shifting | DurationSeconds, MaxCharges, RechargeSeconds, CooldownSeconds, KnockoutSeconds, ColossalCooldownSeconds, ColossalKnockoutSeconds |
| Combat | LimbDurability, StaggerThreshold, NapeSeconds, RearArcDegrees, StunHeightCm, BodyDamagePercent, BossNapeHits, AggroMeters, TraceHits |
| Resilience | StaggerPercent, ArmoredStaggerMultiplier, ArmoredDamagePercent, ColossalDamagePercent, ColossalHeavyPercent, ColossalAttackers, ColossalGroupSeconds, ColossalHitPercent |

If circling behind takes too long, try `NapeSeconds=6`. If targeting causes trouble, try `AggroMeters=0`. Optional `StunTypes` and `BossTypes` entries under Combat accept comma-separated enemy type IDs from confirmed encounters.

For diagnostics, set `TraceHits=1` under Combat, restart and repeat one fight. Check the lines containing `combat:`, `hp:` and `shifting:` in TitanShift.log. Record the mission, form, approximate enemy height and move. Remove personal paths before sharing excerpts. Restore TraceHits to 0 afterward.

## Developer checks

Compile and run each of test/combat.cpp, test/contact.cpp, test/resilience.cpp and test/endurance.cpp separately with a C++14 compiler and assertions enabled. They require no game files.
