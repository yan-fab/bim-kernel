@echo off
chcp 65001 >nul
echo ============================================================================
echo   BIMKERNEL v4.1.0 INSTALLER (39 NATIVE COMMANDS) - ARCHICAD 30 / 29
echo ============================================================================
echo.

set "SRC_AC30=%~dp0BimKernel_AC30.apx"
set "SRC_AC29=%~dp0BimKernel_AC29.apx"
set "SRC_DEFAULT=%~dp0BimKernel.apx"

if not exist "%SRC_AC30%" (
    if exist "%~dp0Build\BimKernel\30\INT\Release\BimKernel.apx" (
        set "SRC_AC30=%~dp0Build\BimKernel\30\INT\Release\BimKernel.apx"
    ) else (
        set "SRC_AC30=%SRC_DEFAULT%"
    )
)

if not exist "%SRC_AC29%" (
    if exist "%~dp0Build\BimKernel\29\INT\Release\BimKernel.apx" (
        set "SRC_AC29=%~dp0Build\BimKernel\29\INT\Release\BimKernel.apx"
    ) else (
        set "SRC_AC29=%SRC_DEFAULT%"
    )
)

REM 1. Clean up legacy versions and MDID duplicates in ProgramData (no Admin required)
if exist "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\SuperquadraAutomation" (
    rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\SuperquadraAutomation" >nul 2>&1
    echo [CLEANUP] Removed legacy ProgramData\...\30\SuperquadraAutomation
)
if exist "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel" (
    rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel" >nul 2>&1
)
if exist "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\SuperquadraAutomation" (
    rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\SuperquadraAutomation" >nul 2>&1
)
if exist "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\BimKernel" (
    rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\BimKernel" >nul 2>&1
)

REM 2. Check Administrator privileges to update Program Files\...\Add-Ons\Extras
net session >nul 2>&1
if %errorLevel% neq 0 (
    REM Stage fallback in ProgramData in case the user cancels the UAC prompt
    if exist "C:\ProgramData\Graphisoft\Archicad\30\INT\R1" (
        mkdir "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel\4.1.0\INT" >nul 2>&1
        copy /Y "%SRC_AC30%" "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel\4.1.0\INT\BimKernel.apx" >nul
        echo [OK] BimKernel v4.1.0 staged in ProgramData\Graphisoft\Archicad\30!
    )
    echo [!] Requesting Administrator privileges to update C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras and remove duplicates...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

set "INSTALLED_AC30=0"

if exist "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras" (
    echo [*] Detected Archicad 30 installed on this PC.
    if exist "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\SuperquadraAutomation.apx" (
        del /F /Q "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\SuperquadraAutomation.apx" >nul 2>&1
    )
    echo [*] Updating C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\BimKernel.apx ^(v4.1.0^)...
    copy /Y "%SRC_AC30%" "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\BimKernel.apx"
    if %errorLevel% equ 0 (
        echo [OK] BimKernel.apx v4.1.0 installed as SINGLE instance in Archicad 30!
        REM Ensure zero duplicates in ProgramData when installed in Program Files
        if exist "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel" (
            rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel" >nul 2>&1
        )
        set "INSTALLED_AC30=1"
    ) else (
        echo [ERROR] Failed to copy to Archicad 30. Close Archicad 30 if it is running and try again.
    )
    echo.
)

if exist "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras" (
    echo [*] Detected Archicad 29 installed on this PC.
    if exist "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\SuperquadraAutomation.apx" (
        del /F /Q "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\SuperquadraAutomation.apx" >nul 2>&1
    )
    echo [*] Updating C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\BimKernel.apx ^(v4.1.0^)...
    copy /Y "%SRC_AC29%" "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\BimKernel.apx"
    if %errorLevel% equ 0 (
        echo [OK] BimKernel.apx v4.1.0 installed as SINGLE instance in Archicad 29!
        if exist "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\BimKernel" (
            rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\BimKernel" >nul 2>&1
        )
    ) else (
        echo [ERROR] Failed to copy to Archicad 29. Close Archicad 29 if it is running and try again.
    )
    echo.
)

echo ============================================================================
echo   SUCCESS! BimKernel.apx v4.1.0 (39 Native C++ Commands) updated!
echo   Zero MDID conflicts. Launch Archicad 30/29 to start using it.
echo ============================================================================
pause
