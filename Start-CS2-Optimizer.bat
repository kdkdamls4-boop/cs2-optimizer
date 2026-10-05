@echo off
chcp 65001 > nul
title CS2 Performance & Latency Optimizer

echo ==========================================================
echo        CS2 PERFORMANCE OPTIMIZER (Faceit Safe)
echo ==========================================================
echo.

:: Check for admin rights
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo [!] Запуск без прав Администратора.
    echo     Для полной очистки Standby RAM рекомендуется Запуск от имени Администратора.
    echo.
)

set EXE_PATH="%~dp0bin\Release\cs2-optimizer.exe"

if not exist %EXE_PATH% (
    echo [-] Ошибка: Исполняемый файл не найден по пути:
    echo     %EXE_PATH%
    echo     Пожалуйста, убедитесь что проект скомпилирован.
    pause
    exit /b 1
)

echo [*] Запуск CS2 Optimizer...
echo [*] Горячие клавиши: [RIGHT SHIFT] или [INSERT] - открыть меню, [END] - выход
echo.

%EXE_PATH%

echo.
echo [*] Программа завершена.
pause
