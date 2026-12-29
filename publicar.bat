@echo off
rem Requiere git y GitHub CLI (https://cli.github.com) con sesion iniciada: gh auth login
cd /d "%~dp0"
git init -b main && git add . && git commit -m "WM SILQ R Suppressor 1.0.0" && gh repo create WM-SILQ-R-Suppressor --private --source=. --push
pause
