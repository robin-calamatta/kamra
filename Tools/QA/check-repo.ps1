<#
.SYNOPSIS
    KAMRA static repository checks (no Unreal required). PowerShell 5.1 compatible.

.DESCRIPTION
    Checks:
      1. naming       Asset name prefixes for .uasset/.umap under Content/ (template folders and __External* skipped).
      2. lfs-attr     Every binary-type file is matched by a Git LFS filter (git check-attr).
      3. lfs-stored   Every tracked LFS-matched file is actually stored as an LFS object (git lfs ls-files).
      4. binary-scan  Tracked/untracked files that look binary (NUL bytes) but are not LFS-matched.
      5. large-files  No file larger than -MaxFileMB outside LFS.
      6. raw-content  No raw source files (FBX/PNG/WAV/...) under Content/.
      7. sourceassets Every file under SourceAssets/ is listed in a manifest or ASSET_INVENTORY.md.
      8. shooter-refs No Variant_Shooter references once the variant is removed.
      9. milestones   CLAUDE.md milestone checkboxes parse (0..7, in order, no later milestone ticked before an earlier one).

    Exit code: 0 = no FAIL (warnings allowed unless -Strict), 1 = at least one FAIL, 2 = script error.

.PARAMETER RepoRoot
    Repository root. Default: two levels above this script.
.PARAMETER Strict
    Treat warnings as failures.
.PARAMETER IncludeTemplate
    Also report naming issues inside template folders (as WARN, tagged [template]).
.PARAMETER ShooterRefsWarnOnly
    Report Variant_Shooter references as WARN instead of FAIL after removal.
.PARAMETER MaxFileMB
    Size limit for files outside LFS. Default 50.
.PARAMETER Only
    Run only the named checks (comma-separated ids from the list above).
#>
[CmdletBinding()]
param(
    [string]$RepoRoot,
    [switch]$Strict,
    [switch]$IncludeTemplate,
    [switch]$ShooterRefsWarnOnly,
    [int]$MaxFileMB = 50,
    [string[]]$Only
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------- configuration

# Folders under Content/ that came with the First Person template (relative, forward slashes).
$TemplateFolders = @(
    'Characters', 'FirstPerson', 'Input', 'LevelPrototyping',
    'Variant_Horror', 'Variant_Shooter', 'Weapons'
)

# Prefixes from CLAUDE.md, plus standard Unreal prefixes for asset types CLAUDE.md does not list.
$PrimaryPrefixes = @('SM_', 'SK_', 'M_', 'MI_', 'T_', 'BP_', 'WBP_', 'SFX_', 'SC_', 'DA_', 'DT_', 'L_')
$ExtendedPrefixes = @(
    'ABP_', 'AM_', 'AS_', 'AO_', 'BS_', 'BPI_', 'BPFL_', 'BPML_', 'E_', 'F_', 'S_',
    'IA_', 'IMC_', 'MF_', 'MPC_', 'MM_', 'NS_', 'NE_', 'PHYS_', 'PA_', 'PM_', 'SKEL_', 'SKM_',
    'CR_', 'RT_', 'CT_', 'CUR_', 'BT_', 'BB_', 'ST_', 'EQS_', 'LS_', 'LF_', 'SW_',
    'ATT_', 'SCON_', 'SCL_', 'SMIX_', 'MS_', 'DA_', 'UI_', 'FX_', 'GE_', 'GA_', 'GC_'
)
$AllPrefixes = $PrimaryPrefixes + $ExtendedPrefixes

# Extensions that must go through Git LFS.
$BinaryExtensions = @(
    'uasset', 'umap', 'fbx', 'glb', 'gltf', 'obj', 'blend', 'png', 'jpg', 'jpeg', 'tga', 'exr', 'hdr',
    'psd', 'ico', 'bmp', 'tif', 'tiff', 'ttf', 'otf', 'wav', 'ogg', 'mp3', 'flac', 'aif', 'aiff',
    'mp4', 'mov'
)

# Extensions allowed under Content/.
$ContentAllowedExtensions = @('uasset', 'umap')

# Text extensions that never need the NUL-byte scan.
$TextExtensions = @(
    'md', 'txt', 'cpp', 'h', 'hpp', 'inl', 'cs', 'ini', 'json', 'uproject', 'uplugin', 'ps1', 'psm1',
    'py', 'csv', 'tsv', 'xml', 'yml', 'yaml', 'gitattributes', 'gitignore', 'vsconfig', 'bat', 'sh',
    'cfg', 'toml', 'html', 'css', 'js'
)

# File names treated as SourceAssets manifests.
$ManifestNamePattern = '^(manifest|inventory|readme|sources|licen[cs]e[s]?)([._-].*)?\.(md|json|csv|tsv|txt|ya?ml)$|_manifest\.(md|json|csv|tsv|txt|ya?ml)$'

# ---------------------------------------------------------------- helpers

if (-not $RepoRoot) { $RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path }
$RepoRoot = (Resolve-Path $RepoRoot).Path.TrimEnd('\')

try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch { }

$script:Results = New-Object System.Collections.ArrayList

function Add-Result {
    param([string]$Check, [ValidateSet('PASS', 'WARN', 'FAIL', 'INFO')][string]$Level, [string]$Message)
    [void]$script:Results.Add([pscustomobject]@{ Check = $Check; Level = $Level; Message = $Message })
}

function Test-ShouldRun([string]$Id) {
    if (-not $Only) { return $true }
    $list = @($Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() })
    return ($list -contains $Id)
}

function Invoke-Git {
    param([string[]]$GitArgs)
    # Native stderr + 'Stop' throws NativeCommandError in PS 5.1, so relax it locally.
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { $out = & git -C $RepoRoot -c core.quotepath=off @GitArgs 2>$null } finally { $ErrorActionPreference = $prev }
    if ($LASTEXITCODE -ne 0) { throw "git $($GitArgs -join ' ') failed with exit code $LASTEXITCODE" }
    return @($out)
}

function Get-Ext([string]$Path) {
    $e = [System.IO.Path]::GetExtension($Path)
    if ($e) { return $e.TrimStart('.').ToLowerInvariant() }
    # dotfiles such as .gitattributes
    $n = [System.IO.Path]::GetFileName($Path)
    if ($n.StartsWith('.')) { return $n.TrimStart('.').ToLowerInvariant() }
    return ''
}

function Get-LfsFilterMap {
    # Returns hashtable path -> $true if filter=lfs, for the given relative paths.
    param([string[]]$Paths)
    $map = @{}
    $chunk = 150
    for ($i = 0; $i -lt $Paths.Count; $i += $chunk) {
        $slice = $Paths[$i..([Math]::Min($i + $chunk, $Paths.Count) - 1)]
        $lines = Invoke-Git (@('check-attr', 'filter', '--') + $slice)
        foreach ($line in $lines) {
            # format: <path>: filter: <value>
            $idx = $line.LastIndexOf(': filter: ')
            if ($idx -lt 0) { continue }
            $p = $line.Substring(0, $idx)
            $v = $line.Substring($idx + 10)
            $map[$p] = ($v -eq 'lfs')
        }
    }
    return $map
}

function Test-LooksBinary([string]$FullPath) {
    try {
        $fs = [System.IO.File]::OpenRead($FullPath)
        try {
            $buf = New-Object byte[] 8000
            $n = $fs.Read($buf, 0, $buf.Length)
            for ($k = 0; $k -lt $n; $k++) { if ($buf[$k] -eq 0) { return $true } }
            return $false
        } finally { $fs.Dispose() }
    } catch { return $false }
}

function Test-IsLfsPointer([string]$FullPath) {
    try {
        $fi = Get-Item -LiteralPath $FullPath
        if ($fi.Length -gt 1024) { return $false }
        $head = [System.IO.File]::ReadAllText($FullPath)
        return $head.StartsWith('version https://git-lfs.github.com/spec/')
    } catch { return $false }
}

function Get-TopContentFolder([string]$RelPath) {
    # Content/<Top>/... -> <Top>
    $parts = $RelPath -split '/'
    if ($parts.Count -ge 3) { return $parts[1] }
    return ''
}

# ---------------------------------------------------------------- file lists

Push-Location $RepoRoot
try {
    $null = Invoke-Git @('rev-parse', '--is-inside-work-tree')
} catch {
    Write-Host "ERROR: $RepoRoot is not a git work tree." -ForegroundColor Red
    Pop-Location
    exit 2
}

# Tracked + untracked-but-not-ignored files (what could be committed).
$AllFiles = @(Invoke-Git @('ls-files', '--cached', '--others', '--exclude-standard') | Where-Object { $_ } | Sort-Object -Unique)
# Drop entries deleted from the working tree.
$AllFiles = @($AllFiles | Where-Object { Test-Path -LiteralPath (Join-Path $RepoRoot $_) -PathType Leaf })
$TrackedSet = @{}
foreach ($f in (Invoke-Git @('ls-files'))) { $TrackedSet[$f] = $true }

$LfsMap = Get-LfsFilterMap -Paths $AllFiles

$LfsStoredSet = @{}
$lfsAvailable = $true
try {
    foreach ($f in (Invoke-Git @('lfs', 'ls-files', '-n'))) { $LfsStoredSet[$f] = $true }
} catch {
    $lfsAvailable = $false
}

Write-Host ("KAMRA check-repo  root: {0}  files: {1}" -f $RepoRoot, $AllFiles.Count)
Write-Host ''

# ---------------------------------------------------------------- 1. naming

if (Test-ShouldRun 'naming') {
    $assets = @($AllFiles | Where-Object { $_ -like 'Content/*' -and ((Get-Ext $_) -in @('uasset', 'umap')) })
    $checked = 0; $bad = 0; $templateBad = 0; $skipped = 0
    foreach ($rel in $assets) {
        $top = Get-TopContentFolder $rel
        if ($top -like '__External*') { $skipped++; continue }
        $isTemplate = $TemplateFolders -contains $top
        if ($isTemplate -and -not $IncludeTemplate) { $skipped++; continue }
        $checked++
        $name = [System.IO.Path]::GetFileNameWithoutExtension($rel)
        $ext = Get-Ext $rel
        $problem = $null
        if ($ext -eq 'umap') {
            if (-not $name.StartsWith('L_')) { $problem = "level should start with L_" }
        } else {
            $ok = $false
            foreach ($p in $AllPrefixes) { if ($name.StartsWith($p)) { $ok = $true; break } }
            if (-not $ok) { $problem = "no recognised prefix" }
        }
        if ($name -match '\s') { $problem = "name contains whitespace" }
        if ($problem) {
            if ($isTemplate) {
                $templateBad++
                Add-Result 'naming' 'WARN' "[template] $rel - $problem"
            } else {
                $bad++
                Add-Result 'naming' 'FAIL' "$rel - $problem"
            }
        }
    }
    if ($bad -eq 0) { Add-Result 'naming' 'PASS' "$checked project asset(s) checked, all prefixed ($skipped skipped: template/__External*)" }
    if ($templateBad -gt 0) { Add-Result 'naming' 'INFO' "$templateBad template asset(s) do not follow project prefixes (informational; template content)" }
}

# ---------------------------------------------------------------- 2. lfs-attr

if (Test-ShouldRun 'lfs-attr') {
    $bad = 0; $count = 0
    foreach ($rel in $AllFiles) {
        $ext = Get-Ext $rel
        if ($BinaryExtensions -notcontains $ext) { continue }
        $count++
        if (-not $LfsMap[$rel]) {
            $bad++
            Add-Result 'lfs-attr' 'FAIL' "$rel - binary type .$ext is not matched by an LFS filter in .gitattributes"
        }
    }
    if ($bad -eq 0) { Add-Result 'lfs-attr' 'PASS' "$count binary-type file(s), all matched by filter=lfs" }
}

# ---------------------------------------------------------------- 3. lfs-stored

if (Test-ShouldRun 'lfs-stored') {
    if (-not $lfsAvailable) {
        Add-Result 'lfs-stored' 'WARN' "git lfs ls-files failed; is Git LFS installed?"
    } else {
        $bad = 0; $count = 0
        foreach ($rel in $AllFiles) {
            if (-not $TrackedSet.ContainsKey($rel)) { continue }
            if (-not $LfsMap[$rel]) { continue }
            $count++
            if (-not $LfsStoredSet.ContainsKey($rel)) {
                $bad++
                Add-Result 'lfs-stored' 'FAIL' "$rel - matched by LFS but committed as a regular Git blob (re-add it: git rm --cached + git add)"
            }
        }
        if ($bad -eq 0) { Add-Result 'lfs-stored' 'PASS' "$count tracked LFS-matched file(s), all stored in LFS" }
        # Pointer files in the working tree mean the content was never pulled.
        $pointers = 0
        foreach ($rel in $LfsStoredSet.Keys) {
            $full = Join-Path $RepoRoot $rel
            if ((Test-Path -LiteralPath $full) -and (Test-IsLfsPointer $full)) { $pointers++ }
        }
        if ($pointers -gt 0) { Add-Result 'lfs-stored' 'WARN' "$pointers LFS file(s) are still pointer stubs in the working tree; run git lfs pull" }
    }
}

# ---------------------------------------------------------------- 4. binary-scan

if (Test-ShouldRun 'binary-scan') {
    $bad = 0
    foreach ($rel in $AllFiles) {
        if ($LfsMap[$rel]) { continue }
        $ext = Get-Ext $rel
        if ($TextExtensions -contains $ext) { continue }
        if ($BinaryExtensions -contains $ext) { continue }  # already reported by lfs-attr
        $full = Join-Path $RepoRoot $rel
        if (Test-LooksBinary $full) {
            $bad++
            Add-Result 'binary-scan' 'WARN' "$rel - looks binary but .$ext is not an LFS type; add it to .gitattributes or confirm it is text"
        }
    }
    if ($bad -eq 0) { Add-Result 'binary-scan' 'PASS' "no unexpected binary files outside LFS" }
}

# ---------------------------------------------------------------- 5. large-files

if (Test-ShouldRun 'large-files') {
    $limit = [int64]$MaxFileMB * 1MB
    $bad = 0
    foreach ($rel in $AllFiles) {
        $full = Join-Path $RepoRoot $rel
        $len = (Get-Item -LiteralPath $full).Length
        if ($len -gt $limit -and -not $LfsMap[$rel]) {
            $bad++
            Add-Result 'large-files' 'FAIL' ("{0} - {1:N1} MB and not in LFS (limit {2} MB)" -f $rel, ($len / 1MB), $MaxFileMB)
        }
    }
    if ($bad -eq 0) { Add-Result 'large-files' 'PASS' "no file over $MaxFileMB MB outside LFS" }
}

# ---------------------------------------------------------------- 6. raw-content

if (Test-ShouldRun 'raw-content') {
    $bad = 0
    $contentDir = Join-Path $RepoRoot 'Content'
    if (Test-Path -LiteralPath $contentDir) {
        # Filesystem scan so files git ignores are caught too.
        $files = Get-ChildItem -LiteralPath $contentDir -Recurse -File -Force -ErrorAction SilentlyContinue
        foreach ($fi in $files) {
            $ext = $fi.Extension.TrimStart('.').ToLowerInvariant()
            if ($ContentAllowedExtensions -contains $ext) { continue }
            $rel = $fi.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/')
            $bad++
            Add-Result 'raw-content' 'FAIL' "$rel - raw .$ext file under Content/; keep sources in SourceAssets/ and import through the editor"
        }
    }
    if ($bad -eq 0) { Add-Result 'raw-content' 'PASS' "Content/ holds only .uasset/.umap" }
}

# ---------------------------------------------------------------- 7. sourceassets

if (Test-ShouldRun 'sourceassets') {
    $saDir = Join-Path $RepoRoot 'SourceAssets'
    if (-not (Test-Path -LiteralPath $saDir)) {
        Add-Result 'sourceassets' 'INFO' "SourceAssets/ does not exist yet"
    } else {
        $files = @(Get-ChildItem -LiteralPath $saDir -Recurse -File -Force -ErrorAction SilentlyContinue)
        $rels = @($files | ForEach-Object { $_.FullName.Substring($RepoRoot.Length + 1).Replace('\', '/') })

        # Manifest texts by directory (relative, forward slashes).
        $manifests = @{}
        foreach ($fi in $files) {
            if ($fi.Name -match $ManifestNamePattern) {
                $dirRel = $fi.DirectoryName.Substring($RepoRoot.Length + 1).Replace('\', '/')
                $text = [System.IO.File]::ReadAllText($fi.FullName).Replace('\', '/')
                if ($manifests.ContainsKey($dirRel)) { $manifests[$dirRel] += "`n" + $text } else { $manifests[$dirRel] = $text }
            }
        }
        $inventoryText = ''
        $invPath = Join-Path $RepoRoot 'ASSET_INVENTORY.md'
        if (Test-Path -LiteralPath $invPath) { $inventoryText = [System.IO.File]::ReadAllText($invPath).Replace('\', '/') }

        $bad = 0; $quarantine = 0; $ok = 0
        foreach ($rel in $rels) {
            $name = [System.IO.Path]::GetFileName($rel)
            if ($name -match $ManifestNamePattern) { continue }
            if ($rel -like 'SourceAssets/_Quarantine/*') { $quarantine++; continue }

            $covered = $false
            # (a) ASSET_INVENTORY.md lists the file path, or any ancestor folder path.
            $parts = $rel -split '/'
            for ($d = $parts.Count; $d -ge 3 -and -not $covered; $d--) {
                $prefix = ($parts[0..($d - 1)] -join '/')
                if ($inventoryText.IndexOf($prefix, [StringComparison]::OrdinalIgnoreCase) -ge 0) { $covered = $true }
            }
            # (b) a manifest in the same folder or any ancestor folder (up to SourceAssets/) mentions
            #     the file name or its path relative to that manifest's folder.
            if (-not $covered) {
                for ($d = $parts.Count - 1; $d -ge 1 -and -not $covered; $d--) {
                    $dirRel = ($parts[0..($d - 1)] -join '/')
                    if (-not $manifests.ContainsKey($dirRel)) { continue }
                    $text = $manifests[$dirRel]
                    $relToDir = ($parts[$d..($parts.Count - 1)] -join '/')
                    if ($text.IndexOf($relToDir, [StringComparison]::OrdinalIgnoreCase) -ge 0 -or
                        $text.IndexOf($name, [StringComparison]::OrdinalIgnoreCase) -ge 0) { $covered = $true }
                }
            }
            if ($covered) { $ok++ } else {
                $bad++
                Add-Result 'sourceassets' 'FAIL' "$rel - not listed in any manifest or ASSET_INVENTORY.md"
            }
        }
        if ($bad -eq 0) { Add-Result 'sourceassets' 'PASS' "$ok SourceAssets file(s), all listed" }
        if ($quarantine -gt 0) { Add-Result 'sourceassets' 'WARN' "$quarantine file(s) in SourceAssets/_Quarantine/ awaiting Robin's licence decision" }
    }
}

# ---------------------------------------------------------------- 8. shooter-refs

if (Test-ShouldRun 'shooter-refs') {
    $variantPresent = (Test-Path -LiteralPath (Join-Path $RepoRoot 'Source/Kamra/Variant_Shooter')) -or
                      (Test-Path -LiteralPath (Join-Path $RepoRoot 'Content/Variant_Shooter'))
    if ($variantPresent) {
        Add-Result 'shooter-refs' 'INFO' "Variant_Shooter still present (removal pending Robin's approval in M1); reference check skipped"
    } else {
        $level = 'FAIL'
        if ($ShooterRefsWarnOnly) { $level = 'WARN' }
        $bad = 0
        $scan = @($AllFiles | Where-Object {
            ($_ -like 'Source/*' -or $_ -like 'Config/*' -or $_ -like 'Content/*' -or $_ -like 'Plugins/*' -or $_ -like '*.uproject') -and
            ($_ -notlike 'Docs/*') -and ($_ -notlike 'Tools/*')
        })
        foreach ($rel in $scan) {
            $full = Join-Path $RepoRoot $rel
            $fi = Get-Item -LiteralPath $full
            if ($fi.Length -gt 50MB) { continue }
            if ($rel -like '*Variant_Shooter*') {
                $bad++; Add-Result 'shooter-refs' $level "$rel - path still contains Variant_Shooter"; continue
            }
            $ext = Get-Ext $rel
            if (($ext -in @('uasset', 'umap')) -and (Test-IsLfsPointer $full)) { continue }
            # Latin-1 read so binary package name tables are searchable.
            $text = [System.IO.File]::ReadAllText($full, [System.Text.Encoding]::GetEncoding(28591))
            if ($text.IndexOf('Variant_Shooter', [StringComparison]::OrdinalIgnoreCase) -ge 0 -or
                $text -match 'Shooter(Character|GameMode|PlayerController|Weapon|NPC|Pickup|Projectile|UI|AIController)') {
                $bad++
                Add-Result 'shooter-refs' $level "$rel - references the removed Shooter variant"
            }
        }
        if ($bad -eq 0) { Add-Result 'shooter-refs' 'PASS' "no Variant_Shooter references in Source/Config/Content" }
    }
}

# ---------------------------------------------------------------- 9. milestones

if (Test-ShouldRun 'milestones') {
    $claude = Join-Path $RepoRoot 'CLAUDE.md'
    if (-not (Test-Path -LiteralPath $claude)) {
        Add-Result 'milestones' 'FAIL' "CLAUDE.md not found"
    } else {
        $lines = [System.IO.File]::ReadAllLines($claude, [System.Text.Encoding]::UTF8)
        $found = @{}
        $order = New-Object System.Collections.ArrayList
        $problems = 0
        $inSection = $false
        foreach ($line in $lines) {
            if ($line -match '^##\s+Current phase') { $inSection = $true; continue }
            if ($inSection -and $line -match '^##\s') { break }
            if (-not $inSection) { continue }
            if ($line -match '^\s*-\s*\[(?<mark>[ xX])\]\s*Milestone\s+(?<num>\d+)\b') {
                $n = [int]$Matches['num']
                $checked = ($Matches['mark'] -ne ' ')
                if ($found.ContainsKey($n)) {
                    $problems++; Add-Result 'milestones' 'FAIL' "Milestone $n listed more than once"
                }
                $found[$n] = $checked
                [void]$order.Add($n)
            } elseif ($line -match '^\s*-\s*\[.*\].*Milestone') {
                $problems++; Add-Result 'milestones' 'FAIL' "Unparseable milestone line: $line"
            }
        }
        if (-not $inSection) {
            $problems++; Add-Result 'milestones' 'FAIL' "No '## Current phase' section in CLAUDE.md"
        } else {
            for ($n = 0; $n -le 7; $n++) {
                if (-not $found.ContainsKey($n)) { $problems++; Add-Result 'milestones' 'FAIL' "Milestone $n missing" }
            }
            for ($i = 1; $i -lt $order.Count; $i++) {
                if ($order[$i] -le $order[$i - 1]) { $problems++; Add-Result 'milestones' 'FAIL' "Milestones out of order near Milestone $($order[$i])" }
            }
            $firstOpen = $null
            foreach ($n in ($found.Keys | Sort-Object)) {
                if (-not $found[$n] -and $null -eq $firstOpen) { $firstOpen = $n }
                if ($found[$n] -and $null -ne $firstOpen) {
                    $problems++; Add-Result 'milestones' 'FAIL' "Milestone $n is ticked but Milestone $firstOpen is not"
                }
            }
            if ($problems -eq 0) {
                $done = @($found.Keys | Where-Object { $found[$_] } | Sort-Object)
                $cur = 'all accepted'
                if ($null -ne $firstOpen) { $cur = "current: Milestone $firstOpen" }
                Add-Result 'milestones' 'PASS' ("8 milestones parsed; accepted: {0}; {1}" -f (($done | ForEach-Object { "M$_" }) -join ', '), $cur)
            }
        }
    }
}

Pop-Location

# ---------------------------------------------------------------- report

$colors = @{ PASS = 'Green'; WARN = 'Yellow'; FAIL = 'Red'; INFO = 'Cyan' }
foreach ($group in ($script:Results | Group-Object Check)) {
    Write-Host ("[{0}]" -f $group.Name)
    foreach ($r in $group.Group) {
        Write-Host ("  {0,-4} {1}" -f $r.Level, $r.Message) -ForegroundColor $colors[$r.Level]
    }
}

$fails = @($script:Results | Where-Object { $_.Level -eq 'FAIL' }).Count
$warns = @($script:Results | Where-Object { $_.Level -eq 'WARN' }).Count
Write-Host ''
Write-Host ("Summary: {0} FAIL, {1} WARN" -f $fails, $warns)

if ($fails -gt 0) { exit 1 }
if ($Strict -and $warns -gt 0) { exit 1 }
exit 0
