# Goes from a game disc image to a built game in one command. Double-click Setup.cmd in the repo root, or run:
#
#   powershell -ExecutionPolicy Bypass -File tools/setup.ps1 [-Iso <path to your .iso, or an extracted disc folder>]
#
# With no -Iso it asks for the disc image in a file dialog. Missing tools (Git, the Visual Studio 2022 Build Tools with
# CMake and Ninja, and LLVM) are installed with winget after one question. Each step is skipped when its output is
# already there, so rerunning after a failure carries on where it stopped.
#
#   -Yes             ask nothing: install what is missing and make the desktop shortcut
#   -NoShortcut      do not make the desktop shortcut
#   -AllowOtherDump  carry on when default.xbe is not the dump this project targets; expect it not to work
#
# UC2_LLVM names the bin folder of an LLVM elsewhere. Progress lines read "[n/7] What it's doing", and a failure ends
# with "Setup stopped: <why>" and exit code 1.
param([Alias("GameDir")][string]$Iso, [switch]$Yes, [switch]$NoShortcut, [switch]$AllowOtherDump)
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $false

$repo = Split-Path -Parent $PSScriptRoot
$sdk = Join-Path $repo "port\sdk"
$sdkUrl = "https://github.com/TGP482/XboxXBE-Recomp.git"
$sdkPin = "5584a2585cb705145a4bc7db589ed1d3153bd734"
$sdkPatch = Join-Path $repo "patches\xboxxbe-recomp-uc2.patch"
$llvmVersion = "23.1.7"   # what the project is built with; any later one is used if it is there already
$assets = Join-Path $repo "assets"
$xbe = Join-Path $assets "default.xbe"
$exePath = Join-Path $repo "port\out\build\release\ucc2_recomp.exe"
$expectedSha1 = "1f6e3417b6a912b5d3503593fd54d9b7a92c4bd0"
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"

$script:step = 0
function Step([string]$name) { $script:step++; Write-Host ""; Write-Host "[$script:step/7] $name" -ForegroundColor Cyan }
function Fail([string]$msg) { Write-Host ""; Write-Host "Setup stopped: $msg" -ForegroundColor Red; exit 1 }
function Run {
    $exe, $rest = $args
    & $exe @rest
    if ($LASTEXITCODE) { Fail "$(Split-Path -Leaf $exe) $rest exited with $LASTEXITCODE" }
}
# winget, or the installer it runs, exits 3010 or 1641 when the install worked but Windows must restart first.
$script:restart = $false
function Install {
    & winget install @args
    if ($LASTEXITCODE -eq 3010 -or $LASTEXITCODE -eq 1641) { $script:restart = $true }
    elseif ($LASTEXITCODE) { Fail "winget install $args exited with $LASTEXITCODE" }
}
# Windows PowerShell turns a native command's stderr into an error under "Stop", so cmd swallows it.
function Quiet([string]$line) { cmd /c "$line 2>nul" }
function Refresh-Path {
    $env:Path = [Environment]::GetEnvironmentVariable("Path", "Machine") + ";" +
                [Environment]::GetEnvironmentVariable("Path", "User")
}
function Ask([string]$question) {
    if ($Yes) { return $true }
    $a = Read-Host "$question [Y/n]"
    return ($a -eq "" -or $a -match "^[yY]")
}

# The bin folder of an LLVM new enough, from UC2_LLVM or where its installer puts it.
function Find-LLVM {
    foreach ($bin in $env:UC2_LLVM, (Join-Path $env:ProgramFiles "LLVM\bin")) {
        if (-not $bin -or -not (Test-Path (Join-Path $bin "clang++.exe")) -or -not (Test-Path (Join-Path $bin "lld-link.exe"))) { continue }
        $v = "$(& (Join-Path $bin 'clang++.exe') --version)"
        if ($v -match "clang version (\d+)" -and [int]$Matches[1] -ge [int]$llvmVersion.Split(".")[0]) { return $bin }
    }
    return $null
}
# Visual Studio 2022 with the C++ workload, preferred over a newer version as tools/build.cmd does.
function Find-VS {
    if (-not (Test-Path $vswhere)) { return $null }
    $req = @("-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
             "-property", "installationPath")
    $v = & $vswhere -version "[17.0,18.0)" @req
    if (-not $v) { $v = & $vswhere @req }
    return $v
}
function Has-CMakeNinja([string]$vs) {
    $found = Quiet "call `"$(Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat')`" >nul && where cmake && where ninja"
    return (("$found" -match "cmake") -and ("$found" -match "ninja"))
}

$started = Get-Date
Refresh-Path   # new shells can miss PATH entries added by recent installs

Step "Checking for Git, Visual Studio and LLVM"
$hasGit = [bool](Get-Command git -ErrorAction SilentlyContinue)
$vs = Find-VS
$llvm = Find-LLVM
$missing = @()
if (-not $hasGit) { $missing += "Git" }
if (-not $vs) { $missing += "Visual Studio 2022 Build Tools with C++, CMake and Ninja (about 6 GB)" }
if (-not $llvm) { $missing += "LLVM $llvmVersion (about 3 GB)" }
if ($vs -and -not (Has-CMakeNinja $vs)) {
    Fail ("Visual Studio at $vs has no CMake or Ninja. Open the Visual Studio Installer, choose Modify, and add " +
          "'C++ CMake tools for Windows'")
}
if ($missing) { $missing | ForEach-Object { Write-Host "missing: $_" } } else { Write-Host "all found" }

Step "Installing missing tools"
if (-not $missing) {
    Write-Host "nothing to install"
} else {
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
        Fail ("winget is not available to install $($missing -join ', '). Get winget as 'App Installer' from the " +
              "Microsoft Store, or install them yourself: https://git-scm.com, https://releases.llvm.org, and " +
              "https://visualstudio.microsoft.com/downloads/ (Build Tools, with the C++ workload)")
    }
    if (-not (Ask "Install $($missing -join ', ') with winget now? Windows will ask for permission")) {
        Fail "these are needed: $($missing -join ', ')"
    }
    $common = @("-e", "--accept-package-agreements", "--accept-source-agreements")
    if (-not $hasGit) { Install --id Git.Git --silent @common }
    if (-not $llvm) { Install --id LLVM.LLVM --version $llvmVersion --silent @common }
    if (-not $vs) {
        Write-Host "Visual Studio Build Tools take 10-20 minutes to install; its window shows progress"
        Install --id Microsoft.VisualStudio.2022.BuildTools @common --override `
            "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.CMake.Project --includeRecommended"
    }
    if ($script:restart) { Fail "the tools are installed, but Windows needs a restart. Restart, then run Setup.cmd again" }
    Refresh-Path
    if (-not (Get-Command git -ErrorAction SilentlyContinue)) { Fail "Git still not found after installing it. Open a new window and run setup again" }
    $llvm = Find-LLVM
    if (-not $llvm) { Fail "LLVM still not found after installing it. Open a new window and run setup again" }
    $vs = Find-VS
    if (-not $vs -or -not (Has-CMakeNinja $vs)) { Fail "Visual Studio Build Tools still not found after installing them. Restart Windows and run setup again" }
}
Write-Host "Visual Studio at $vs, LLVM at $llvm"

Step "Fetching the XboxXBE-Recomp toolkit"
if (Test-Path (Join-Path $sdk "cmake\XbeRecomp.cmake")) {
    Write-Host "already there"
} else {
    if (Test-Path $sdk) { Remove-Item -Recurse -Force $sdk }
    # the patch is applied byte for byte, so line endings stay as they are
    Run git -c core.autocrlf=false clone -q $sdkUrl $sdk
    Run git -C $sdk config core.autocrlf false
    Run git -C $sdk checkout -q $sdkPin
}
Push-Location $sdk
Quiet "git apply --reverse --check `"$sdkPatch`"" | Out-Null
if (-not $LASTEXITCODE) {
    Write-Host "patch already applied"
} elseif ("$(git rev-parse HEAD)" -eq $sdkPin -and -not (git status --porcelain)) {
    Run git apply $sdkPatch
    Write-Host "applied $(Split-Path -Leaf $sdkPatch)"
} else {
    Pop-Location
    Fail "port\sdk is another version or has changes of its own. Delete that folder and run setup again"
}
Pop-Location
# In a git checkout, turn on the pre-commit hook that keeps game data and keys out of commits.
if (Test-Path (Join-Path $repo ".git")) { Run git -C $repo config core.hooksPath .githooks }

Step "Extracting the game"
if (Test-Path $xbe) {
    Write-Host "assets\default.xbe already there"
} else {
    if (-not $Iso -and -not $Yes) {
        Add-Type -AssemblyName System.Windows.Forms
        $dlg = New-Object System.Windows.Forms.OpenFileDialog
        $dlg.Title = "Choose your Unreal Championship 2 disc image"
        $dlg.Filter = "Xbox disc image (*.iso)|*.iso|All files (*.*)|*.*"
        if ($dlg.ShowDialog() -eq "OK") { $Iso = $dlg.FileName }
    }
    if (-not $Iso) { Fail "no game chosen. Run setup again and choose your .iso, or pass -Iso <path>" }
    # -LiteralPath throughout: disc image names often have [brackets], which Test-Path reads as wildcards.
    if (-not (Test-Path -LiteralPath $Iso)) { Fail "$Iso does not exist" }
    if (Test-Path -LiteralPath $Iso -PathType Container) {
        if (-not (Test-Path -LiteralPath (Join-Path $Iso "default.xbe"))) { Fail "$Iso has no default.xbe. Choose the disc image or the folder it was extracted to" }
        Write-Host "copying $Iso"
        New-Item -ItemType Directory -Force $assets | Out-Null
        Get-ChildItem -LiteralPath $Iso | Copy-Item -Destination $assets -Recurse -Force
    } else {
        Write-Host "extracting $Iso"
        & (Join-Path $PSScriptRoot "extract_xiso.ps1") -Iso $Iso -Out $assets | Select-Object -Last 1
        if (-not (Test-Path $xbe)) { Fail "no default.xbe in $Iso. Is it an Xbox disc image?" }
    }
}

Step "Checking the dump"
$stream = [IO.File]::OpenRead($xbe)
$sha1 = -join ([Security.Cryptography.SHA1]::Create().ComputeHash($stream) | ForEach-Object { $_.ToString("x2") })
$stream.Dispose()
if ($sha1 -ne $expectedSha1) {
    $msg = "default.xbe has SHA-1 $sha1, not $expectedSha1. This project's hooks are for that exact release"
    if (-not $AllowOtherDump) { Fail "$msg. Pass -AllowOtherDump to try anyway." }
    Write-Host "warning: $msg" -ForegroundColor Yellow
}

# the build reads the game from port\assets
$link = Join-Path $repo "port\assets"
if (-not (Test-Path $link)) { New-Item -ItemType Junction -Path $link -Target $assets | Out-Null }

Step "Recompiling and building (10-20 minutes the first time)"
$log = Join-Path $repo "build\build.log"
$env:UC2_LLVM = $llvm
cmd /c "`"$(Join-Path $PSScriptRoot 'build.cmd')`""
if (-not (Test-Path $log)) { Fail "the build did not start; run tools\build.cmd by hand to see why" }
# A failed build can report a negative code (BUILD_EXIT=-1).
$m = Select-String -Path $log -Pattern "BUILD_EXIT=(-?\d+)" | Select-Object -Last 1
$exit = if ($m) { $m.Matches[0].Groups[1].Value } else { "none" }
if ($exit -ne "0" -or -not (Test-Path $exePath)) {
    Get-Content $log -Tail 20
    Fail "the build failed; the full log is build\build.log"
}

if (-not $NoShortcut -and (Ask "Put a shortcut to the game on the desktop?")) {
    $lnk = (New-Object -ComObject WScript.Shell).CreateShortcut(
        (Join-Path ([Environment]::GetFolderPath("Desktop")) "Unreal Championship 2.lnk"))
    $lnk.TargetPath = $exePath
    $lnk.WorkingDirectory = Split-Path -Parent $exePath
    $lnk.IconLocation = "$exePath,0"
    $lnk.Save()
    Write-Host "made the desktop shortcut"
}

$mins = [int]((Get-Date) - $started).TotalMinutes
Write-Host ""
Write-Host "Done in $mins min. Play with Play.cmd in this folder, or the desktop shortcut." -ForegroundColor Green
