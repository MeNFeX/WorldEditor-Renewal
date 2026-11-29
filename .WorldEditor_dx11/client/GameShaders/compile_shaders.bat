@echo off
REM ======
REM  Copiaza GameShaders DX11 in pack root (nu in client).
REM  Sursa: srcs\client\GameShaders\DX11
REM  Dest:  tools\FoxFSArchiver\source\root\shaders
REM  Retry pe "user-mapped section" (client/VS/indexer tine fisierul deschis).
REM ======
setlocal EnableExtensions EnableDelayedExpansion

set "SRC=%~dp0"
if "%SRC:~-1%"=="\" set "SRC=%SRC:~0,-1%"

set "ROOT=%SRC%\..\..\.."
for %%I in ("%ROOT%") do set "ROOT=%%~fI"

set "DX11_SRC=%SRC%\DX11"
set "DST=%ROOT%\tools\FoxFSArchiver\source\root\shaders"

if not exist "%DX11_SRC%" (
	echo [EROARE] Lipseste %DX11_SRC%
	pause
	exit /b 1
)

if not exist "%DST%" mkdir "%DST%"

echo SRC : %DX11_SRC%
echo DST : %DST%
echo.
echo Daca FAILED: inchide clientul Metin2 / Visual Studio si ruleaza iar.
echo.

set /a OK=0
set /a FAIL=0
for %%f in ("%DX11_SRC%\*.hlsl") do (
	set "COPIED=0"
	for /L %%r in (1,1,8) do (
		if !COPIED! EQU 0 (
			copy /Y "%%f" "%DST%\%%~nxf.new" >nul 2>&1
			if not errorlevel 1 (
				move /Y "%DST%\%%~nxf.new" "%DST%\%%~nxf" >nul 2>&1
				if not errorlevel 1 (
					set COPIED=1
				)
			)
			if !COPIED! EQU 0 (
				copy /Y "%%f" "%DST%\%%~nxf" >nul 2>&1
				if not errorlevel 1 set COPIED=1
			)
			if !COPIED! EQU 0 ping -n 1 -w 250 127.0.0.1 >nul
		)
	)
	if exist "%DST%\%%~nxf.new" del /F /Q "%DST%\%%~nxf.new" >nul 2>&1
	if !COPIED! EQU 1 (
		echo   OK: %%~nxf
		set /a OK+=1
	) else (
		echo   FAILED: %%~nxf  ^(inchide jocul/VS, apoi iar compile_shaders.bat^)
		set /a FAIL+=1
	)
)

echo.
echo === OK %OK%  FAILED %FAIL% ===
if %FAIL% GTR 0 (
	echo Pack NU e complet. Inchide Metin2.exe si Visual Studio, apoi ruleaza iar acest BAT.
	pause
	exit /b 1
)
echo Pack root ca sa intre in pack. NU se mai scrie CSO in client-test.
pause
exit /b 0
