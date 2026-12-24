# Builds a release zip from an already built game, checks it, and writes its SHA-256 beside it.
#
#   powershell -File tools/release.ps1 v0.5.0            build build/release/UC2Recomp-v0.5.0-Windows-x64.zip (+ .sha256)
#   powershell -File tools/release.ps1 v0.5.0 -Upload    also make a draft GitHub release with both files attached
#   powershell -File tools/release.ps1 v0.5.0 -Schema <file>   also validate recomplauncher.json against a downloaded
#                                                        copy of RecompLauncher's schema (needs Python's jsonschema)
#
# The zip holds what a player needs: the exe, the DLL with the translated code, README, LICENSE, the licence notices for
# the toolkit and the libraries built in, and recomplauncher.json, RecompLauncher's
# manifest (#45), which the launcher reads from the top of the zip; check_release.py checks it too.
# Before zipping, tools/check_release.py checks every file for the local default.xbe's certificate keys and for
# copies of disc files, and that the exe needs no Visual C++ runtime DLL, so a release machine needs assets/ as setup
# left it. The exe checks the player's disc against the default.xbe it was built from (tools/xbe_digests.cmake), so
# build from the USA/Europe disc that setup checks. CI cannot build the game, so this runs
# on a machine that has built it; build at the release tag first, so the exe reports the same version.
param(
    [Parameter(Mandatory = $true, Position = 0)][string]$Version,
    [switch]$Upload,
    [string]$Schema
)
$ErrorActionPreference = "Stop"

function Fail($message) {
    Write-Host "release: $message" -ForegroundColor Red
    exit 1
}

if ($Version -notmatch '^v\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$') { Fail "version '$Version' is not like v1.2.0 or v1.2.0-rc1" }

$repo = Split-Path -Parent $PSScriptRoot
$built = "port\out\build\release"
$exe = Join-Path $repo "$built\ucc2_recomp.exe"
$name = "UC2Recomp-$Version-Windows-x64"
$out = Join-Path $repo "build\release"
$stage = Join-Path $out $name
$zip = Join-Path $out "$name.zip"
$notes = Join-Path $repo "docs\release-notes\$Version.md"

if (-not (Test-Path $exe)) { Fail "no built game at ${exe}: run port/build.sh first" }

# The exe's own version, as the build stamped it (tools/version.cmake). A mismatch is allowed, for test zips, but said.
$versionHeader = Join-Path $repo "$built\info\version.h"
if (Test-Path $versionHeader) {
    $stamp = [regex]::Match((Get-Content -Raw $versionHeader), 'UCC2_VERSION "([^"]*)"').Groups[1].Value
    if ($stamp -ne $Version) { Write-Warning "the exe was built as '$stamp', not '$Version': build at the release tag for a real release" }
}

# Source in the repo -> name in the zip. Nothing may come from the disc or from the generated code.
$files = [ordered]@{
    "$built\ucc2_recomp.exe"          = "ucc2_recomp.exe"
    "$built\ucc2_recomp.dll"          = "ucc2_recomp.dll"
    "port\shaders.list"               = "shaders.list"    # recorded with port/tools/setups.py, never in git
    "README.md"                        = "README.md"
    "LICENSE"                          = "LICENSE"
    "port\THIRD_PARTY.txt"             = "licenses\XboxXBE-Recomp.txt"
    "port\sdk\THIRD_PARTY.txt"         = "licenses\libraries.txt"
    "recomplauncher.json"              = "recomplauncher.json"
}
foreach ($src in $files.Keys) {
    $rel = $src.Replace('\', '/')
    if ($rel -match '(^|/)(assets|generated)/') { Fail "$rel is game data or generated code" }
    if (-not (Test-Path (Join-Path $repo $src))) { Fail "$rel is missing" }
}

$origin = (git -C $repo remote get-url origin).Trim() -replace '\.git$', ''
$notice = @"
Unreal Championship 2 recompilation $Version
============================================

Contains no game data. You need your own copy of the game; see README.md.

This program is MIT licensed; see LICENSE. Its source: $origin/tree/$Version

It is built on XboxXBE-Recomp (https://github.com/TGP482/XboxXBE-Recomp) and has parts adapted from
BLACK-XBERecomp by the same author, both MIT licensed; see licenses/XboxXBE-Recomp.txt. The libraries built into it
(toml++, Dear ImGui, SDL) are in licenses/libraries.txt, which also covers the DirectX Shader Compiler; this release
does not include that one.

Unreal Championship 2 and Unreal are trademarks of Epic Games; Xbox is a trademark of Microsoft.
"@

if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
if (Test-Path $zip) { Remove-Item -Force $zip }
New-Item -ItemType Directory -Force (Join-Path $stage "licenses") | Out-Null
foreach ($src in $files.Keys) {
    Copy-Item (Join-Path $repo $src) (Join-Path $stage $files[$src])
}
[IO.File]::WriteAllText((Join-Path $stage "NOTICES.txt"), $notice.Replace("`r`n", "`n").Replace("`n", "`r`n"))

$checkArgs = @($stage)
if ($Schema) { $checkArgs += @("--schema", (Resolve-Path $Schema).Path) }
& python -I (Join-Path $PSScriptRoot "check_release.py") @checkArgs
if ($LASTEXITCODE -ne 0) {
    Remove-Item -Recurse -Force $stage
    Fail "the staged files failed the check; nothing was zipped"
}

# Entry by entry, with / in the names: Windows PowerShell's ZipFile.CreateFromDirectory writes licenses\x.txt, which
# unzip, macOS and some launchers take as one file name with a backslash in it.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($file in Get-ChildItem -Recurse -File $stage) {
        $entry = $file.FullName.Substring($stage.Length + 1).Replace('\', '/')
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $entry,
            [IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
} finally {
    $archive.Dispose()
}
Remove-Item -Recurse -Force $stage

# The format sha256sum -c reads: "<hash>  <file name>".
Copy-Item (Join-Path $repo "$built\ucc2_recomp.pdb") (Join-Path $out "$name.pdb")  # reads its crash dumps; never uploaded
$hash = (Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
[IO.File]::WriteAllText("$zip.sha256", "$hash  $name.zip`n")
$mb = [math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host "release: $zip ($mb MB)"
Write-Host "release: sha256 $hash"

if ($Upload) {
    if (-not (Test-Path $notes)) { Fail "no release notes at docs\release-notes\$Version.md" }
    git -C $repo rev-parse -q --verify "refs/tags/$Version" | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail "no tag ${Version}: tag the release commit and push the tag first" }
    & gh release create $Version $zip "$zip.sha256" --draft --verify-tag --title $Version --notes-file $notes
    if ($LASTEXITCODE -ne 0) { Fail "gh release create failed" }
    Write-Host "release: draft $Version made; look it over on GitHub, then publish it"
}
