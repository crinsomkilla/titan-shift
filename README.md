# Titan Shift Combat v2.1 for Windows PC

A mod for A.O.T. 3 / Attack on Titan 3 that lets you transform into the Titan shifters, with their own moves,
animations, camera scene and lightning. It is now open source.

**[Download the player source ZIP](https://github.com/crinsomkilla/titan-shift/archive/refs/heads/combat-overhaul.zip)** · **[Install, playtest and roll back](COMBAT.md)**

Use **LS + RS + LB + RB** together on an Xbox controller connected to your PC. F10 also works.
Combat v2.1 keeps moving shifts, 90 seconds of active time, distinct attacks and rear nape contact.
It adds [Scout healing and a short exit shield](COMBAT.md#returning-to-your-scout). Colossals disperse in steam by default.
These exit changes still need testing in A.O.T. 3.

**Loading screens** — Both v2 and v2.1 include an experimental option for mission entry, fast travel and area changes.
Close the game, set `Mode=2` under `[Loading]` in `TitanShift\TitanShift.ini` and restart for automatic use.
See [how to check whether it helps](COMBAT.md#test-mission-and-fast-travel-loading).

**Upstream release**
https://www.nexusmods.com/attackontitan3/mods/24

## Build on Windows

1. Extract the player ZIP into a **new empty folder**. Keep the game closed. The ZIP contains the source, Visual Studio project, tuning data, documentation and licence. No PowerShell script, injector or prebuilt DLL is needed.
2. Open **Visual Studio Community** with **Desktop development with C++** installed. Choose **File → Open → Project/Solution** and select `TitanShift.vcxproj`.
3. Choose **Release** and **x64**, then **Build → Build Solution** (Ctrl+Shift+B). Look for `release\dinput8.dll` in the extracted folder.

If you have only the [Visual Studio Build Tools](https://visualstudio.microsoft.com/downloads/), open **Developer Command Prompt for VS** in the extracted folder and run `msbuild TitanShift.vcxproj /p:Configuration=Release /p:Platform=x64`.

Back up the working mod and your save first. Follow the [installation steps](COMBAT.md#update-your-working-copy) to keep your settings and avoid overwriting a different mod loader.

## Stay safe

- Leave antivirus protection enabled. If anything is blocked, keep it quarantined. Check the exact file and detection in **Windows Security → Virus & threat protection → Protection history**.
- Older full repository ZIPs included the development-only `inject.ps1` script. It can trigger a security alert. This player ZIP omits all scripts, including that tool. The released mod still modifies the running game in memory.
- Use only in single player. This is an unofficial mod. Review the source before building and avoid running DLLs from untrusted sources.

## For contributors

GitHub source archives for this branch are player packages. The repository retains the testing and development tools separately. See the [contributor notes](https://github.com/crinsomkilla/titan-shift/blob/combat-overhaul/CONTRIBUTING.md) and [known issues](KNOWN_ISSUES.md).

## Licence and credits

The code of this mod is under the [MIT licence](LICENSE): use it, change it, share it, keep the licence notice.

This is free, unofficial fan work. It is not connected to or approved by Koei Tecmo, Kodansha or anyone else who owns
rights in the game or the series. It contains no game files, and the licence covers only this code.

The code was written by an AI (Claude) to the ideas, wishes and play tests of vantastepping.
