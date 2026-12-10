New-Item -ItemType Directory -Path dist\examples -Force | Out-Null
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 src\version.cpp src\version.def -Isrc -o dist\version.dll -static-libgcc -static-libstdc++
if ($LASTEXITCODE -ne 0) { exit 1 }
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 src\OpenMW_LuaBridge.cpp -Isrc -o dist\OpenMW_LuaBridge.dll -lxinput -lwinmm -static-libgcc -static-libstdc++
if ($LASTEXITCODE -ne 0) { exit 1 }
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 src\OpenMW_Overlay.cpp -Isrc -o dist\OpenMW_Overlay.dll -lgdi32 -luser32 -ldwmapi -static-libgcc -static-libstdc++
if ($LASTEXITCODE -ne 0) { exit 1 }
if (Test-Path "examples\OpenMW_NativeExt.cpp") {
    x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 examples\OpenMW_NativeExt.cpp third_party\minhook\src\buffer.c third_party\minhook\src\hook.c third_party\minhook\src\trampoline.c third_party\minhook\src\hde\hde32.c third_party\minhook\src\hde\hde64.c -Isrc -Ithird_party\minhook\include -o dist\examples\OpenMW_NativeExt.dll -static-libgcc -static-libstdc++
    if ($LASTEXITCODE -ne 0) { exit 1 }
}
Write-Host "Built all targets cleanly into dist\!"