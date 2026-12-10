Stop-Process -Name openmw -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 400
x86_64-w64-mingw32-g++ -O2 -shared -std=c++17 "C:\Users\s9045\OneDrive\Desktop\OpenMW_NativeLoader\src\OpenMW_Overlay.cpp" -I"C:\Users\s9045\OneDrive\Desktop\OpenMW_NativeLoader\src" -o "C:\OpenMW 0.51.0\OpenMW_Plugins\OpenMW_Overlay.dll" -lgdi32 -luser32 -static-libgcc -static-libstdc++
if ($LASTEXITCODE -ne 0) { Write-Error "Build failed!"; exit 1 }
Add-Type -AssemblyName Microsoft.VisualBasic
Add-Type -AssemblyName System.Windows.Forms
$mo2 = Get-Process ModOrganizer -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if ($mo2) { [Microsoft.VisualBasic.Interaction]::AppActivate($mo2.Id); Start-Sleep -Milliseconds 250;  }
Start-Sleep -Seconds 7
if (Test-Path "C:\OpenMW 0.51.0\OpenMW_NativeLoader.log") { Get-Content "C:\OpenMW 0.51.0\OpenMW_NativeLoader.log" -Tail 25 } else { Write-Host "Click Run in MO2 once to start OpenMW!" }