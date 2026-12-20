@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
title Rubler Studio 2 - installation x64
set "RUBLER_HOME=%CD%"
set "RUBLER_BUILD=%LOCALAPPDATA%\Solaryn\RublerBuild2"
set "RUBLER_PACKAGE=%CD%"
if exist "Rubler Studio 2.exe" if exist "Rubler Studio 2.vst3\Contents\x86_64-win\Rubler Studio 2.vst3" goto install
if not exist "CMakeLists.txt" goto fail
echo [1/4] Detection de Visual Studio et CMake...
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
call :detect
if defined VSROOT goto tools
where winget >nul 2>nul || goto missing
echo Installation de Microsoft Build Tools C++ avec WinGet...
winget install -e --id Microsoft.VisualStudio.2022.BuildTools --source winget --override "--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended" 
call :detect
if not defined VSROOT goto missing
:tools
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 || goto fail
cd /d "%RUBLER_HOME%"
set "PATH=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
where cmake >nul 2>nul || goto missing
where ninja >nul 2>nul || goto missing
where ctest >nul 2>nul || goto missing
if not exist "%RUBLER_BUILD%" mkdir "%RUBLER_BUILD%" || goto fail
set "RUBLER_BUILD=%RUBLER_BUILD%\x64-%VSCMD_VER%"
echo [2/4] Compilation x64 de Rubler Studio et du VST3...
cmake --fresh -S . -B "%RUBLER_BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON || goto fail
cmake --build "%RUBLER_BUILD%" --parallel 2 || goto fail
echo [3/4] Verification voice to MIDI, audio et export MIDI...
ctest --test-dir "%RUBLER_BUILD%" -C Release --output-on-failure --no-tests=error || goto fail
set "RUBLER_PACKAGE=%RUBLER_BUILD%\RublerStudio_artefacts\Release"
:install
echo [4/4] Installation. Fermez FL Studio et Rubler avant de continuer.
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $p=$env:RUBLER_PACKAGE; $exe='Rubler Studio 2.exe'; $vst='Rubler Studio 2.vst3'; $app=Join-Path $env:LOCALAPPDATA 'Programs\Rubler Studio 2'; $src=Join-Path $p $vst; $bin=Join-Path $p $exe; if(!(Test-Path -LiteralPath $bin)){$src=Join-Path $p ('VST3\'+$vst); $bin=Join-Path $p ('Standalone\'+$exe)}; if(!(Test-Path -LiteralPath (Join-Path $src 'Contents\x86_64-win\Rubler Studio 2.vst3'))){throw 'VST3 introuvable'}; $dir=Join-Path ([Environment]::GetFolderPath('CommonProgramFiles')) 'VST3'; $robocopy=Join-Path $env:SystemRoot 'System32\robocopy.exe'; $dst=Join-Path $dir $vst; $q=[char]34; $argsCopy=('{0}{1}{0} {0}{2}{0} /E /XJ /R:1 /W:1 /NFL /NDL' -f $q,$src,$dst); $options=@{FilePath=$robocopy;ArgumentList=$argsCopy;Wait=$true;PassThru=$true}; if(!([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){$options.Verb='RunAs'}; $copy=Start-Process @options; if($copy.ExitCode -ge 8){throw 'Fermez FL Studio et relancez le programme'}; New-Item -ItemType Directory -Force -Path $app | Out-Null; Copy-Item -LiteralPath $bin -Destination $app -Force; $dest=Join-Path $dir 'Rubler Studio 2.vst3\Contents\x86_64-win\Rubler Studio 2.vst3'; function CheckCopy($from,$to){$alg=[System.Security.Cryptography.SHA256]::Create(); try{if([BitConverter]::ToString($alg.ComputeHash([IO.File]::ReadAllBytes($from))) -ne [BitConverter]::ToString($alg.ComputeHash([IO.File]::ReadAllBytes($to)))){throw 'Copie invalide'}}finally{$alg.Dispose()}}; CheckCopy (Join-Path $src 'Contents\x86_64-win\Rubler Studio 2.vst3') $dest; CheckCopy $bin (Join-Path $app $exe); $s=(New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath('Programs')) 'Rubler Studio 2.lnk')); $s.TargetPath=Join-Path $app $exe; $s.WorkingDirectory=$app; $s.Save(); Write-Host $dir" || goto fail
echo Installation terminee. FL Studio : Options, Manage plugins, Find installed plugins.
echo Dossier VST3 : "%CommonProgramFiles%\VST3"
if /i "%~1"=="--ci" exit /b 0
start "" "%LOCALAPPDATA%\Programs\Rubler Studio 2\Rubler Studio 2.exe"
pause
popd
exit /b 0
:detect
set "VSROOT="
if not exist "%VSWHERE%" exit /b 0
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.CMake.Project -property installationPath`) do set "VSROOT=%%I"
exit /b 0
:missing
echo Dans Visual Studio Installer, cochez Developpement Desktop en C++, SDK Windows et Outils C++ CMake.
:fail
echo ECHEC. Consultez le message ci-dessus.
if /i not "%~1"=="--ci" pause
popd
exit /b 1
