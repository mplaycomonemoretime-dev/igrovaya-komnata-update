@echo off
chcp 65001 >nul
cd /d "%~dp0IgrovayaKomnata"
set D=StenaKidalka_Data
if exist "%D%\resources.assets.resS.part0" (
  echo Первый запуск: собираю файлы игры, подождите...
  copy /b "%D%\resources.assets.resS.part0"+"%D%\resources.assets.resS.part1" "%D%\resources.assets.resS" >nul
  if errorlevel 1 (
    echo Не хватило места на диске или архив не распакован. Распакуйте архив целиком и запустите START ещё раз.
    pause
    exit /b 1
  )
  del "%D%\resources.assets.resS.part0" "%D%\resources.assets.resS.part1"
)
start "" "StenaKidalka.exe"
