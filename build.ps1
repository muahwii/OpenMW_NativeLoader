New-Item -ItemType Directory -Path dist -Force | Out-Null
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 src\version.cpp src\version.def -Isrc -o dist\version.dll -static-libgcc -static-libstdc++
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 src\OpenMW_LuaBridge.cpp -Isrc -o dist\OpenMW_LuaBridge.dll -lxinput -lwinmm -static-libgcc -static-libstdc++
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 src\OpenMW_Overlay.cpp -Isrc -o dist\OpenMW_Overlay.dll -lgdi32 -luser32 -ldwmapi -static-libgcc -static-libstdc++
Write-Host "Built dist\version.dll, dist\OpenMW_LuaBridge.dll, dist\OpenMW_Overlay.dll!"