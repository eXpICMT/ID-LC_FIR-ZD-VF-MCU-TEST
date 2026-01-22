@echo off
REM clang-tidy runner for FIR-ZD-VF-TEST
REM Usage:
REM   run-clang-tidy.bat [--toolchain-bin <path>] [--llvm-bin <path>] [--build-dir <dir>] [--analyze-dirs "<dirs>"]

setlocal enabledelayedexpansion

set "PROJECT_ROOT=%~dp0"
set "PROJECT_ROOT=%PROJECT_ROOT:~0,-1%"
set "DEFAULT_TOOLCHAIN_BIN=C:\Tools\Qt\Tools\mingw1310_64\bin"
set "DEFAULT_LLVM_BIN=C:\Tools\LLVM\bin"
set "DEFAULT_BUILD_DIR=Debug"
set "DEFAULT_ANALYZE_DIRS=src FIR-ZD-VF"

REM Optional overrides from environment
if not defined TOOLCHAIN_BIN set "TOOLCHAIN_BIN="
if not defined LLVM_BIN set "LLVM_BIN="
if not defined BUILD_DIR_NAME set "BUILD_DIR_NAME="
if not defined ANALYZE_DIRS set "ANALYZE_DIRS="

REM Parse command-line arguments
:parse_args
if "%~1"=="" goto args_done
if /I "%~1"=="--toolchain-bin" (
    set "TOOLCHAIN_BIN=%~2"
    shift
    shift
    goto parse_args
)
if /I "%~1"=="--llvm-bin" (
    set "LLVM_BIN=%~2"
    shift
    shift
    goto parse_args
)
if /I "%~1"=="--build-dir" (
    set "BUILD_DIR_NAME=%~2"
    shift
    shift
    goto parse_args
)
if /I "%~1"=="--analyze-dirs" (
    set "ANALYZE_DIRS=%~2"
    shift
    shift
    goto parse_args
)
if /I "%~1"=="--help" goto show_help
echo ERROR: Unknown argument: %~1
goto show_help

:args_done
if "%TOOLCHAIN_BIN%"=="" (
    set /p "TOOLCHAIN_BIN=Toolchain bin [%DEFAULT_TOOLCHAIN_BIN%]: "
    if "%TOOLCHAIN_BIN%"=="" set "TOOLCHAIN_BIN=%DEFAULT_TOOLCHAIN_BIN%"
)
if "%LLVM_BIN%"=="" (
    set /p "LLVM_BIN=LLVM bin [%DEFAULT_LLVM_BIN%]: "
    if "%LLVM_BIN%"=="" set "LLVM_BIN=%DEFAULT_LLVM_BIN%"
)
if "%BUILD_DIR_NAME%"=="" (
    set /p "BUILD_DIR_NAME=Build dir (relative) [%DEFAULT_BUILD_DIR%]: "
    if "%BUILD_DIR_NAME%"=="" set "BUILD_DIR_NAME=%DEFAULT_BUILD_DIR%"
)
if "%ANALYZE_DIRS%"=="" (
    set /p "ANALYZE_DIRS=Analyze dirs (space-separated) [%DEFAULT_ANALYZE_DIRS%]: "
    if "%ANALYZE_DIRS%"=="" set "ANALYZE_DIRS=%DEFAULT_ANALYZE_DIRS%"
)

set "BUILD_DIR=%PROJECT_ROOT%\%BUILD_DIR_NAME%"
set "COMPILE_COMMANDS=%PROJECT_ROOT%\compile_commands.json"
set "OUTPUT_FILE=%PROJECT_ROOT%\clang-tidy-report.log"
set "TEMP_FILE=%TEMP%\clang-tidy-temp-%RANDOM%.log"
set "BUILD_LOG=%TEMP%\clang-build-%RANDOM%.log"

echo === clang-tidy static analysis ===
echo Project Root: %PROJECT_ROOT%
echo Build Dir   : %BUILD_DIR%
echo Toolchain   : %TOOLCHAIN_BIN%
echo LLVM Bin    : %LLVM_BIN%
echo Analyze Dirs: %ANALYZE_DIRS%

if exist "%TOOLCHAIN_BIN%" (
    set "PATH=%TOOLCHAIN_BIN%;!PATH!"
) else (
    echo WARNING: Toolchain path not found: %TOOLCHAIN_BIN%
)

if exist "%LLVM_BIN%" (
    set "PATH=%LLVM_BIN%;!PATH!"
) else (
    echo WARNING: LLVM path not found: %LLVM_BIN%
)

if not exist "%BUILD_DIR%\makefile" (
    echo ERROR: %BUILD_DIR%\makefile not found.
    pause
    exit /b 1
)

REM Step 1: Ensure compile_commands.json exists
if not exist "%COMPILE_COMMANDS%" (
    echo.
    echo Generating compile_commands.json...
    where compiledb >nul 2>&1
    if errorlevel 1 (
        echo ERROR: compiledb not found in PATH. Install with: pip install compiledb
        pause
        exit /b 1
    )
    echo Capturing build output to: %BUILD_LOG%
    make -C "%BUILD_DIR%" clean > "%BUILD_LOG%" 2>&1
    make -C "%BUILD_DIR%" -B all >> "%BUILD_LOG%" 2>&1
    compiledb -v -f -S -p "%BUILD_LOG%" -o "%COMPILE_COMMANDS%"
)

if not exist "%COMPILE_COMMANDS%" (
    echo ERROR: compile_commands.json not found.
    pause
    exit /b 1
)

echo Using compile_commands.json: %COMPILE_COMMANDS%

REM Step 2: Check clang-tidy
where clang-tidy >nul 2>&1
if errorlevel 1 (
    echo ERROR: clang-tidy not found in PATH. Install LLVM.
    pause
    exit /b 1
)

clang-tidy --version

REM Step 3: Clear output files
echo. > "%OUTPUT_FILE%"
echo. > "%TEMP_FILE%"

REM Step 4: Run clang-tidy on project sources
echo.
echo Running clang-tidy on project C files...
echo.

set "FILE_COUNT=0"
REM Choose which folders to analyze:
REM   set "ANALYZE_DIRS=src FIR-ZD-VF"
REM   set "ANALYZE_DIRS=src FIR-ZD-VF Math\Source"
REM   set "ANALYZE_DIRS=src FIR-ZD-VF"
for %%D in (%ANALYZE_DIRS%) do (
    if exist "%PROJECT_ROOT%\%%~D" (
        for %%F in ("%PROJECT_ROOT%\%%~D\*.c") do (
            set /a FILE_COUNT+=1
            echo Analyzing: %%~nxF
            clang-tidy "%%F" -p "%PROJECT_ROOT%" >> "%TEMP_FILE%" 2>&1
        )
    )
)

REM Step 5: Save results
if !FILE_COUNT! gtr 0 (
    type "%TEMP_FILE%" > "%OUTPUT_FILE%"
    echo.
    echo === clang-tidy Analysis Complete ===
    echo Files analyzed: !FILE_COUNT!
    echo Results saved to: %OUTPUT_FILE%
) else (
    echo No source files found to analyze.
)

pause
exit /b 0

:show_help
echo.
echo run-clang-tidy.bat
echo   --toolchain-bin ^<path^>   MinGW toolchain bin path
echo   --llvm-bin ^<path^>        LLVM bin path (clang-tidy)
echo   --build-dir ^<dir^>        Build dir (relative to project root)
echo   --analyze-dirs "^<dirs^>"  Space-separated list of dirs to scan
echo.
exit /b 1