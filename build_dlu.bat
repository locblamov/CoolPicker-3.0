@echo off
set ADSK_3DSMAX_SDK_2025=C:\Program Files\Autodesk\3ds Max 2025 SDK\maxsdk
"C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" "%~dp0CoolPicker_2025.vcxproj" /p:Configuration=Release /p:Platform=x64 /nologo /v:m
if %ERRORLEVEL% equ 0 (
    echo [OK] CoolPick_V3.dlu successfully built in Build\3DSMAX_2025\CoolPick_V3.dlu!
) else (
    echo [ERROR] Build failed! Check compiler errors above.
)
