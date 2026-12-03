@echo off
set MSBUILD="C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe"

echo [1/2] Building CoolPicker Proxy 2021...
%MSBUILD% "%~dp0CoolPicker_Proxy_2021.vcxproj" /p:Configuration=Release /p:Platform=x64 /nologo /v:m
if %ERRORLEVEL% neq 0 ( echo [ERROR] Failed to build CoolPicker Proxy 2021 & exit /b 1 )

echo [2/2] Building CoolPicker Proxy 2025...
%MSBUILD% "%~dp0CoolPicker_Proxy_2025.vcxproj" /p:Configuration=Release /p:Platform=x64 /nologo /v:m
if %ERRORLEVEL% neq 0 ( echo [ERROR] Failed to build CoolPicker Proxy 2025 & exit /b 1 )

echo [OK] Both CoolPick_Proxy_2021.dlu and CoolPick_Proxy_2025.dlu built successfully in Build\CoolPickerProxy\
