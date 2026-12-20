# Builds the game for this PC from your copy of its installer: compiles our
# program, takes the game's files out of the installer and puts both in
# build\AceSpeeder. Started by build.cmd:
#
#   build.cmd [-Bank <file.dls or file.sf2>] [-Android [-Font <arialb32.exe>]]
#     [acespeeder.exe]
#
# The installer is originals\acespeeder.exe unless you name another place.
# What the build needs (a compiler, CMake and Ninja, about 235 MB) it
# downloads once into .cache here and checks; nothing is installed in
# Windows. The music plays with Windows' own sounds, as in the original, or
# with those of the bank you name, and the words are drawn with Windows' own
# Arial Black.
#
# With -Android it makes the app for Android phones and tablets instead,
# build\AceSpeeder.apk, and puts it on those that are connected. Google's
# tools for that are about 1 GB to download. Arial Black comes from
# Microsoft's free package, downloaded or yours (-Font or
# originals\arialb32.exe). It shows you the license of both first.
param(
  [string]$Installer = "",
  [string]$Bank = "$env:SystemRoot\System32\drivers\gm.dls",
  [switch]$Android,
  [string]$Font = ""
)
$ErrorActionPreference = "Stop"
# Windows PowerShell draws a slow picture of every download otherwise.
$ProgressPreference = "SilentlyContinue"

$CMAKE_NAME = "cmake-4.5.2-windows-x86_64"
$CMAKE_URL = "https://github.com/Kitware/CMake/releases/download/v4.5.2/$CMAKE_NAME.zip"
$CMAKE_SHA256 = "146cb18047db605762c0ac1297fc52236d6d03ac0b866a40bbd680534d96d01d"
$NINJA_NAME = "ninja-1.13.2"
$NINJA_URL = "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip"
$NINJA_SHA256 = "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65"

$FONT_URL = "https://downloads.sourceforge.net/corefonts/arialb32.exe"
$FONT_CACHE = ".cache\downloads\arialb32.exe"

function Stop-Build([string]$Reason) {
  Write-Host "build: $Reason" -ForegroundColor Red
  exit 1
}

# Runs a program and stops the build when it fails.
function Invoke-Tool([string]$Program, [string[]]$Arguments) {
  & $Program @Arguments
  if ($LASTEXITCODE -ne 0) {
    Stop-Build "$(Split-Path -Leaf $Program) failed; what it said is above"
  }
}

# A path as the player typed it, from the folder they were in.
function Resolve-Typed([string]$Path) {
  $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path)
}

# Downloads a pinned archive, checks it and unpacks it into $tools.
function Get-Tool([string]$Name, [string]$Url, [string]$Sha256) {
  $folder = Join-Path $tools $Name
  if (Test-Path $folder) { return }
  Write-Host "Getting $Name"
  New-Item -ItemType Directory -Force $tools | Out-Null
  $archive = Join-Path $tools "$Name.zip"
  & "$env:SystemRoot\System32\curl.exe" -fsSL --proto "=https" -o $archive $Url
  if ($LASTEXITCODE -ne 0) {
    Stop-Build "$Name could not be downloaded; run this again later"
  }
  if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $Sha256) {
    Remove-Item $archive
    Stop-Build "the download of $Name is damaged; run this again"
  }
  $new = "$folder.new"
  if (Test-Path $new) { Remove-Item -Recurse -Force $new }
  New-Item -ItemType Directory $new | Out-Null
  Invoke-Tool "$env:SystemRoot\System32\tar.exe" @("-xf", $archive, "-C", $new)
  Remove-Item $archive
  Move-Item $new $folder
}

# Google's tools stay for the next run, and so does the yes to their license,
# which is between the player and Google.
function Add-AndroidTools {
  $accepted = ".cache\tools\android\license-accepted"
  if (-not (Test-Path $accepted)) {
    Invoke-Tool $cmake @("-P", "cmake/ShowAndroidLicense.cmake")
    Write-Host ""
    Write-Host "It is also at https://developer.android.com/studio/terms."
    $answer = Read-Host "Do you accept this license? Type yes to get Google's tools"
    if ($answer -ne "yes") {
      Stop-Build "the app for Android can't be made without Google's tools"
    }
    New-Item -ItemType File -Force $accepted | Out-Null
  }
  Invoke-Tool $cmake @("-P", "cmake/AndroidTools.cmake")
}

# The font's license is between the player and Microsoft, so the player has
# to say yes to it; nothing is assumed.
function Add-Font([string]$Package) {
  if (Test-Path "$data\fonts\AriBlk.TTF") {
    Write-Host "The font is already there; you accepted its license before."
    return
  }
  if (-not $Package -and (Test-Path "originals\arialb32.exe")) {
    $Package = "originals\arialb32.exe"
  } elseif (-not $Package) {
    $Package = $FONT_CACHE
    if (-not (Test-Path $Package)) {
      New-Item -ItemType Directory -Force (Split-Path $Package) | Out-Null
      & "$env:SystemRoot\System32\curl.exe" -fsSL --proto "=https" -o "$Package.part" $FONT_URL
      if ($LASTEXITCODE -ne 0) {
        Stop-Build "the font could not be downloaded; run this again later"
      }
      Move-Item "$Package.part" $Package
    }
  }
  & $extract --font-license $Package | Out-Host
  if ($LASTEXITCODE -ne 0) {
    # A damaged download must not stay in the way of the next run.
    if ($Package -eq $FONT_CACHE) { Remove-Item $Package }
    Stop-Build "the font's package can't be read; run this again"
  }
  $answer = Read-Host "Do you accept this license? Type yes to add the font"
  if ($answer -ne "yes") {
    Stop-Build "Android has no Arial Black of its own: run this again and accept its license"
  }
  Invoke-Tool $extract @("--font", $Package, $data)
  Write-Host "The font was added."
}

if (-not [Environment]::Is64BitOperatingSystem) {
  Stop-Build "the game needs a 64-bit Windows 10 or 11"
}
# CMake takes these two for a pattern and finds nothing.
if ($PSScriptRoot -match "[\[\]]") {
  Stop-Build "the game can't be built in a folder with [ or ] in its name: $PSScriptRoot"
}
if ($Installer) { $Installer = Resolve-Typed $Installer }
if ($Font) { $Font = Resolve-Typed $Font }
$Bank = Resolve-Typed $Bank
if ($PSBoundParameters.ContainsKey("Bank") -and
    -not (Test-Path -LiteralPath $Bank -PathType Leaf)) {
  Stop-Build "there is no sound bank at $Bank"
}
Set-Location -LiteralPath $PSScriptRoot
if (-not $Installer) {
  $Installer = Join-Path $PSScriptRoot "originals\acespeeder.exe"
}
if (-not (Test-Path -LiteralPath $Installer -PathType Leaf)) {
  Stop-Build "put your copy of the game's installer at $Installer"
}

Write-Host "== What the build needs"
$tools = ".cache\tools"
Get-Tool $CMAKE_NAME $CMAKE_URL $CMAKE_SHA256
Get-Tool $NINJA_NAME $NINJA_URL $NINJA_SHA256
$cmake = ".\$tools\$CMAKE_NAME\$CMAKE_NAME\bin\cmake.exe"
$env:Path = "$PSScriptRoot\$tools\$NINJA_NAME;$env:Path"

# The player's data and icon stay for the next run, as on a Mac.
$data = "build\data"
$icon = "build\AceSpeeder.ico"
$output = "build\AceSpeeder"
$built = "build\windows-release"
if ($Android) {
  $icon = "build\AndroidIcon\res"
  Add-AndroidTools
}

Write-Host "== Building the game"
if (-not (Test-Path "$built\CMakeCache.txt")) {
  Write-Host "This first time it gets a compiler (180 MB) and tries it out: some minutes"
  Write-Host "in which little is shown. Warnings about symbolic links do no harm."
}
Invoke-Tool $cmake @("--preset", "windows-release", "--log-level=WARNING")
Invoke-Tool $cmake @("--build", "--preset", "windows-release", "--target", "ace_extract")
$extract = ".\$built\ace_extract.exe"

Write-Host "== Taking the game's files out of your installer"
Invoke-Tool $extract @($Installer, $data)
Invoke-Tool $extract @("--icon", $Installer, $icon)

Write-Host "== The music's sounds"
if (Test-Path -LiteralPath $Bank -PathType Leaf) {
  Invoke-Tool $extract @("--bank", $Bank, $data)
  Write-Host "The music plays with the sounds of $Bank."
} elseif (Test-Path "$data\bank\bank.*") {
  Write-Host "The music plays with the sounds of the bank you named before."
} else {
  Write-Host "There is no sound bank at ${Bank}: the game has no music. Name another with -Bank."
}

if ($Android) {
  Write-Host "== The font"
  Add-Font $Font
  Write-Host "== The Android app"
  Invoke-Tool $cmake @("--preset", "android-release", "--log-level=WARNING")
  Invoke-Tool $cmake @("--build", "--preset", "android-release", "--target", "AceSpeeder")
  Copy-Item "build\android-release\AceSpeeder.apk" "build\AceSpeeder.apk" -Force
  Write-Host ""
  Write-Host "Done: build\AceSpeeder.apk."
  Invoke-Tool $cmake @("-DAPP=build/AceSpeeder.apk", "-P", "cmake/PutOnPhones.cmake")
  exit 0
}

# Again, now with the icon.
Write-Host "== The program"
Invoke-Tool $cmake @("--preset", "windows-release", "--log-level=WARNING", "-DACE_ICON=$icon")
Invoke-Tool $cmake @("--build", "--preset", "windows-release", "--target", "acespeeder")

New-Item -ItemType Directory -Force $output | Out-Null
try {
  Copy-Item "$built\AceSpeeder.exe" "$output\AceSpeeder.exe" -Force
  if (Test-Path "$output\data") { Remove-Item -Recurse -Force "$output\data" }
  Copy-Item -Recurse $data "$output\data"
} catch {
  Stop-Build "the game could not be put in ${output}: is it still running?"
}

Write-Host ""
Write-Host "Done: $output\AceSpeeder.exe. You can move the folder $output wherever you like."
