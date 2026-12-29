#!/bin/sh
# Requiere git y GitHub CLI (https://cli.github.com) con sesión iniciada: gh auth login
set -e
cd "$(dirname "$0")"
git init -b main
git add .
git commit -m "WM SILQ R Suppressor 1.0.0"
gh repo create WM-SILQ-R-Suppressor --private --source=. --push
