# Builds Solder on Windows and packs the app and the VST3 into a zip. Installs nothing.
#   powershell -ExecutionPolicy Bypass -File build_windows.ps1          build, test and pack
#   ... build_windows.ps1 -NoAsio                                       leave out ASIO, and with it the GPLv3 (see README.md)
# Needs Visual Studio or its Build Tools, with "Desktop development with C++" and "C++ Clang tools for Windows".
param ([switch] $NoAsio)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Run { $exe, $rest = $args; & $exe @rest; if ($LASTEXITCODE -ne 0) { throw "$exe failed with exit code $LASTEXITCODE" } }

$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {       # Visual Studio brings its own
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) { $cmake = & $vswhere -latest -products * -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1 }
    if (-not $cmake) { throw 'CMake not found. Install Visual Studio with "Desktop development with C++" (see README.md).' }
}
$out = 'build-windows/out'
Write-Host '== Configuring (the first run downloads JUCE)'
Run $cmake -S . -B $out -A x64 -T ClangCL "-DSOLDER_ASIO=$(if ($NoAsio) { 'OFF' } else { 'ON' })" "-DSOLDER_CLAUDE_CODE=$(if ($env:SOLDER_CLAUDE_CODE) { $env:SOLDER_CLAUDE_CODE } else { 'ON' })"
Write-Host '== Building (a few minutes)'
Run $cmake --build $out --config Release --parallel $env:NUMBER_OF_PROCESSORS
Write-Host '== Checking the AI page on this PC (with a pretend model, nothing is sent)'
Run "$out/Release/solder_ai_tests.exe" | Where-Object { $_ -notmatch '^ok' }
Write-Host '== Checking the circuit solver on this PC'
Run "$out/Release/solder_tests.exe" | Select-Object -Last 15
Run "$out/Release/solder_guitar_tests.exe" | Select-Object -Last 5
Write-Host '== Checking the plugin on this PC'
Run "$out/Release/solder_plugin_tests.exe" | Where-Object { $_ -notmatch '^ok' }

$app = "$out/SolderApp_artefacts/Release/Solder.exe"
$vst3 = "$out/SolderPlugin_artefacts/Release/VST3/Solder.vst3"
$version = [regex]::Match((Get-Content CMakeLists.txt -Raw), 'project \(Solder VERSION ([0-9.]+)').Groups[1].Value
$pkg = "build-windows/Solder-$version"; $zip = "build-windows/Solder-$version-windows-x64.zip"
Remove-Item $pkg, $zip -Recurse -Force -ErrorAction SilentlyContinue
New-Item $pkg -ItemType Directory | Out-Null
Copy-Item $app, $vst3 $pkg -Recurse
Get-Content docs/INSTALL-windows.txt | Set-Content "$pkg/INSTALL.txt"        # with Windows line endings
New-Item "$pkg/Licences" -ItemType Directory | Out-Null
Copy-Item LICENSE "$pkg/Licences/Solder (Apache 2.0).txt"
if (-not $NoAsio) {
    $asio = Get-ChildItem $out -Recurse -Filter LICENSE.txt | Where-Object { $_.FullName -like '*juce_audio_devices*asio*' } | Select-Object -First 1
    Copy-Item $asio.FullName "$pkg/Licences/Steinberg ASIO.txt"
    Copy-Item docs/licences/GPL-3.0.txt "$pkg/Licences/GPL 3.0.txt"
}
Compress-Archive $pkg $zip; Remove-Item $pkg -Recurse -Force
Write-Host "Packed $zip"
