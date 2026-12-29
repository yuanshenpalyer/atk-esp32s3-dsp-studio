@echo off
chcp 65001 >nul
echo ============================================================
echo   ATK-DNESP32S3 Audio DSP Studio - One-Click Build & Flash
echo ============================================================

where idf.py >nul 2>nul
if errorlevel 1 (
    echo [ERROR] 未检测到 idf.py！
    echo 请在「ESP-IDF PowerShell / ESP-IDF CMD」终端中运行本脚本，
    echo 或先执行 ESP-IDF 安装目录下的 export.bat。
    pause
    exit /b 1
)

echo [1/3] 设置芯片目标为 esp32s3 ...
call idf.py set-target esp32s3
if errorlevel 1 exit /b 1

echo [2/3] 编译固件（首次编译需 1~2 分钟）...
call idf.py build
if errorlevel 1 exit /b 1

echo [3/3] 自动探测串口并烧录启动串口监视器（按 Ctrl+] 退出监视器）...
if "%~1"=="" (
    call idf.py flash monitor
) else (
    call idf.py -p %~1 flash monitor
)
