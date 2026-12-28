@echo off
chcp 65001 >nul
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ferramentas\instalador.ps1" -Desinstalar %*
