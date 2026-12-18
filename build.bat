@echo off
REM Build SafePath with MinGW GCC (run this file from the SafePath folder)
gcc -std=gnu99 -Wall -Wextra -o SafePath.exe main.c shared.c reports.c chatbot.c passenger.c driver.c police.c admin.c
if errorlevel 1 (
    echo.
    echo BUILD FAILED
) else (
    echo.
    echo Build successful. Start the program with:  SafePath.exe
)
