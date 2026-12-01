# Tools/QA

Static repository checks for KAMRA. No Unreal, no build, no editor — safe to run at any time on the 16 GB machine.

## Run

From the repository root, in Windows PowerShell 5.1 or PowerShell 7:

```powershell
powershell -ExecutionPolicy Bypass -File Tools\QA\check-repo.ps1
```

Exit codes: `0` no failures · `1` at least one FAIL (or any WARN with `-Strict`) · `2` not a git work tree.

Run it before every commit/PR and at every milestone exit (see `Docs/QA/TEST_PLAN.md`).

## Options

| Option | Effect |
|---|---|
| `-Strict` | Warnings also fail (use at M7 / before release). |
| `-IncludeTemplate` | Also list naming issues inside template folders (`Characters`, `FirstPerson`, `Input`, `LevelPrototyping`, `Variant_Horror`, `Variant_Shooter`, `Weapons`) as `WARN [template]`. Useful for the M1 template clean-up review. |
| `-ShooterRefsWarnOnly` | After `Variant_Shooter` is removed, report leftover references as WARN instead of FAIL (handy mid-removal). |
| `-MaxFileMB <n>` | Size limit for files outside Git LFS (default 50). |
| `-Only <ids>` | Run only some checks, e.g. `-Only naming,lfs-attr`. |
| `-RepoRoot <path>` | Check another checkout (default: two folders above the script). |

## Checks

| Id | Fails when |
|---|---|
| `naming` | A `.uasset` under `Content/` (outside template folders and `__External*`) has no project prefix, or a `.umap` doesn't start with `L_`. Prefixes: the `CLAUDE.md` set (`SM_ SK_ M_ MI_ T_ BP_ WBP_ SFX_ SC_ DA_ DT_ L_`) plus standard Unreal ones for types `CLAUDE.md` doesn't cover (`ABP_ AM_ BS_ IA_ IMC_ MF_ NS_ SKM_ CR_ BT_ BB_ ST_ …`; full list at the top of the script). |
| `lfs-attr` | A file with a binary extension (uasset, umap, fbx, png, wav, …) is not matched by `filter=lfs` (`git check-attr`). |
| `lfs-stored` | A tracked file is LFS-matched but was committed as a normal Git blob (not in `git lfs ls-files`). WARN if LFS files are still pointer stubs in the working tree. |
| `binary-scan` | WARN: a non-LFS file with an unknown extension contains NUL bytes (probably binary). |
| `large-files` | A file larger than `-MaxFileMB` is not in LFS. |
| `raw-content` | Anything other than `.uasset`/`.umap` exists under `Content/` (filesystem scan, so ignored files count too). |
| `sourceassets` | A file under `SourceAssets/` is not listed anywhere (rules below). WARN for files in `SourceAssets/_Quarantine/`. |
| `shooter-refs` | Only once `Source/Kamra/Variant_Shooter` and `Content/Variant_Shooter` are gone: any path or text in `Source/`, `Config/`, `Content/`, `Plugins/`, `*.uproject` still mentions `Variant_Shooter` or `Shooter{Character,GameMode,Weapon,…}`. Docs and Tools are ignored. Skipped (INFO) while the variant exists. |
| `milestones` | The `## Current phase` section of `CLAUDE.md` doesn't list Milestones 0–7 exactly once each, in order, or a later milestone is ticked while an earlier one isn't. |

### How a SourceAssets file counts as "listed"

A file is covered if **either**:
1. `ASSET_INVENTORY.md` contains its path or the path of one of its parent folders (e.g. a row with `SourceAssets/PolyHaven/Mid_Century_Lounge_Chair` covers every file in that folder), **or**
2. a manifest file in the same folder or any parent folder up to `SourceAssets/` mentions the file name (or its path relative to the manifest's folder).

Manifest file names: `MANIFEST.*`, `manifest.*`, `INVENTORY.*`, `README.*`, `SOURCES.*`, `LICENSE(S)/LICENCE(S).*`, or `*_manifest.*`, with extension `.md .json .csv .tsv .txt .yml .yaml`.
Example for generated audio: `SourceAssets/Generated/Audio/MANIFEST.md` with one row per WAV (file name, how it was made, date, tool).

## Classifying results

- Template content (First Person template) produces naming exceptions with `-IncludeTemplate`. Those are informational: don't rename template assets; they go away when the template content is removed or replaced.
- Any FAIL outside template folders is a real issue: file a GitHub issue (`bug`, `area:qa` + the owning area, `severity:*`, `milestone:*`) or fix it in the same PR.
