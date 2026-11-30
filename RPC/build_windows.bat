@echo off
setlocal
where g++ >nul 2>nul
if errorlevel 1 (
  echo ERROR: g++ not found. Use MSYS2 UCRT64 terminal, or add its bin directory to PATH.
  exit /b 1
)
g++ -std=c++17 -O2 -Wall -Wextra -o rpc_server.exe server.cpp -lws2_32
if errorlevel 1 exit /b 1
g++ -std=c++17 -O2 -Wall -Wextra -o rpc_client.exe client.cpp -lws2_32
if errorlevel 1 exit /b 1
g++ -std=c++17 -O2 -Wall -Wextra -pthread -o test_rpc.exe ..\tests\test_rpc.cpp -lws2_32
if errorlevel 1 exit /b 1
echo Build succeeded. Run test_rpc.exe to execute C++ integration tests.
