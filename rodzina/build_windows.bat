@echo off
setlocal
rem ======================================================================
rem  KroniX: Rodzina - budowanie KroniX_Rodzina.exe na Windows (dwuklik)
rem
rem  Potrzebne (jednorazowo):
rem   1) w64devkit - kompilator C: https://github.com/skeeto/w64devkit/releases
rem      pobierz w64devkit-x64-*.exe, rozpakuj do C:\w64devkit
rem   2) Python 3 - https://www.python.org/downloads/
rem      przy instalacji zaznacz "Add python.exe to PATH"
rem
rem  Lista plikow musi sie zgadzac z ..\engine\kx_sources.sh i build.sh.
rem ======================================================================
cd /d "%~dp0"
if exist C:\w64devkit\bin set "PATH=C:\w64devkit\bin;%PATH%"
gcc --version >nul 2>nul
if errorlevel 1 goto brakgcc
python --version >nul 2>nul
if errorlevel 1 goto brakpy
if not exist build mkdir build

echo [1/4] Mapy (tools\maps.py -^> data\10_mapy.txt)...
python tools\maps.py
if errorlevel 1 goto blad
echo [2/4] Fabula i dane (data\*.txt -^> build\story_data.c)...
python tools\embed.py build\story_data.c "data\*.txt"
if errorlevel 1 goto blad
python tools\pack.py build\assets.pak assets
if errorlevel 1 goto blad
echo [3/4] Ikona...
windres --include-dir=res res\kronix.rc -O coff -o build\kronix_res.o
if errorlevel 1 goto blad
echo [4/4] Kompilacja (to potrwa chwile)...
set "E=..\engine"
set "SRC=%E%\core\kx_core.c %E%\core\kx_prof.c %E%\core\kx_jobs.c %E%\core\kx_coll.c %E%\core\kx_nav.c %E%\core\kx_level.c %E%\core\kx_elev.c %E%\core\kx_rail.c %E%\core\kx_stage.c %E%\core\kx_pak.c %E%\phys\kx_phys.c %E%\phys\kx_drive.c %E%\phys\kx_rope.c %E%\phys\kx_bullet.c %E%\gfx\glapi.c %E%\gfx\mesh.c %E%\gfx\render.c %E%\gfx\ui2d.c %E%\gfx\kx_ui.c %E%\gfx\font_data.c %E%\gfx\kx_proc.c %E%\gfx\kx_stream.c %E%\gfx\kx_world.c %E%\gfx\kx_pop.c %E%\gfx\kx_house.c %E%\gfx\kx_batch.c %E%\gfx\kx_neon.c %E%\gfx\kx_road.c %E%\gfx\kx_walk.c %E%\gfx\kx_path.c %E%\gfx\kx_hedge.c %E%\gfx\kx_ship.c %E%\gfx\kx_plan.c %E%\gfx\kx_img.c %E%\gfx\kx_bc.c %E%\gfx\kx_weather.c %E%\gfx\kx_director.c %E%\gfx\kx_minimap.c %E%\gfx\kx_trail.c %E%\gfx\kx_leaf.c %E%\gfx\kx_water.c %E%\gfx\kx_ray.c %E%\gfx\kx_wear.c %E%\anim\kx_anim.c %E%\anim\kx_hands.c %E%\anim\kx_skel.c %E%\anim\kx_board.c %E%\anim\kx_head.c %E%\anim\kx_face.c %E%\anim\kx_ragdoll.c %E%\audio\kx_audio.c %E%\audio\kx_motor.c src\sounds.c src\tex.c src\models.c src\goods.c src\furniture.c src\meble.c src\wnetrze.c src\human.c src\reka.c src\ruch.c src\weapons.c src\city.c src\town.c src\town_bld.c src\town_deco.c src\town_lot.c src\miasto.c src\lokale.c src\lokale_plan.c src\lokale_meble.c src\warsztat.c src\winda.c src\statek.c src\mieszkania.c src\obrazy.c src\lokale_ludzie.c src\lokale_dom.c src\lokale_akcje.c src\stroje.c src\ulica.c src\graty.c src\place.c src\molo.c src\tereny.c src\park.c src\trawa.c src\liscie.c src\kolej.c src\kolej_geo.c src\tramwaj.c src\tramwaj_ruch.c src\tramwaj_geo.c src\graf.c src\chodnik.c src\woda.c src\plywanie.c src\vehicle.c src\auta.c src\lamane.c src\sen.c src\pociski.c src\kokpit.c src\zamek.c src\domy.c src\wyrok.c src\auta_akcje.c src\zaloga.c src\stacja.c src\streetlife.c src\ludzie.c src\scenki.c src\praca.c src\clock.c src\law.c src\patrol.c src\mission.c src\scena.c src\ranni.c src\events.c src\bot.c src\garage.c src\story.c src\script.c src\world3d.c src\przejscie.c src\combat.c src\tycoon.c src\ui.c src\hud.c src\ikony.c src\ekwipunek.c src\plan.c src\game.c build\story_data.c %E%\platform\win32.c"
set "CFLAGS=-O2 -std=c99 -Wall -Wno-format-truncation -Wno-parentheses -Wno-misleading-indentation -Isrc -I%E% -I%E%\core -I%E%\phys -I%E%\gfx -I%E%\anim -I%E%\audio"
gcc %CFLAGS% -mwindows -static %SRC% build\kronix_res.o -lopengl32 -lgdi32 -lwinmm -luser32 -o KroniX_Rodzina.exe
if errorlevel 1 goto blad
strip KroniX_Rodzina.exe
echo.
echo Gotowe: KroniX_Rodzina.exe
pause
exit /b 0

:blad
echo.
echo [!] Blad budowania - przeczytaj komunikaty powyzej.
pause
exit /b 1

:brakgcc
echo [!] Brak kompilatora gcc. Pobierz w64devkit i rozpakuj do C:\w64devkit
pause
exit /b 1

:brakpy
echo [!] Brak Pythona. Zainstaluj Python 3 z opcja "Add python.exe to PATH"
pause
exit /b 1
