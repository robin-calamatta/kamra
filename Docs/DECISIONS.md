# Decisions

Newest first. Each entry: date, decision, reason.

## 2026-11-30 — Keep the engine association GUID
`Kamra.uproject` uses `EngineAssociation: {23730BD7-48B7-F8E2-72DC-73B17A3F67A6}`. That GUID is registered under `HKCU\Software\Epic Games\Unreal Engine\Builds` and points to `D:/UE_5.8`. The Epic Launcher does not list UE 5.8 as one of its own installs, so `"5.8"` might not resolve. The GUID works, so it stays.

## 2026-11-30 — Project location and engine confirmed
Robin confirmed the project is at `D:\Unreal Engine\Kamra\` and the engine is UE 5.8.4 at `D:\UE_5.8\`.

## 2026-11-30 — Build with MSVC 14.52
Only MSVC 14.52 is installed. `.vsconfig` lists 14.44, and Epic's preferred version is 14.50. The project builds with 14.52, so no extra toolset will be installed unless real compile errors appear.
