param([switch]$Deploy, [switch]$Clean)
if ($Clean -and (Test-Path dist)) { Remove-Item dist -Recurse -Force }
New-Item -ItemType Directory -Path dist\examples -Force | Out-Null
$flags = @("-O2", "-shared", "-std=c++20", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Wno-cast-function-type", "-Wno-misleading-indentation", "-Isrc", "-static-libgcc", "-static-libstdc++")
& x86_64-w64-mingw32-g++ @flags src\version.cpp src\version.def -o dist\version.dll; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ @flags src\OpenMW_LuaBridge.cpp -o dist\OpenMW_LuaBridge.dll -lxinput -lwinmm; if ($LASTEXITCODE -ne 0) { exit 1 }
& x86_64-w64-mingw32-g++ @flags src\OpenMW_Overlay.cpp -o dist\OpenMW_Overlay.dll -lgdi32 -luser32 -ldwmapi; if ($LASTEXITCODE -ne 0) { exit 1 }
if (Test-Path "examples\OpenMW_NativeExt.cpp") {
    & x86_64-w64-mingw32-g++ @flags examples\OpenMW_NativeExt.cpp third_party\minhook\src\*.c third_party\minhook\src\hde\*.c -Ithird_party\minhook\include -o dist\examples\OpenMW_NativeExt.dll; if ($LASTEXITCODE -ne 0) { exit 1 }
}
Get-ChildItem dist -Recurse -Filter *.dll | ForEach-Object { $h=(Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(); "$h  $($_.Name) ($($_.Length) B)" } | Tee-Object -FilePath dist\SHA256SUMS.txt
if ($Deploy) {
    foreach ($root in @("C:\OpenMW 0.51.0", "C:\Morrowind Remastered\mods\OpenMW\OpenMW")) {
        if (Test-Path $root) {
            New-Item -ItemType Directory -Path "$root\OpenMW_Plugins" -Force | Out-Null
            Copy-Item dist\version.dll "$root\version.dll" -Force
            Copy-Item dist\OpenMW_LuaBridge.dll, dist\OpenMW_Overlay.dll "$root\OpenMW_Plugins\" -Force
            Write-Host "Deployed to $root"
        }
    }
}
Write-Host "Built all targets cleanly into dist\!"