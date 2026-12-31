# Builds Tom Clancy's H.A.W.X on this PC from your own disc image and title update. Nothing is uploaded.
[CmdletBinding()]
param(
    [string]$Disc,          # your disc: the .iso file, or the SVOD header file beside its .data folder
    [string]$Update,        # Title Update #1: the package file, or the ZIP holding it
    [string]$SdkZip,
    [string]$InstallRoot,   # where to build; default: Installed, next to this package
    [ValidateRange(0,4)][int]$Jobs = 0
)
$ErrorActionPreference = 'Stop'
$package = Split-Path $PSScriptRoot -Parent
$version = '0.1.0'
$install = if ($InstallRoot) { [IO.Path]::GetFullPath($InstallRoot) } else { Join-Path $package 'Installed' }
$sdkUrl = 'https://github.com/rexglue/rexglue-sdk/releases/download/v0.16.0/rexglue-sdk-0.16.0-win-amd64.zip'
$sdkSha = '1156440A4F7B765B6B2542B4FCCDF530103ECA9FFC0C89E8CE92D188CF0E5577'
# Europe/USA disc (En,Fr,De,Es,It) with Title Update 1.
$discXex = '53A55FD1FC20059EFB4696372E29962A0075F243BE72E0E269BDA65E41EB6F58'
$patchXex = '5CE89BD4BDCFE4EA659FD8B1F2C86E4B6E938518C5BDD38A1C06C1F8BFC35C6E'

function Invoke-Step([string]$What, [string]$Program, [string[]]$Arguments) {
    Write-Host "== $What"
    # Tools print normal messages on stderr; only the exit code means failure.
    $ErrorActionPreference = 'Continue'
    & $Program @Arguments
    if ($LASTEXITCODE) { throw "$What failed (exit $LASTEXITCODE)." }
}
function Select-InputFile([string]$Title, [string]$Filter) {
    Add-Type -AssemblyName System.Windows.Forms
    $pick = New-Object System.Windows.Forms.OpenFileDialog
    $pick.Title = $Title
    $pick.Filter = $Filter
    if ($pick.ShowDialog() -ne 'OK') { throw 'Nothing was selected.' }
    $pick.FileName
}
function Remove-Own([string]$Name) {
    $path = Join-Path $install $Name
    if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Recurse -Force }
}

$ready = Join-Path $install 'install-ready.txt'
if ((Test-Path -LiteralPath $ready) -and (Get-Content -LiteralPath $ready -Raw).Trim() -eq $version) {
    Write-Host "H.A.W.X $version is already set up in $install."
    return
}

# 1. Build tools
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path -LiteralPath $vswhere)) { throw 'Install Visual Studio Build Tools with "Desktop development with C++", then run Setup again.' }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ build tools were not found.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ninja = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'
$clang = @("$env:ProgramFiles\LLVM\bin\clang++.exe", (Join-Path $vs 'VC\Tools\Llvm\x64\bin\clang++.exe')) |
    Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
foreach ($tool in @($cmake, $ninja, $clang)) {
    if (!$tool -or !(Test-Path -LiteralPath $tool)) { throw 'CMake, Ninja and Clang are required (add them in the Visual Studio installer, or install LLVM).' }
}

# 2. Your files. An update reuses the game already copied here.
$game = Join-Path $install 'game'
$patch = Join-Path $install 'update'
$haveGame = (Test-Path -LiteralPath (Join-Path $game 'default.xexp')) -and (Test-Path -LiteralPath (Join-Path $patch 'default.xexp'))
if (!$haveGame) {
    if (!$Disc) { $Disc = Select-InputFile 'Select your H.A.W.X disc: the .iso, or the SVOD header file' 'Disc image or SVOD header|*' }
    if (!$Update) { $Update = Select-InputFile 'Select Title Update #1 for H.A.W.X (the package, or its ZIP)' 'All files|*.*' }
    foreach ($file in $Disc, $Update) { if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "File not found: $file" } }
    $Disc = [IO.Path]::GetFullPath($Disc)
    $Update = [IO.Path]::GetFullPath($Update)
    $free = (Get-PSDrive -Name ([IO.Path]::GetPathRoot($install).Substring(0, 1))).Free / 1GB
    if ($free -lt 15) { throw ('Setup needs about 15 GB free on this drive; {0:N0} GB is free.' -f $free) }
}

# 3. ReXGlue 0.16.0 SDK (downloaded once, always checked against the pinned hash)
if (!$SdkZip) { $SdkZip = Join-Path $package 'rexglue-sdk-0.16.0-win-amd64.zip' }
if (!(Test-Path -LiteralPath $SdkZip)) {
    Write-Host '== Downloading the official ReXGlue 0.16.0 SDK (116 MB)'
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $ProgressPreference = 'SilentlyContinue'
    Invoke-WebRequest -UseBasicParsing -Uri $sdkUrl -OutFile "$SdkZip.part"
    Move-Item -LiteralPath "$SdkZip.part" -Destination $SdkZip
}
if ((Get-FileHash -LiteralPath $SdkZip).Hash -ne $sdkSha) { throw 'That is not the official ReXGlue 0.16.0 Windows SDK ZIP.' }

New-Item -ItemType Directory -Force -Path $install | Out-Null
Remove-Item -LiteralPath $ready -ErrorAction SilentlyContinue
foreach ($name in 'sdk', 'port', 'obj', 'extract') { Remove-Own $name }
Write-Host '== Unpacking the SDK'
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory($SdkZip, (Join-Path $install 'sdk'))
$sdk = Join-Path $install 'sdk\win-amd64'
$rexglue = Join-Path $sdk 'bin\rexglue.exe'

# 4. Copy the game out of the disc, and the update out of its package. Your files are not changed.
if (!$haveGame) {
    Remove-Own 'game'
    Remove-Own 'update'
    Invoke-Step 'Reading your disc (this can take a while)' $rexglue @('vfs', 'dump', $Disc, $game)
    $xex = Join-Path $game 'default.xex'
    if (!(Test-Path -LiteralPath $xex) -or (Get-FileHash -LiteralPath $xex).Hash -ne $discXex) {
        Remove-Own 'game'
        throw 'That disc is not the supported version of H.A.W.X.'
    }
    $package1 = $Update
    if ([IO.Path]::GetExtension($Update) -eq '.zip') {
        $unzipped = Join-Path $install 'extract'
        [IO.Compression.ZipFile]::ExtractToDirectory($Update, $unzipped)
        $found = @(Get-ChildItem -LiteralPath $unzipped -Recurse -File)
        if ($found.Count -ne 1) { throw 'That ZIP does not hold a single title update package.' }
        $package1 = $found[0].FullName
    }
    Invoke-Step 'Unpacking your title update' $rexglue @('vfs', 'dump', $package1, $patch)
    $xexp = Join-Path $patch 'default.xexp'
    if (!(Test-Path -LiteralPath $xexp) -or (Get-FileHash -LiteralPath $xexp).Hash -ne $patchXex) {
        Remove-Own 'update'
        throw 'That is not Title Update #1 for this disc.'
    }
    Copy-Item -LiteralPath (Get-ChildItem -LiteralPath $patch -File -Filter *.xexp).FullName -Destination $game -Force
    Remove-Own 'extract'
    # The console's own system update on the disc is never used.
    Remove-Own 'game\$SystemUpdate'
}
Write-Host '== Game verified'
# RecompLauncher shows the game's own achievements from this.
$metadata = Join-Path $install 'metadata'
if (!(Test-Path -LiteralPath (Join-Path $metadata 'achievements.toml'))) {
    Invoke-Step 'Reading the achievements' $rexglue @('init', 'achievements', (Join-Path $game 'default.xex'), '--output-dir', $metadata)
}
Copy-Item -LiteralPath (Join-Path $package 'port') -Destination (Join-Path $install 'port') -Recurse

# 5. Translate and compile
$env:PATH = "$(Split-Path $vswhere);$env:PATH"  # vcvars64 looks for vswhere
$ErrorActionPreference = 'Continue'
$environment = cmd.exe /d /c "`"$(Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat')`" >nul && set"
$ErrorActionPreference = 'Stop'
if (!($environment -match '^INCLUDE=')) { throw 'The Visual Studio build environment could not be loaded.' }
foreach ($line in $environment) { if ($line -match '^([^=]+)=(.*)$') { Set-Item -Path "Env:$($Matches[1])" -Value $Matches[2] } }
foreach ($name in 'REXSDK_DIR', 'rexglue_DIR', 'CMAKE_TOOLCHAIN_FILE', 'SDL3_DIR') { Remove-Item "Env:$name" -ErrorAction SilentlyContinue }
if (!$Jobs) {
    $freeGB = (Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB
    $Jobs = [int][Math]::Max(1, [Math]::Min(4, [Math]::Floor(($freeGB - 4) / 2.5)))
}
$sdkArg = $sdk.Replace('\', '/')
$obj = Join-Path $install 'obj'
Push-Location (Join-Path $install 'port')
try { Invoke-Step 'Translating the game code' $rexglue @('codegen', 'hawx_manifest.toml') } finally { Pop-Location }
Invoke-Step 'Preparing the build' $cmake @('-S', (Join-Path $install 'port'), '-B', $obj, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
    "-DCMAKE_MAKE_PROGRAM=$ninja", "-DCMAKE_CXX_COMPILER=$($clang.Replace('\','/'))", "-DCMAKE_PREFIX_PATH=$sdkArg")
Invoke-Step "Compiling H.A.W.X with $Jobs job(s); this may take a couple minutes" $cmake @('--build', $obj, '--target', 'hawx', '--parallel', "$Jobs")

$app = Join-Path $install 'app'
if (Test-Path -LiteralPath $app) {
    # Keep the last build until the next update, as a way back.
    Remove-Own 'app.previous'
    Move-Item -LiteralPath $app -Destination "$app.previous"
}
New-Item -ItemType Directory -Force -Path $app, (Join-Path $install 'data') | Out-Null
Get-ChildItem -LiteralPath $obj -File | Where-Object Extension -In '.exe', '.dll' | Copy-Item -Destination $app
Copy-Item -LiteralPath (Join-Path $obj 'rexglue_guide_assets') -Destination $app -Recurse
if (!(Test-Path -LiteralPath (Join-Path $app 'hawx.exe'))) { throw 'The build finished without hawx.exe.' }
Set-Content -LiteralPath $ready -Value $version
Write-Host ''
Write-Host "H.A.W.X $version is ready."
