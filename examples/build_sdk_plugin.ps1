param([Parameter(Mandatory=$true)][string]$Source, [string]$Out = "", [string]$Compiler = "x86_64-w64-mingw32-g++")
$sdkRoot = Split-Path -Parent $PSScriptRoot
$incDir = Join-Path $sdkRoot "include"
if (-not (Test-Path $Source)) { Write-Error "Source not found: $Source"; exit 1 }
if (-not $Out) { $Out = [IO.Path]::ChangeExtension((Resolve-Path $Source).Path, ".dll") }
$flags = @("-O2", "-shared", "-std=c++20", "-Wall", "-Wextra", "-Werror", "-I$incDir", "-static-libgcc", "-static-libstdc++")
& $Compiler @flags $Source -o $Out
if ($LASTEXITCODE -ne 0) { exit 1 }
Write-Host "[OK] Built standalone CSSE plugin: $Out"
