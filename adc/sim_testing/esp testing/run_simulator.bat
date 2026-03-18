@echo off
title ESP32 ADC Calibration Simulator - CSCE491
color 0A

echo.
echo  Checking for Python...
python --version >nul 2>&1
if %errorlevel% neq 0 (
    echo.
    echo  [ERROR] Python not found. Install Python 3 from https://python.org
    echo  Make sure to check "Add Python to PATH" during install.
    echo.
    pause
    exit /b 1
)

echo  Python found. Launching simulator...
echo.
python "%~dp0adc_simulator.py"

if %errorlevel% neq 0 (
    echo.
    echo  [ERROR] Simulator exited with an error.
    pause
)
