@echo off
cd /d "%~dp0"

echo [1/3] 변경 사항
git status --short
echo.

echo [2/3] 커밋
git add -A
git commit -F "%~dp0commit_message.txt"
echo.

echo [3/3] 최근 커밋
git log --oneline -3
echo.

echo 푸시하려면 아무 키나 누르세요. 그냥 닫으면 커밋만 남습니다.
pause >nul
git push origin main
echo.
pause
