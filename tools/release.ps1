# Builds a release zip from an already built game, checks it, and writes its SHA-256 beside it.
#
#   powershell -File tools/release.ps1 v0.5.0            build build/release/UC2Recomp-v0.5.0-Windows-x64.zip (+ .sha256)
#   powershell -File tools/release.ps1 v0.5.0 -Upload    also make a draft GitHub release with both files attached
#   powershell -File tools/release.ps1 v0.5.0 -Schema <file>   also validate recomplauncher.json against a downloaded
#                                                        copy of RecompLauncher's schema (needs Python's jsonschema)
#
# The zip holds what a player needs: the exe, README, LICENSE, the licence notices for the toolkit (MIT, with xemu
# parts under LGPL-2.1-or-later) and for tools/xboxkrnl.exe.def (CC0), and recomplauncher.json, RecompLauncher's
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
$toolkit = Join-Path $repo "third_party\xboxrecomp"
$exe = Join-Path $repo "build\game\ucc2_recomp.exe"
$name = "UC2Recomp-$Version-Windows-x64"
$out = Join-Path $repo "build\release"
$stage = Join-Path $out $name
$zip = Join-Path $out "$name.zip"
$notes = Join-Path $repo "docs\release-notes\$Version.md"

if (-not (Test-Path $exe)) { Fail "no built game at build\game\ucc2_recomp.exe: run tools\build.cmd first" }

# The exe's own version, as the build stamped it (tools/version.cmake). A mismatch is allowed, for test zips, but said.
$versionHeader = Join-Path $repo "build\game\version\version.h"
if (Test-Path $versionHeader) {
    $built = [regex]::Match((Get-Content -Raw $versionHeader), 'UCC2_VERSION "([^"]*)"').Groups[1].Value
    if ($built -ne $Version) { Write-Warning "the exe was built as '$built', not '$Version': build at the release tag for a real release" }
}

# Source in the repo -> name in the zip. Nothing may come from the disc or from the generated code.
$files = [ordered]@{
    "build\game\ucc2_recomp.exe"       = "ucc2_recomp.exe"
    "README.md"                        = "README.md"
    "LICENSE"                          = "LICENSE"
    "third_party\xboxrecomp\LICENSE"   = "licenses\xboxrecomp-LICENSE.txt"
    "third_party\xboxrecomp\NOTICE"    = "licenses\xboxrecomp-NOTICE.txt"
    "third_party\xboxrecomp\LICENSES\LGPL-2.1.txt" = "licenses\LGPL-2.1.txt"
    "recomplauncher.json"              = "recomplauncher.json"
}
foreach ($src in $files.Keys) {
    $rel = $src.Replace('\', '/')
    if ($rel -match '^(assets|src/recomp/gen)/') { Fail "$rel is game data or generated code" }
    if (-not (Test-Path (Join-Path $repo $src))) { Fail "$rel is missing" }
}

# Where the LGPL code's source is: this repo at the tag, the pinned toolkit commit, and the patches applied to it.
$origin = (git -C $repo remote get-url origin).Trim() -replace '\.git$', ''
$pin = (git -C $repo ls-tree HEAD third_party/xboxrecomp).Split()[2]
$notice = @"
Unreal Championship 2 recompilation $Version
============================================

Contains no game data. You need your own copy of the game; see README.md.

This program (ucc2_recomp.exe) is MIT licensed; see LICENSE.

It is built on xboxrecomp (https://github.com/sp00nznet/xboxrecomp), MIT licensed, which includes parts of xemu
(https://github.com/xemu-project/xemu) under the GNU Lesser General Public License, version 2.1 or later. See
licenses/xboxrecomp-LICENSE.txt, licenses/xboxrecomp-NOTICE.txt for which files and whose copyright, and
licenses/LGPL-2.1.txt for the licence. The patches this project applies to xboxrecomp fall under its licences: the
hunks for its src/apu/ files change xemu code and are LGPL-2.1-or-later, the rest MIT.

The complete source, from which you can rebuild and relink this program with a modified version of the LGPL parts:
  $origin/tree/$Version
  xboxrecomp at commit $pin, with the patches in patches/ applied
Setup.cmd in that source does the whole build. The translated game code is not in the source, as it is made from
the game: Setup.cmd makes it from your own copy of the disc, the same copy this program needs to run.

The kernel import table, tools/xboxkrnl.exe.def, is CC0-1.0, (c) 2017 Stefan Schmidt
(https://creativecommons.org/publicdomain/zero/1.0/).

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
