@echo off
setlocal
cd /d "%~dp0"
set "finder=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%I in (`"%finder%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "toolsDir=%%I"
if not defined toolsDir (
  echo Visual Studio C++ Build Tools not found.
  exit /b 1
)
call "%toolsDir%\VC\Auxiliary\Build\vcvarsall.bat" x86
if errorlevel 1 exit /b 1
if not exist release mkdir release
if not exist release\marker-obj mkdir release\marker-obj
cl /nologo /c /O2 /GL /MD /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DMARKERPATCH_EXPORTS /DUNICODE /D_UNICODE /I include /Forelease\marker-obj\ include\safetyhook\Zydis.c
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++latest /O2 /GL /MD /EHsc /LD /DWIN32 /DNDEBUG /D_WINDOWS /D_USRDLL /DMARKERPATCH_EXPORTS /DUNICODE /D_UNICODE /I include /Forelease\marker-obj\ src\dllmain.cpp include\imgui\imgui.cpp include\imgui\imgui_draw.cpp include\imgui\imgui_impl_dx9.cpp include\imgui\imgui_impl_win32.cpp include\imgui\imgui_tables.cpp include\imgui\imgui_widgets.cpp include\safetyhook\safetyhook.cpp release\marker-obj\Zydis.obj /link /LTCG /DEF:src\dinput8.def /OUT:release\dinput8.dll /IMPLIB:release\marker-obj\dinput8.lib /LIBPATH:lib winmm.lib imm32.lib version.lib setupapi.lib d3d9.lib user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib mmdevapi.lib
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++17 /O2 /MT /W4 /EHsc /LD patch.cpp /Forelease\ /link /DEF:patch.def /OUT:release\xinput1_3.dll /IMPLIB:release\patch.lib hid.lib setupapi.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /utf-8 /std:c++17 /O2 /MD /W4 /EHsc /I include diagnostics.cpp test.cpp /Forelease\ /FeDualSenseDiagnostics.exe /link /SUBSYSTEM:WINDOWS /ENTRY:wmainCRTStartup /LIBPATH:lib SDL3-static.lib winmm.lib imm32.lib version.lib setupapi.lib user32.lib gdi32.lib gdiplus.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib
if errorlevel 1 exit /b 1
start "" /wait "%~dp0DualSenseDiagnostics.exe" --verify
if errorlevel 1 exit /b 1
exit /b 0
exit /b %errorlevel%
