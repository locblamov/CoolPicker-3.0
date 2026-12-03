@echo off
setlocal
set "ROOT=%~dp0.."
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
    call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
)
if errorlevel 1 (
    call "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
)
if not exist "%ROOT%\Tests\bin" mkdir "%ROOT%\Tests\bin"
cl /nologo /EHsc /std:c++17 /W3 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^
    /I"%ROOT%\Tests\mock_sdk" /I"%ROOT%\CoolPicker" ^
    "%ROOT%\Tests\test_color_math.cpp" ^
    "%ROOT%\CoolPicker\Math\ColorMath.cpp" ^
    "%ROOT%\CoolPicker\Math\ColorTempMath.cpp" ^
    "%ROOT%\CoolPicker\Math\KelvinTable.cpp" ^
    "%ROOT%\CoolPicker\Model\ColorState.cpp" ^
    /Fo"%ROOT%\Tests\bin\\" /Fe"%ROOT%\Tests\bin\test_color_math.exe"
if errorlevel 1 exit /b 1
"%ROOT%\Tests\bin\test_color_math.exe"
exit /b %errorlevel%
