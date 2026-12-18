@echo off
rem Run this from an "x64 Native Tools Command Prompt for VS" (search for it
rem in the Start menu after installing Visual Studio / Build Tools with the
rem "Desktop development with C++" workload).
cl /EHsc /std:c++20 /O2 /DUNICODE /D_UNICODE main.cpp user32.lib gdi32.lib dwmapi.lib /link /SUBSYSTEM:WINDOWS /OUT:astrlxz_checker.exe
