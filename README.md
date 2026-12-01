# KAMRA

Original first-person survival-horror game set in a late-1960s–1980s luxury mountain hotel trapped in a perpetual blizzard.
Unreal Engine 5.8.4, C++ with Blueprints, PC first.

The design brief is [Docs/BRIEF.md](Docs/BRIEF.md). Working conventions are in [CLAUDE.md](CLAUDE.md).

## Requirements

- Unreal Engine 5.8.4 (expected at `D:\UE_5.8\`)
- Visual Studio 2026 Community with **Game development with C++** and **Desktop development with C++** (see `.vsconfig`)
- Git with Git LFS (`git lfs install` once per machine)

## Get the project

```powershell
git clone <repo-url> "D:\Unreal Engine\Kamra"
cd "D:\Unreal Engine\Kamra"
git lfs pull
```

## Build

Close the editor first. If it's open, use Live Coding (Ctrl+Alt+F11) instead.

```powershell
$UE = "D:\UE_5.8"
$P  = "D:\Unreal Engine\Kamra\Kamra.uproject"
& "$UE\Engine\Build\BatchFiles\Build.bat" -projectfiles -project="$P" -game -engine
& "$UE\Engine\Build\BatchFiles\Build.bat" KamraEditor Win64 Development -Project="$P" -WaitMutex
```

## Run

```powershell
& "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "D:\Unreal Engine\Kamra\Kamra.uproject"
```

## Test

```powershell
& "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Unreal Engine\Kamra\Kamra.uproject" -ExecCmds="Automation RunTests Kamra;Quit" -unattended -nopause -nullrhi -log
```

## Package

Not set up yet. It's planned for Milestone 7.

## Folders

| Folder | Contents |
|---|---|
| `Source/Kamra` | C++ game module |
| `Content` | Unreal assets (Git LFS) |
| `Config` | Project settings |
| `Docs` | Brief, setup notes, decisions |
| `SourceAssets` | Raw downloads before import (large archives and audio are not committed) |

Every third-party asset is recorded in [ASSET_INVENTORY.md](ASSET_INVENTORY.md) and [ASSET_LICENSES.md](ASSET_LICENSES.md).
