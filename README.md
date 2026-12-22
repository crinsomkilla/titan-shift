# Titan Shift Combat v2.2 for Windows PC

A mod for A.O.T. 3 / Attack on Titan 3 that lets you transform into the Titan shifters, with their own moves,
animations, camera scene and lightning. It is now open source.

**[Download the player source ZIP](https://github.com/crinsomkilla/titan-shift/archive/refs/heads/combat-overhaul.zip)** · **[Install, playtest and roll back](COMBAT.md)**

On Windows PC, press **LS + RS + LB + RB** together on an Xbox controller or press **F10**. Your 90-second transformations, cooldowns, moving shifts and [Scout healing and exit shield](COMBAT.md#returning-to-your-scout) carry over.

**Combat v2.2** follows moving hands, feet, bites and charges more closely. A tracked miss stays a miss. Changing LT alone no longer queues another attack. See the [move list guide](COMBAT.md#read-the-move-list) for what the labels mean.

**Loading screens** cover mission entry, fast travel and area changes. Already using `Mode=2` under `[Loading]`? Keep it. In this build you can [compare trips with F5](COMBAT.md#test-mission-and-fast-travel-loading) without changing modes. The experiment starts off on a fresh install. A speedup has yet to be measured in game.

This is a single-player test build. It has passed standalone tests and Windows x64 cross-compilation. It still needs a Windows playtest in A.O.T. 3.

**Upstream release**
https://www.nexusmods.com/attackontitan3/mods/24

## Build on Windows

1. Close A.O.T. 3. Extract the player ZIP to a new folder and open the folder that contains `TitanShift.vcxproj`.
2. Open that project in **Visual Studio Community** with the **Desktop development with C++** workload. The project has one configuration, **Release x64**. Press **Ctrl+Shift+B**.
3. Back up your working DLL, mod settings and save. After a successful build, copy only `release\dinput8.dll` beside `AOT3.exe` to update a normal Titan Shift installation. Leave `TitanShift\TitanShift.ini` and `pace.bin` in place. For a first install or a different mod loader, follow the [installation steps](COMBAT.md#update-your-working-copy).

### One command from a terminal

In **Developer PowerShell for VS** or **Developer Command Prompt for VS**, run `msbuild .\TitanShift.vcxproj` from the project folder.

From a **regular PowerShell** window in the same folder, this command uses the Visual Studio installer to find MSBuild. It supports Visual Studio Community or Build Tools with the C++ workload installed.

```powershell
& (& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1) .\TitanShift.vcxproj /m /p:Configuration=Release /p:Platform=x64
```

Both paths build the same project. No script, administrator access or PowerShell policy change is required.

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
