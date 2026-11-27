@echo off
setlocal EnableExtensions
rem ======================================================================================
rem  Modern explorer.exe for Winlator  -  install / restore, run INSIDE the container
rem
rem    install_explorer.bat            install (default)
rem    install_explorer.bat restore    put Wine's original explorer.exe back everywhere
rem    install_explorer.bat status     show what is installed where
rem    install_explorer.bat enable     turn the modern UI back on (after the safe mode switched it off)
rem    install_explorer.bat disable    use the classic Wine taskbar without uninstalling
rem
rem  Keep explorer_x86_64.exe and explorer_i386.exe in the same folder as this file.
rem  The build is NOT a wrapper: it replaces Wine's own explorer.exe file (same name, same place),
rem  and the original is kept as  explorer.exe.orig  next to it (not an .exe, so Wine never runs it).
rem ======================================================================================

set "SRC=%~dp0"
set "ACTION=%~1"
if "%ACTION%"=="" set "ACTION=install"
set "WIN=%SystemRoot%"
if "%WIN%"=="" set "WIN=C:\windows"
set "MAINARCH=i386"
if exist "%WIN%\syswow64\kernel32.dll" set "MAINARCH=x86_64"
set "COUNT=0"
set "FAILS=0"
set "STOP="

if /i "%ACTION%"=="enable" goto do_enable
if /i "%ACTION%"=="disable" goto do_disable
if /i "%ACTION%"=="install" goto do_main
if /i "%ACTION%"=="restore" goto do_main
if /i "%ACTION%"=="status" goto do_main
echo Unknown option "%ACTION%".  Use: install ^| restore ^| status ^| enable ^| disable
goto end

:do_main
echo ==================================================
echo   Modern explorer.exe for Winlator : %ACTION%
echo ==================================================
echo Wine prefix : %MAINARCH%   (windows folder %WIN%)
if /i not "%ACTION%"=="install" goto run_each
if not exist "%SRC%explorer_x86_64.exe" set "STOP=1"
if not exist "%SRC%explorer_i386.exe" set "STOP=1"
if defined STOP echo ERROR: explorer_x86_64.exe and explorer_i386.exe must be next to this .bat
if defined STOP goto end
echo.
echo Replacing Wine's explorer.exe in the container and in Wine's own folders (Z:\opt\...).
echo Originals are kept as explorer.exe.orig.

:run_each
echo.
call :each
echo.
if /i "%ACTION%"=="status" goto end
echo Changed: %COUNT% file(s)    Problems: %FAILS%
echo.
if /i "%ACTION%"=="install" echo Now close the container completely and start it again.
if /i "%ACTION%"=="install" echo If anything goes wrong:  install_explorer.bat restore   (or see RESCUE.txt)
if /i "%ACTION%"=="restore" echo Original explorer.exe restored. Close the container completely and start it again.
goto end

:each
call :act_%ACTION% "%WIN%" %MAINARCH%
call :act_%ACTION% "%WIN%\system32" %MAINARCH%
if exist "%WIN%\syswow64\" call :act_%ACTION% "%WIN%\syswow64" i386
call :winedir "Z:\opt\wine"
for /d %%V in ("Z:\opt\installed-wine\*") do call :winedir "%%~V"
goto :eof

:winedir
call :act_%ACTION% "%~1\lib\wine\x86_64-windows" x86_64
call :act_%ACTION% "%~1\lib\wine\i386-windows" i386
call :act_%ACTION% "%~1\lib64\wine\x86_64-windows" x86_64
goto :eof

rem ---------------------------------------------------------------- install one folder
:act_install
set "D=%~1"
set "A=%~2"
if not exist "%D%\explorer.exe" goto :eof
if not exist "%SRC%explorer_%A%.exe" goto :eof
if exist "%D%\explorer.exe.orig" goto ai_update
ren "%D%\explorer.exe" explorer.exe.orig
if not exist "%D%\explorer.exe.orig" goto ai_fail
goto ai_copy
:ai_update
rem installed before: move our current copy away first (a running exe cannot be overwritten)
if exist "%D%\explorer.exe.prev" del "%D%\explorer.exe.prev" >nul 2>nul
ren "%D%\explorer.exe" explorer.exe.prev
:ai_copy
copy /b /y "%SRC%explorer_%A%.exe" "%D%\explorer.exe" >nul 2>nul
set "S1=" & set "S2="
for %%F in ("%SRC%explorer_%A%.exe") do set "S1=%%~zF"
for %%F in ("%D%\explorer.exe") do set "S2=%%~zF"
if not "%S1%"=="%S2%" goto ai_badcopy
if exist "%D%\explorer.exe.prev" del "%D%\explorer.exe.prev" >nul 2>nul
echo   OK       %D%   [%A%]
set /a COUNT+=1
goto :eof
:ai_badcopy
rem the copy is incomplete: put the previous file back
del "%D%\explorer.exe" >nul 2>nul
if exist "%D%\explorer.exe.prev" ren "%D%\explorer.exe.prev" explorer.exe
if not exist "%D%\explorer.exe" if exist "%D%\explorer.exe.orig" ren "%D%\explorer.exe.orig" explorer.exe
:ai_fail
echo   FAILED   %D%   (read-only or in use) - left as it was
set /a FAILS+=1
goto :eof

rem ---------------------------------------------------------------- restore one folder
:act_restore
set "D=%~1"
if not exist "%D%\explorer.exe.orig" goto :eof
if exist "%D%\explorer.exe.new" del "%D%\explorer.exe.new" >nul 2>nul
if exist "%D%\explorer.exe" ren "%D%\explorer.exe" explorer.exe.new
ren "%D%\explorer.exe.orig" explorer.exe
if not exist "%D%\explorer.exe" goto ar_fail
del "%D%\explorer.exe.new" >nul 2>nul
echo   restored %D%
set /a COUNT+=1
goto :eof
:ar_fail
if exist "%D%\explorer.exe.new" ren "%D%\explorer.exe.new" explorer.exe
echo   FAILED   %D%
set /a FAILS+=1
goto :eof

rem ---------------------------------------------------------------- status of one folder
:act_status
set "D=%~1"
if not exist "%D%\explorer.exe" goto :eof
if exist "%D%\explorer.exe.orig" echo   MODERN   %D%
if not exist "%D%\explorer.exe.orig" echo   original %D%
goto :eof

:do_enable
reg add "HKCU\Software\Wine\Explorer\Shell" /v Enabled /t REG_DWORD /d 1 /f >nul
reg add "HKCU\Software\Wine\Explorer\Shell" /v BootPending /t REG_DWORD /d 0 /f >nul
del "%SystemRoot%\explorer_modern_ui_disabled.txt" >nul 2>nul
echo Modern UI enabled. Close the container completely and start it again.
goto end

:do_disable
reg add "HKCU\Software\Wine\Explorer\Shell" /v Enabled /t REG_DWORD /d 0 /f >nul
echo Modern UI disabled (classic Wine taskbar). Close the container completely and start it again.
goto end

:end
endlocal
