@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem ============================================================
rem Configuration
rem ============================================================

set "API_LEVEL=24"
set "BUILD_TYPE=Release"
set "BUILD_ROOT=build\android"
set "STL=c++_static"

rem ============================================================
rem Check SDK
rem ============================================================

if not defined ANDROID_SDK_HOME (
    echo [ERROR] ANDROID_SDK_HOME is not defined.
    exit /b 1
)

if not exist "%ANDROID_SDK_HOME%\ndk" (
    echo [ERROR] NDK directory not found:
    echo %ANDROID_SDK_HOME%\ndk
    exit /b 1
)

if not exist "%ANDROID_SDK_HOME%\cmake" (
    echo [ERROR] CMake directory not found:
    echo %ANDROID_SDK_HOME%\cmake
    exit /b 1
)

rem ============================================================
rem Find latest NDK
rem ============================================================

set "NDK="

for /f "delims=" %%D in ('dir "%ANDROID_SDK_HOME%\ndk" /b /ad /o-n 2^>nul') do (
    if not defined NDK set "NDK=%ANDROID_SDK_HOME%\ndk\%%D"
)

if not defined NDK (
    echo [ERROR] No NDK installation found.
    exit /b 1
)

set "TOOLCHAIN=%NDK%\build\cmake\android.toolchain.cmake"

if not exist "%TOOLCHAIN%" (
    echo [ERROR] NDK toolchain not found:
    echo %TOOLCHAIN%
    exit /b 1
)

rem ============================================================
rem Find latest CMake and Ninja
rem ============================================================

set "CMAKE_DIR="

for /f "delims=" %%D in ('dir "%ANDROID_SDK_HOME%\cmake" /b /ad /o-n 2^>nul') do (
    if not defined CMAKE_DIR (
        if exist "%ANDROID_SDK_HOME%\cmake\%%D\bin\cmake.exe" (
            if exist "%ANDROID_SDK_HOME%\cmake\%%D\bin\ninja.exe" (
                set "CMAKE_DIR=%ANDROID_SDK_HOME%\cmake\%%D\bin"
            )
        )
    )
)

if not defined CMAKE_DIR (
    echo [ERROR] No valid CMake and Ninja installation found.
    exit /b 1
)

set "CMAKE=%CMAKE_DIR%\cmake.exe"
set "NINJA=%CMAKE_DIR%\ninja.exe"

rem ============================================================
rem Architecture enumeration
rem ============================================================

set "ABI="

if "%~1"=="0" set "ABI=arm64-v8a"
if "%~1"=="1" set "ABI=armeabi-v7a"
if "%~1"=="2" set "ABI=x86"
if "%~1"=="3" set "ABI=x86_64"

if not defined ABI (
    echo.
    echo Android Native Build
    echo --------------------
    echo [0] arm64-v8a
    echo [1] armeabi-v7a
    echo [2] x86
    echo [3] x86_64
    echo.
    echo Usage: build-android.bat ^<0-3^>
    exit /b 1
)

rem ============================================================
rem Build
rem ============================================================

set "BUILD_DIR=%BUILD_ROOT%\%ABI%"

echo.
echo ========================================
echo Android Native Build
echo ========================================
echo SDK  : %ANDROID_SDK_HOME%
echo NDK  : %NDK%
echo CMake: %CMAKE%
echo Ninja: %NINJA%
echo ABI  : %ABI%
echo API  : %API_LEVEL%
echo ========================================
echo.

"%CMAKE%" -S . -B "%BUILD_DIR%" -G Ninja ^
    "-DCMAKE_MAKE_PROGRAM=%NINJA%" ^
    "-DCMAKE_TOOLCHAIN_FILE=%TOOLCHAIN%" ^
    -DANDROID_ABI=%ABI% ^
    -DANDROID_PLATFORM=android-%API_LEVEL% ^
    -DANDROID_STL=%STL% ^
    -DCMAKE_BUILD_TYPE=%BUILD_TYPE% ^
    -DCMAKE_CXX_STANDARD=23 ^
    -DCMAKE_CXX_STANDARD_REQUIRED=ON

if errorlevel 1 (
    echo [ERROR] CMake configuration failed.
    exit /b 1
)

"%CMAKE%" --build "%BUILD_DIR%" --parallel

if errorlevel 1 (
    echo [ERROR] Build failed.
    exit /b 1
)

rem ============================================================
rem Strip (no local debugging on Android; drop symbols from output)
rem ============================================================

set "STRIP=%NDK%\toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe"
set "OUTPUT=%CD%\binaries\android\%ABI%\libopen_rhythm_jni.so"

if not exist "%STRIP%" (
    echo [WARN] llvm-strip not found: %STRIP%
    echo [WARN] Skip stripping, output keeps symbol tables.
) else if not exist "%OUTPUT%" (
    echo [WARN] Output not found: %OUTPUT%
    echo [WARN] Skip stripping.
) else (
    "%STRIP%" --strip-unneeded "%OUTPUT%"
    if errorlevel 1 (
        echo [WARN] Strip failed: %OUTPUT%
    ) else (
        echo Stripped: %OUTPUT%
    )
)

echo.
echo ========================================
echo BUILD SUCCESS: %ABI%
echo ========================================

exit /b 0
