# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

MiniWinrar builds one Windows CLI, `MiniWinrar` (C++14, MSVC v143), that compresses (raw DEFLATE via zlib by default, or LZMA2 via the LZMA SDK with `--compression lzma`) and encrypts (AES-256-CBC + HMAC-SHA256 per 1 MiB chunk, session key wrapped with RSA-3072 OAEP-SHA256) a file or folder into a `.mwr` archive, and decrypts it back with metadata restored. Crypto is Windows CNG (`bcrypt.lib`, `crypt32.lib`); no external crypto library, no CMake/vcpkg/NuGet. It is a learning project: user-facing docs are bilingual (`docs/en`, `docs/vi`), with `README.md` (English) as the entry point.

## Build

Run from a Developer PowerShell for VS 2022 at the repo root:

```powershell
msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x64 /m   # -> Bin\x64\Release\MiniWinrar.exe
msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x86 /m   # -> Bin\Win32\Release\MiniWinrar.exe
msbuild MiniWinrar.sln /t:TestTask /p:Configuration=Release /p:Platform=x64 /m
```

Compression variants: `/p:MwrCompression=both|zlib|lzma` (default `both`, in `MwrCompression.props`, imported by `MiniWinrar` and `TestTask`). It sets the macros `MWR_WITH_ZLIB`/`MWR_WITH_LZMA` (0/1), compiles and links only the chosen brick(s), and writes to `Bin\<Platform>\<Configuration>-zlib|-lzma\` for the single-library builds. `app/main.cpp` is the only code that reads the macros; TestTask skips rows whose `needs` mode is missing from `MiniWinrar version`.

Output goes to `Bin\<Platform>\<Configuration>\`, intermediates to `<project>\Obj\`. Projects: `MiniWinrar` (the app), `zlib` and `lzma` (static libs built from the unmodified sources in `external/zlib-1.3.1` and `external/lzma-25.01/C`, the latter trimmed to the files the build needs), `TestTask` (table-driven CLI tests). Builds are expected to stay at 0 warnings at `/W4`. Runtime library is the static CRT in every project: `/MTd` (Debug), `/MT` (Release); all four projects must match or the link fails with LNK2038.

## Tests and checks

- `bench_mwr.bat` (repo root, one file, plain cmd): end-to-end test and benchmark. It creates its own keystore and key in `verify\bench`, generates data (`--mb N`, default 200; or `--data <path>`), runs `encrypt`/`info`/`decrypt` for each mode in `--comp` (default: `none` plus the modes `MiniWinrar version` lists), checks every restored file with `fc /b`, and writes a Markdown table to `verify\bench-report.md` (overwritten) and appends a run log (each `MiniWinrar` command, exit code, time, output on failure) to `verify\bench-log.txt` (`--log FILE`). Other options: `--exe <path>`, `--runs N`, `--keep`, `--work`, `--report`. Exit 0 = all OK, 1 = a mode failed, 2 = setup error. Quick check: `bench_mwr.bat --mb 20`. Details: `docs/en/TESTING.md`.
- `TestTask.exe` (next to `MiniWinrar.exe` in `Bin\...`): each test is one row of `kTests` in `TestTask/TestTask.cpp`. `TestTask list` lists them, `TestTask <n>` runs one test, `TestTask check <exit> <args...>` tries arbitrary arguments.
- The layer include rules below are not checked by a tool: review every new `#include` against them.
- Formatting: the repo `.clang-format` (Google-based, 4-space indent, 120 columns, Allman braces, one statement per line).
- After a behavior change, run `bench_mwr.bat --exe ...` on x64/x86 × Release/Debug. Record evidence in `docs/vi/VERIFICATION_LOG.md` when it is a verification milestone.

## Architecture ("lego" layers under `MiniWinrar/`)

- `core/`: standard C++ only, with no Windows or zlib headers. It holds the interfaces (`FileSystem.h` → `IFileSystem`, `Compression.h` → `ICompressionCodec`, `Crypto.h` → `ICipherSuite`/`IKeyFactory`/`IRandom`, `KeyStore.h` → `IKeyStore`), the pipeline (`Encryptor`, `Decryptor`, `FileFormat`), `Components` (`AlgorithmRegistry`), and utilities (`Error`, `Bytes`, `Utf8`, `Time`, `KeyId`, `Metadata`).
- `platform/windows/`: shared Windows helpers. `WinHandles.h` has the RAII handles. `WinError` maps `GetLastError()`/`NTSTATUS` to an `ErrorCode` plus a message.
- `bricks/<name>/`: one implementation per folder (`win32fs`, `cng`, `zlib`, `lzma`, `store`, `folderkeystore`). `bricks/lzma` runs the SDK's pull-style encoder on a worker thread (SDK `Threads.h`) fed by `Feed()` through a bounded queue. A brick includes only `core/`, its own folder and its own library's headers (e.g. `zlib.h`, the LZMA SDK headers, Windows SDK for `win32fs`/`cng`). A brick never includes another brick.
- `app/main.cpp` is the composition root. `struct Bricks` owns every brick, and `Assemble()` registers them in the `AlgorithmRegistry`. The file also handles CLI parsing and the mapping from `ErrorCode` to exit code (0 ok, 1 usage, 2 bad format, 3 not found, 4 auth/MAC failure, 5 I/O, 6 internal).

The `.mwr` header stores 3 algorithm ID bytes (`SymAlgo`, `KeyWrapAlgo`, `CompressionAlgo`). On read, the registry resolves each ID to a brick, and an unknown ID is rejected. To add an algorithm, create a new brick with a new ID, add its files to `MiniWinrar.vcxproj`/`.filters`, then add a member to `Bricks` and one `Add(...)` line in `Assemble()`. Leave `core/` unchanged.

The byte layout is specified in `docs/en/FORMAT_SPEC.md` (FormatVersion 2, `core/FileFormat.h`). A format change must bump `kFormatVersion` and keep older `.mwr` files and the existing keystore readable (backward compatibility is verified). Key ID = SHA-256 of the public key. Decryption writes to a staging folder and moves the result into place, so a failure leaves no partial output. Entry paths are validated against traversal, drive prefixes, reserved names and ADS.

## Error handling (no exceptions)

Functions that can fail return `mwr::ErrorCode` (`kOk` = success) and pass results through out parameters. On failure they call `SetError(code)` or `SetError(code, "message")` and return the code. `main` prints `LastErrorMessage()`. Third-party errors are translated next to the call: Windows errors in `platform/windows/WinError`, zlib errors in `bricks/zlib/DeflateCodec.cpp`. Do not add `throw`, `Status`/`Result` types, `assert`/`abort` or GSL.

## Conventions

- Code (identifiers, comments, CLI and error strings) is English only. Docs and chat may be Vietnamese.
- Important code carries Doxygen comments (`///`, `@brief`) that explain the technical terms they use. New terms also go into `docs/en/GLOSSARY.md` and `docs/vi/GLOSSARY.md`.
- File-local helpers are `static` functions. Do not use anonymous `namespace { }`, and keep file-local class names unique.
- A doc change should be made in both `docs/en/` and `docs/vi/` (and in `README.md` / `docs/vi/README.md`).
- `TASK_ANALYSIS.md` and `STEPS.md` (Vietnamese) track the task plan and progress, in the formats defined by `MASTER OUTPUT TEMPLATE.txt` and `INTEGRATION RULES.txt`. The original assignment `Task.txt` is kept locally only (gitignored, not in the repository).
- `.claude/` is gitignored: it holds project-agnostic skills that the user copies between projects.
- Do not commit or push unless asked. Commits carry no Claude co-author trailer.
