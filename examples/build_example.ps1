param([string]$Source = "CustomPluginTemplate.cpp", [string]$Out = "CustomPluginTemplate.dll")
$inc = if (Test-Path "..\sdk") { "..\sdk" } elseif (Test-Path "..\src") { "..\src" } else { "." }
& x86_64-w64-mingw32-g++ -O2 -shared -std=c++20 -Wall -Wextra -Werror $Source "-I$inc" -o $Out -static-libgcc -static-libstdc++
if ($LASTEXITCODE -ne 0) { exit 1 }
Write-Host "Built $Out cleanly!"