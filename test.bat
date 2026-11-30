@echo off
setlocal EnableExtensions
cd /d "%~dp0"

set OUT=merken_tests.exe

echo Cleaning previous test artifacts...
if exist %OUT% del /q %OUT%

if not exist obj mkdir obj
if exist obj\*.o del /q obj\*.o

echo Building %OUT%

g++ -std=c++17 -c Tests\main.cpp -I ThirdParty\doctest -o obj\main.o
if errorlevel 1 exit /b 1

for /R Tests %%F in (*_tests.cpp) do (
    echo %%F
    g++ -std=c++17 -c "%%F" -I ThirdParty\doctest -o "obj\%%~nF.o"
    if errorlevel 1 exit /b 1
)

for /R Application %%F in (*.cpp) do (
    echo %%F
    g++ -std=c++17 -c "%%F" -I ThirdParty\doctest -o "obj\%%~nF.o"
    if errorlevel 1 exit /b 1
)

echo Infrastructure\GoogleCalendar\google_calendar_service.cpp
g++ -std=c++17 -c Infrastructure\GoogleCalendar\google_calendar_service.cpp -I ThirdParty\doctest -o obj\google_calendar_service.o
if errorlevel 1 exit /b 1

echo Infrastructure\GoogleAuth\google_pkce.cpp
g++ -std=c++17 -c Infrastructure\GoogleAuth\google_pkce.cpp -I ThirdParty\doctest -o obj\google_pkce.o
if errorlevel 1 exit /b 1

echo Infrastructure\GoogleAuth\google_client_config.cpp
g++ -std=c++17 -c Infrastructure\GoogleAuth\google_client_config.cpp -I ThirdParty\doctest -o obj\google_client_config.o
if errorlevel 1 exit /b 1

echo Infrastructure\GoogleAuth\google_auth_service.cpp
g++ -std=c++17 -c Infrastructure\GoogleAuth\google_auth_service.cpp -I ThirdParty\doctest -o obj\google_auth_service.o
if errorlevel 1 exit /b 1

echo Infrastructure\Platform\winsock_loopback_receiver.cpp
g++ -std=c++17 -c Infrastructure\Platform\winsock_loopback_receiver.cpp -I ThirdParty\doctest -o obj\winsock_loopback_receiver.o
if errorlevel 1 exit /b 1

echo Infrastructure\Platform\windows_browser_launcher.cpp
g++ -std=c++17 -c Infrastructure\Platform\windows_browser_launcher.cpp -I ThirdParty\doctest -o obj\windows_browser_launcher.o
if errorlevel 1 exit /b 1

echo Infrastructure\GeminiApi\gemini_api_service.cpp
g++ -std=c++17 -c Infrastructure\GeminiApi\gemini_api_service.cpp -I ThirdParty\doctest -o obj\gemini_api_service.o
if errorlevel 1 exit /b 1

echo Infrastructure\GrokApi\grok_api_service.cpp
g++ -std=c++17 -c Infrastructure\GrokApi\grok_api_service.cpp -I ThirdParty\doctest -o obj\grok_api_service.o
if errorlevel 1 exit /b 1

echo Linking...
g++ obj\main.o obj\google_calendar_service.o obj\google_pkce.o obj\google_client_config.o obj\google_auth_service.o obj\winsock_loopback_receiver.o obj\windows_browser_launcher.o obj\gemini_api_service.o obj\grok_api_service.o obj\*_tests.o obj\*_usecase.o -lws2_32 -lole32 -o %OUT%
if errorlevel 1 exit /b 1

echo Running %OUT%
%OUT%
exit /b %ERRORLEVEL%
