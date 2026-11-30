# Practical Work 2 - RPC File Transfer (C++17 / Windows)

This version uses **C++17 throughout the application and test suite**. The test suite is implemented in `tests/test_rpc.cpp`; no additional scripting language is required.

## What it implements

The client calls `BeginUpload`, `WriteChunk`, and `FinishUpload` through a C++ client stub. Each call becomes a binary request sent over a TCP connection; the server dispatcher interprets it and sends a result back. The server writes to a temporary file, checks the byte count and FNV-1a checksum, then renames the file when the upload is complete.

This is a custom RPC service implemented over TCP. It uses handwritten stubs, message encoding, and request dispatching; it does not use gRPC, ONC RPC, or code generated from an IDL. Confirm with the lecturer if a standard RPC framework is required.

## Project files

```text
Practical_2_RPC_CPP_Windows_FINAL/
  RPC/
    rpc.hpp              C++ socket and message-format helpers
    client_stub.hpp      C++ client-side RPC calls
    server_core.hpp      C++ server RPC handlers
    client.cpp           Command-line client
    server.cpp           Receiving server
    build_windows.bat    Optional Windows build script
  tests/
    test_rpc.cpp         Native C++17 network integration tests
  02.rpc.file.transfer.tex    LaTeX report, with all six group members
  docs/
    02.rpc.file.transfer.pdf  Compiled report
  GROUP_MEMBERS.md
  START_HERE_VI.md
  README.md
```

Only the application and test source code are considered program source files; they are all C++17 (`.cpp` and `.hpp`). The `.bat` file is a Windows build helper, while `.tex`, `.pdf`, and `.md` are documentation.

## Setup on Windows (no Ubuntu needed)

1. Install MSYS2 from https://www.msys2.org/.
2. Launch **MSYS2 UCRT64** from the Windows Start menu.
3. Run `pacman -Syu`. If requested to restart the terminal, reopen UCRT64 and update again.
4. Run `pacman -S mingw-w64-ucrt-x86_64-gcc`.
5. Check `g++ --version`.
6. Use VS Code to open the `RPC` directory. Navigate there in UCRT64, for example:

```bash
cd /c/Users/YourName/Downloads/Practical_2_RPC_CPP_Windows_FINAL/RPC
```

## Build in MSYS2 UCRT64

```bash
g++ -std=c++17 -O2 -Wall -Wextra server.cpp -o rpc_server.exe -lws2_32
g++ -std=c++17 -O2 -Wall -Wextra client.cpp -o rpc_client.exe -lws2_32
g++ -std=c++17 -O2 -Wall -Wextra -pthread ../tests/test_rpc.cpp -o test_rpc.exe -lws2_32
```

Alternatively, run `build_windows.bat` from Windows Command Prompt if `g++` is available in PATH. The batch file is a build helper, not Python code.

## Transfer a file manually

Open two MSYS2 UCRT64 terminal windows in `RPC`.

**Terminal A: start the server**

```bash
./rpc_server.exe
```

**Terminal B: create and upload a sample file**

```bash
printf 'Hello RPC file transfer!\n' > demo.txt
./rpc_client.exe demo.txt
```

The received file will appear at `RPC/received/demo.txt`, relative to the server's current directory. To verify that it matches the original, run this in Windows PowerShell:

```powershell
Get-FileHash .\demo.txt -Algorithm SHA256
Get-FileHash .\received\demo.txt -Algorithm SHA256
```

The two output hashes should be identical. To upload `demo.txt` again, delete `received/demo.txt` first because overwriting is deliberately disabled.

## Run the native C++ tests

With the server **not** required to be running, execute the test program inside `RPC`:

```bash
./test_rpc.exe
```

`test_rpc.exe` starts an independent local server in a C++ thread for each case, uses the same real network protocol and client stub, then removes its temporary test data. It covers:

1. Text file transfer
2. Empty file transfer
3. 180,000-byte binary file transfer (multiple chunks)
4. Refusal to overwrite an existing destination
5. Rejection of unsafe filenames
6. Detection of a wrong checksum, with cleanup
7. Rejection of a transfer with missing bytes
8. Rejection of an oversized data block

The **8 C++ integration tests passed when compiled and run on Linux** in the creation environment. This is not a claim that Windows was tested. The Windows `.exe` files must still be compiled and checked on your own machine.

## Known limitations

- The server is bound to `127.0.0.1` by default; it accepts one connection at a time.
- Only simple ASCII filenames are accepted (letters, digits, `.` `_` `-`).
- Files are sent in 64 KiB chunks, but transfers cannot be resumed after disconnection.
- FNV-1a is an accidental-corruption check, not a cryptographic security mechanism.
- The service does not support authentication, encryption, or Internet-facing deployment.

## Report and submission

- The LaTeX source is `02.rpc.file.transfer.tex` and its PDF is in `docs/`.
- **Compile with XeLaTeX** (for correct Vietnamese names; the document uses the Noto Serif font).
- The six group members and their student IDs are in the report. Nguyễn Mai Hùng is identified as the group leader. No group number is used.
- The actual per-member work allocation was not supplied. Please complete the contributions statement honestly before the final upload.
- The slide also requests pushing the report to the corresponding forked GitHub repository. Moodle requests the PDF compiled from LaTeX.
