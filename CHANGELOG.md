# Changelog

## Unreleased

### Milestone 1 — Repository and project baseline
- Initialised the Git repository on `main` with Git LFS hooks.
- `.gitignore`: stopped ignoring `*.obj`, so OBJ models can be committed. Compiled objects stay excluded because `Intermediate/` is ignored.
- `.gitattributes`: added Git LFS rules for icons, BMP/TIFF, fonts, FLAC/AIFF and MOV.
- Installed the MCP for Blender add-on (`uvx mcp-for-blender install-addon`) to Blender 5.3's user add-ons folder, with Robin's approval.
- Added README, CHANGELOG, Docs/DECISIONS, ASSET_INVENTORY and ASSET_LICENSES.
- QA framework: `Docs/QA/TEST_PLAN.md`, per-milestone checklists `Docs/QA/CHECKLISTS/M1–M7.md`, `Docs/QA/AUTOMATION_SPECS.md` (`Kamra.*` tests for the dev session), and `Tools/QA/check-repo.ps1` static checks. GitHub labels for bug severity, area and milestone.

### Template cleanup (feature/remove-shooter)
- Removed the Shooter variant (source, `Lvl_Shooter`, weapons content, and its external actors/objects) and its include paths in `Kamra.Build.cs`. The brief rules out shooter combat.

### Milestone 0 — Environment audit (30 Nov 2026)
- Verified UE 5.8.4 at `D:\UE_5.8\`, VS 2026 with MSVC 14.52, Git/LFS/gh, disk space, and the Unreal MCP server on 127.0.0.1:8000.
- The project was created from the First Person C++ template and builds.
