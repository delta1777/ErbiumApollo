@echo off
rem Builds ErbiumApollo.dll (Release, x64) into the "out" folder.
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" echo Visual Studio 2022 with "Desktop development with C++" is needed. & exit /b 1
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"
if not defined MSBUILD echo MSBuild was not found. & exit /b 1
"%MSBUILD%" "%~dp0Erbium\Erbium.vcxproj" /t:Build /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 "/p:SolutionDir=%~dp0\" "/p:OutDir=%~dp0out\\" "/p:IntDir=%~dp0build\\" /p:TargetName=ErbiumApollo /m /v:m /nologo
if errorlevel 1 exit /b 1
echo Done: %~dp0out\ErbiumApollo.dll
