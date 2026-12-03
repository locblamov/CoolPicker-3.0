@echo off
set MSBUILD="C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe"

echo ========================================================
echo Building CoolPicker Core and Proxy for 3ds Max 2021 and 2025
echo ========================================================

echo.
echo [1/4] Building CoolPicker 2021 Core...
%MSBUILD% "%~dp0CoolPicker_2021.vcxproj" /p:Configuration=Release /p:Platform=x64 /nologo /v:m
if %ERRORLEVEL% neq 0 ( echo [ERROR] Failed to build CoolPicker 2021 Core & exit /b 1 )

echo.
echo [2/4] Building CoolPicker Proxy 2021...
%MSBUILD% "%~dp0CoolPicker_Proxy_2021.vcxproj" /p:Configuration=Release /p:Platform=x64 /nologo /v:m
if %ERRORLEVEL% neq 0 ( echo [ERROR] Failed to build CoolPicker Proxy 2021 & exit /b 1 )

echo.
echo [3/4] Building CoolPicker 2025 Core...
%MSBUILD% "%~dp0CoolPicker_2025.vcxproj" /p:Configuration=Release /p:Platform=x64 /nologo /v:m
if %ERRORLEVEL% neq 0 ( echo [ERROR] Failed to build CoolPicker 2025 Core & exit /b 1 )

echo.
echo [4/4] Building CoolPicker Proxy 2025...
%MSBUILD% "%~dp0CoolPicker_Proxy_2025.vcxproj" /p:Configuration=Release /p:Platform=x64 /nologo /v:m
if %ERRORLEVEL% neq 0 ( echo [ERROR] Failed to build CoolPicker Proxy 2025 & exit /b 1 )

echo.
echo ========================================================
echo [SUCCESS] All 2021 and 2025 Core and Proxy targets built!
echo Outputs located in: %~dp0Build\CoolPickerProxy\
echo ========================================================
