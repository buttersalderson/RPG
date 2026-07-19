[CmdletBinding()]
param(
    [string]$QtRoot,
    [string]$MinGwRoot,
    [string]$PackageName = "GauleyKoByatha-Windows-x64"
)

$ErrorActionPreference = "Stop"
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

if (-not $QtRoot) {
    if ($env:QTDIR -and (Test-Path -LiteralPath (Join-Path $env:QTDIR "bin\windeployqt.exe"))) {
        $QtRoot = $env:QTDIR
    } else {
        $QtRoot = Get-ChildItem -Path "C:\Qt" -Directory -ErrorAction SilentlyContinue |
            ForEach-Object { Join-Path $_.FullName "mingw_64" } |
            Where-Object { Test-Path -LiteralPath (Join-Path $_ "bin\windeployqt.exe") } |
            Sort-Object -Descending |
            Select-Object -First 1
    }
}

if (-not $MinGwRoot) {
    $MinGwRoot = Get-ChildItem -Path "C:\Qt\Tools" -Directory -Filter "mingw*_64" -ErrorAction SilentlyContinue |
        Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "bin\g++.exe") } |
        Sort-Object Name -Descending |
        Select-Object -ExpandProperty FullName -First 1
}

$deployQt = if ($QtRoot) { Join-Path $QtRoot "bin\windeployqt.exe" } else { $null }
$compiler = if ($MinGwRoot) { Join-Path $MinGwRoot "bin\g++.exe" } else { $null }
$makeProgram = if ($MinGwRoot) { Join-Path $MinGwRoot "bin\mingw32-make.exe" } else { $null }
if (-not $deployQt -or -not (Test-Path -LiteralPath $deployQt)) {
    throw "Qt's windeployqt.exe was not found. Pass -QtRoot C:\path\to\Qt\mingw_64."
}
if (-not $compiler -or -not (Test-Path -LiteralPath $compiler)) {
    throw "The MinGW compiler was not found. Pass -MinGwRoot C:\path\to\Qt\Tools\mingw*_64."
}
if (-not $makeProgram -or -not (Test-Path -LiteralPath $makeProgram)) {
    throw "mingw32-make.exe was not found beside the selected MinGW compiler."
}

$buildDir = Join-Path $projectRoot "build\package-release"
$distRoot = Join-Path $projectRoot "dist"
$packageDir = Join-Path $distRoot $PackageName
$zipPath = Join-Path $distRoot "$PackageName.zip"

if (Test-Path -LiteralPath $buildDir) { Remove-Item -LiteralPath $buildDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $buildDir, $distRoot | Out-Null
if (Test-Path -LiteralPath $packageDir) { Remove-Item -LiteralPath $packageDir -Recurse -Force }
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }

& cmake -S $projectRoot -B $buildDir -G "MinGW Makefiles" `
    -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_PREFIX_PATH=$QtRoot" `
    "-DCMAKE_CXX_COMPILER=$compiler" `
    "-DCMAKE_MAKE_PROGRAM=$makeProgram"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

& cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { throw "Release build failed." }

& ctest --test-dir $buildDir --output-on-failure -C Release
if ($LASTEXITCODE -ne 0) { throw "Release tests failed." }

& cmake --install $buildDir --prefix $packageDir --config Release
if ($LASTEXITCODE -ne 0) { throw "CMake install failed." }

$gameExe = Join-Path $packageDir "GauleyKoByatha.exe"
& $deployQt --release --compiler-runtime --no-translations --dir $packageDir $gameExe
if ($LASTEXITCODE -ne 0) { throw "Qt deployment failed." }

Compress-Archive -LiteralPath $packageDir -DestinationPath $zipPath -CompressionLevel Optimal
Write-Host "Playable folder: $packageDir"
Write-Host "Portable ZIP:   $zipPath"
