param([string]$Source = "CustomPluginTemplate.cpp", [string]$Out = "CustomPluginTemplate.dll", [string]$InstallDir = "")
if (-not (Get-Command x86_64-w64-mingw32-g++ -ErrorAction SilentlyContinue)) {
    Write-Error "x86_64-w64-mingw32-g++ not found on PATH. Install MinGW-w64 (x86_64 win32/posix seh) and retry."
    exit 1
}
$inc = if (Test-Path "..\sdk\openmw_native_api.h") { "..\sdk" } elseif (Test-Path "..\src\openmw_native_api.h") { "..\src" } elseif (Test-Path "openmw_native_api.h") { "." } else { "" }
if (-not $inc) { Write-Error "Could not locate openmw_native_api.h in ..\sdk, ..\src, or current directory."; exit 1 }
& x86_64-w64-mingw32-g++ -O2 -shared -std=c++20 -Wall -Wextra -Werror $Source "-I$inc" -o $Out -static-libgcc -static-libstdc++
if ($LASTEXITCODE -ne 0) { exit 1 }
Write-Host "Built $Out cleanly!"
if ($InstallDir) {
    $dest = Join-Path $InstallDir "OpenMW_Plugins"
    New-Item -ItemType Directory -Path $dest -Force | Out-Null
    Copy-Item $Out $dest -Force
    Write-Host "Installed $Out -> $dest"
}