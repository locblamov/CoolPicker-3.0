@echo off
setlocal enabledelayedexpansion
title CoolPicker Multi-Version Builder (2021-2027)

echo ===================================================
echo     CoolPicker - Build All Versions (2021-2027)
echo ===================================================

:: Поиск MSBuild
set "MSBUILD="
if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe"
) else if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\amd64\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\amd64\MSBuild.exe"
) else if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe"
)

if "%MSBUILD%"=="" (
    for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\amd64\MSBuild.exe 2^>nul`) do (
        set "MSBUILD=%%i"
    )
)

if "%MSBUILD%"=="" (
    echo [ERROR] MSBuild не найден! Убедитесь, что Visual Studio 2022 установлена.
    pause
    exit /b 1
)

echo [OK] Используется MSBuild:
echo "%MSBUILD%"
echo.

echo Запуск сборки всех версий 3ds Max (Release x64)...
"%MSBUILD%" "%~dp0CoolPicker.sln" /p:Configuration=Release /p:Platform=x64 /m /v:minimal /nologo

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo ===================================================
    echo [ОШИБКА] При сборке возникли ошибки!
    echo ===================================================
    pause
    exit /b %ERRORLEVEL%
)

echo.
echo ===================================================
echo [УСПЕХ] Все версии успешно собраны!
echo ===================================================
echo.
echo Собранные плагины:
if exist "%~dp0Build\3DSMAX_2021\CoolPick_V3.dlu" echo  - 3ds Max 2021: Build\3DSMAX_2021\CoolPick_V3.dlu
if exist "%~dp0Build\3DSMAX_2022\CoolPick_V3.dlu" echo  - 3ds Max 2022: Build\3DSMAX_2022\CoolPick_V3.dlu
if exist "%~dp0Build\3DSMAX_2023\CoolPick_V3.dlu" echo  - 3ds Max 2023: Build\3DSMAX_2023\CoolPick_V3.dlu
if exist "%~dp0Build\3DSMAX_2024\CoolPick_V3.dlu" echo  - 3ds Max 2024: Build\3DSMAX_2024\CoolPick_V3.dlu
if exist "%~dp0Build\3DSMAX_2025\CoolPick_V3.dlu" echo  - 3ds Max 2025: Build\3DSMAX_2025\CoolPick_V3.dlu
if exist "%~dp0Build\3DSMAX_2026\CoolPick_V3.dlu" echo  - 3ds Max 2026: Build\3DSMAX_2026\CoolPick_V3.dlu
if exist "%~dp0Build\3DSMAX_2027\CoolPick_V3.dlu" echo  - 3ds Max 2027: Build\3DSMAX_2027\CoolPick_V3.dlu
echo.
pause
