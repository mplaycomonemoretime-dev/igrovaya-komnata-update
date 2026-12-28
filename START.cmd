@echo off
cd /d "%~dp0"
cd IgrovayaKomnata
if not exist StenaKidalka.exe goto bad
if not exist StenaKidalka_Data\resources.assets.resS.part0 goto run
echo Pervyj zapusk: sobirayu fajly igry, podozhdite...
copy /b StenaKidalka_Data\resources.assets.resS.part0+StenaKidalka_Data\resources.assets.resS.part1 StenaKidalka_Data\resources.assets.resS >nul
if errorlevel 1 goto bad
del StenaKidalka_Data\resources.assets.resS.part0
del StenaKidalka_Data\resources.assets.resS.part1
:run
start "" StenaKidalka.exe
exit /b 0
:bad
echo Raspakujte arhiv celikom v otdelnuyu papku i zapustite START eshche raz.
pause
