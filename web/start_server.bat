@echo off
chcp 65001 >nul
title ESP01S Report Server
cd /d %~dp0

echo ================================================
echo   ESP01S 数据上报服务器
echo   本机访问:   http://127.0.0.1:8080
echo   局域网访问: http://192.168.4.109:8080  (以实际 IP 为准, ipconfig 查看)
echo   按 Ctrl+C 停止服务器
echo ================================================
echo.

rem 优先用 python，没有则尝试 py 启动器
where python >nul 2>nul
if %errorlevel%==0 (
    python server.py
) else (
    where py >nul 2>nul
    if %errorlevel%==0 (
        py server.py
    ) else (
        echo [错误] 未找到 Python，请先安装 Python 3.8+ 并勾选 "Add to PATH"
        pause
        exit /b 1
    )
)

echo.
echo 服务器已退出。
pause
