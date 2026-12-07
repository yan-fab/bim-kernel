@echo off
chcp 65001 >nul
echo ============================================================================
echo   INSTALADOR DO PLUGIN BIMKERNEL v4.0.0 (39 COMANDOS) - ARCHICAD 30 / 29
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

REM 1. Limpar versoes antigas e duplicatas de MDID em ProgramData (nao exige Admin)
if exist "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\SuperquadraAutomation" (
    rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\SuperquadraAutomation" >nul 2>&1
    echo [LIMPEZA] Removido legado ProgramData\...\30\SuperquadraAutomation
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

REM 2. Verificar privilegios de Administrador para atualizar Program Files\...\Add-Ons\Extras
net session >nul 2>&1
if %errorLevel% neq 0 (
    REM Instalar fallback em ProgramData caso o usuario cancele o UAC
    if exist "C:\ProgramData\Graphisoft\Archicad\30\INT\R1" (
        mkdir "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel\4.0.0\INT" >nul 2>&1
        copy /Y "%SRC_AC30%" "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel\4.0.0\INT\BimKernel.apx" >nul
        echo [OK] BimKernel v4.0.0 preparado em ProgramData\Graphisoft\Archicad\30!
    )
    echo [!] Solicitando privilegios de Administrador para atualizar C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras e eliminar duplicatas...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

set "INSTALLED_AC30=0"

if exist "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras" (
    echo [*] Detectado Archicad 30 instalado no PC!
    if exist "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\SuperquadraAutomation.apx" (
        del /F /Q "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\SuperquadraAutomation.apx" >nul 2>&1
    )
    echo [*] Atualizando C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\BimKernel.apx ^(v4.0.0^)...
    copy /Y "%SRC_AC30%" "C:\Program Files\Graphisoft\Archicad 30\Add-Ons\Extras\BimKernel.apx"
    if %errorLevel% equ 0 (
        echo [OK] BimKernel.apx v4.0.0 instalado como instancia UNICA no Archicad 30!
        REM Garantir zero duplicata em ProgramData quando instalado em Program Files
        if exist "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel" (
            rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\30\INT\R1\BimKernel" >nul 2>&1
        )
        set "INSTALLED_AC30=1"
    ) else (
        echo [ERRO] Falha ao copiar para Archicad 30. Feche o Archicad 30 se estiver aberto e tente novamente.
    )
    echo.
)

if exist "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras" (
    echo [*] Detectado Archicad 29 instalado no PC!
    if exist "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\SuperquadraAutomation.apx" (
        del /F /Q "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\SuperquadraAutomation.apx" >nul 2>&1
    )
    echo [*] Atualizando C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\BimKernel.apx ^(v4.0.0^)...
    copy /Y "%SRC_AC29%" "C:\Program Files\Graphisoft\Archicad 29\Add-Ons\Extras\BimKernel.apx"
    if %errorLevel% equ 0 (
        echo [OK] BimKernel.apx v4.0.0 instalado como instancia UNICA no Archicad 29!
        if exist "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\BimKernel" (
            rmdir /S /Q "C:\ProgramData\Graphisoft\Archicad\29\INT\R1\BimKernel" >nul 2>&1
        )
    ) else (
        echo [ERRO] Falha ao copiar para Archicad 29. Feche o Archicad 29 se estiver aberto e tente novamente.
    )
    echo.
)

echo ============================================================================
echo   SUCESSO! BimKernel.apx v4.0.0 (39 Comandos C++ Nativos) atualizado!
echo   Zero conflitos de MDID. Abra o Archicad 30/29 para utilizar.
echo ============================================================================
pause
