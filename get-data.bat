@echo off
rem Downloads what REAL TIME needs beside the program: the film's data, 3.4 GB, once.
rem Stop it whenever you like and start it again: it goes on where it was.
setlocal
title REAL TIME: get-data
cd /d "%~dp0"
set "FROM=https://github.com/salihmarangoz/real-time/releases/download/v1.0"
if defined REAL_TIME_FROM set "FROM=%REAL_TIME_FROM%"
set "SYS=%SystemRoot%\System32"
if not exist "%SYS%\curl.exe" goto old
if not exist "%SYS%\tar.exe" goto old
if not exist get-data.txt goto apart
if not exist assets mkdir assets
if not exist assets goto readonly
rem get-data.txt: every part's SHA-256, its size, the size of what is in it, its name
for /f "usebackq tokens=1-4" %%a in ("get-data.txt") do (
  call :part %%a %%b %%d
  if errorlevel 1 goto stopped
)
echo.
echo All is here. Start real-time.exe.
if not defined NOPAUSE pause
exit /b 0

:part
if exist assets\parts.txt "%SYS%\findstr.exe" /c:"%1" assets\parts.txt >nul && echo %3: already here&& exit /b 0
set "AGAIN="
:load
echo.
echo %3
set "STILL=0"
:more
call :size "%3.part"
if %HAVE% geq %2 goto whole
set "HAD=%HAVE%"
"%SYS%\curl.exe" --fail --location --continue-at - --progress-bar --output "%3.part" "%FROM%/%3"
if not errorlevel 1 goto whole
rem a connection that breaks is taken up again, as long as something still comes
call :size "%3.part"
set /a STILL+=1
if %HAVE% gtr %HAD% set "STILL=0"
if %STILL% geq 5 (
  echo Nothing comes any more. Start get-data.bat again later: it goes on where it was.
  exit /b 1
)
"%SYS%\ping.exe" -n 4 127.0.0.1 >nul
goto more
:whole
echo checking ...
"%SYS%\certutil.exe" -hashfile "%3.part" SHA256 | "%SYS%\findstr.exe" /i /c:"%1" >nul
if not errorlevel 1 goto unpack
del "%3.part"
if defined AGAIN (
  echo It didn't arrive whole. Please try again later.
  exit /b 1
)
set "AGAIN=1"
echo It didn't arrive whole: once more.
goto load
:unpack
echo unpacking ...
"%SYS%\tar.exe" -xf "%3.part"
if errorlevel 1 (
  echo It couldn't be unpacked. Are there 8 GB free on this disk?
  exit /b 1
)
echo %1>>assets\parts.txt
del "%3.part"
exit /b 0

:size
set "HAVE=0"
if exist %1 for %%f in (%1) do set "HAVE=%%~zf"
exit /b 0

:old
echo This Windows has no curl or tar: it is older than Windows 10, version 1803.
goto stopped
:apart
echo get-data.txt is missing. Please unpack the whole zip file first, then start get-data.bat in the unpacked folder.
goto stopped
:readonly
echo Nothing can be written in this folder.
:stopped
echo.
if not defined NOPAUSE pause
exit /b 1
