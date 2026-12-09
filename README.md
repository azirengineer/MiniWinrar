<div align="center">

# 🗜️🔐 MiniWinrar

**Compress and encrypt a file or a whole folder, WinRAR-style**
One **C++** program (`MiniWinrar`) for both encryption and decryption · Hybrid encryption **RSA-OAEP + AES-256**

![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20x86-0078D6?logo=windows&logoColor=white)
![C++](https://img.shields.io/badge/C%2B%2B-14-00599C?logo=cplusplus&logoColor=white)
![Windows CNG](https://img.shields.io/badge/crypto-Windows%20CNG-0078D6?logo=windows&logoColor=white)
![zlib](https://img.shields.io/badge/zlib-1.3.1-6D4C41)
![LZMA SDK](https://img.shields.io/badge/LZMA%20SDK-25.01-2E7D32)
![Visual Studio](https://img.shields.io/badge/Visual%20Studio-2022-5C2D91?logo=visualstudio&logoColor=white)

**English** · [Tiếng Việt](docs/vi/README.md) · [Documentation](docs/README.md)

</div>

---

## 📑 Contents

- [Introduction](#-introduction)
- [Features](#-features)
- [Quick start](#-quick-start)
- [Build](#-build)
- [Usage](#-usage)
- [Project layout](#-project-layout)
- [Verification](#-verification)
- [Benchmark](#-benchmark)
- [Limitations](#-limitations)
- [Third-party licenses](#-third-party-licenses)

---

## 📖 Introduction

MiniWinrar is **one** command-line tool, `MiniWinrar` (C++14, Windows CNG, zlib, LZMA SDK), with three parts:

| Part | Role |
| --- | --- |
| **Key management** | Generate several RSA-3072 key pairs (each with its own **Key ID**); import other people's Public Keys (encryption only); export a Public Key to share |
| **Encrypt** | Compress and encrypt a file or a whole folder; only the recipient's **Public Key** is needed |
| **Decrypt** | Find the **Private Key** by the Key ID in the Header, decrypt, decompress, restore metadata |

Every `.mwr` file uses its own random **Session Key**. The Session Key is encrypted with the recipient's **Public Key** and **stored in the Header**, so only the holder of the matching **Private Key** can open the file.

| Document | Content |
| --- | --- |
| [ARCHITECTURE.md](docs/en/ARCHITECTURE.md) | Data flow, "lego" architecture, error reporting, adding a brick |
| [USAGE.md](docs/en/USAGE.md) | Full examples, common errors, `MiniWinrar info` output |
| [FORMAT_SPEC.md](docs/en/FORMAT_SPEC.md) | The `.mwr` file format, byte by byte |
| [SECURITY.md](docs/en/SECURITY.md) · [DESIGN_RATIONALE.md](docs/en/DESIGN_RATIONALE.md) | Security mechanisms; why each algorithm and parameter was chosen |
| [TESTING.md](docs/en/TESTING.md) | `bench_mwr.bat`: one-file test and benchmark script (round trips + table), with examples |
| [All documents](docs/README.md) | UML, glossary, verification log, evaluation report… |

## ✨ Features

- 📁 **Whole folders**: keeps the directory tree, including empty folders; skips symlinks/junctions.
- 🗜️ **"Solid" compression** before encryption: raw DEFLATE (default, fast), LZMA2 (`--compression lzma`, smaller archives than WinRAR on real data, see [deflate vs lzma vs WinRAR](#deflate-vs-lzma-vs-winrar)), or none (`--compression none`).
- 🔐 **Authenticated encryption**: AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC) per 1 MiB chunk, so large files never have to fit in RAM. Optional `--no-mac` writes AES-256-CBC only (not recommended: modifications are not detected, see [SECURITY.md](docs/en/SECURITY.md#archives-without-mac---no-mac)).
- 🔑 **Hybrid encryption**: the 64-byte Session Key is encrypted with RSA-3072 OAEP-SHA256 and stored in the Header.
- 🗂️ **Several keys**, each with Key ID = SHA-256(Public Key); decryption picks the key automatically by Key ID.
- 🕒 **Metadata restore**: atime, mtime (millisecond precision); ctime is stored and shown.
- 🛡️ **Safe decryption**: detects modified or truncated files, blocks path traversal, writes through a staging folder so a failure leaves no partial output.
- 🧱 **No exceptions, no external crypto library**: functions return an `ErrorCode`; cryptography uses Windows CNG, built into the OS.
- 🧩 **Lego-style assembly**: file system, compression, cryptography and key store are "bricks" that can be replaced without touching the core ([ARCHITECTURE.md](docs/en/ARCHITECTURE.md)).

## 🚀 Quick start

```powershell
git clone https://github.com/azirengineer/MiniWinrar.git
cd MiniWinrar
msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x64 /m

$mwr = ".\Bin\x64\Release\MiniWinrar.exe"
& $mwr keygen --name demo                       # prints the Key ID
& $mwr encrypt .\docs --key <keyid> --out .\docs.mwr
& $mwr decrypt .\docs.mwr --out .\restored
```

## 🔧 Build

| Component | Version |
| --- | --- |
| Visual Studio 2022 | Workload **Desktop development with C++** (toolset v143, C++14) |
| Windows | 8 or later (uses `CNG_RSA_PRIVATE_KEY_BLOB` to read/write Private Keys) |

Cryptography uses Windows CNG (`bcrypt.dll`, `crypt32.dll`); the zlib and LZMA SDK sources are in `external/`; no CMake, vcpkg or NuGet needed. Every project links the C/C++ runtime statically (Runtime Library `/MT` in Release, `/MTd` in Debug), so `MiniWinrar.exe` runs on a machine without the Visual C++ Redistributable.

- **Visual Studio:** open `MiniWinrar.sln`, choose `Release | x64` or `Release | x86`, then **Build Solution** (Ctrl+Shift+B).
- **Developer PowerShell for VS 2022:**

  ```powershell
  msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x64 /m   # 64-bit → Bin\x64\Release\MiniWinrar.exe
  msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x86 /m   # 32-bit → Bin\Win32\Release\MiniWinrar.exe
  ```

### Choosing the compression libraries (`MwrCompression`)

`MiniWinrar` can be built with deflate (zlib), lzma (LZMA SDK) or both. The MSBuild property `MwrCompression` (default `both`, set in [`MwrCompression.props`](MwrCompression.props)) becomes the preprocessor macros `MWR_WITH_ZLIB` / `MWR_WITH_LZMA` (`1` or `0`); only the selected library is compiled and linked.

| `MwrCompression` | Macros | `--compression` | Default | Output |
| --- | --- | --- | --- | --- |
| `both` | `MWR_WITH_ZLIB=1;MWR_WITH_LZMA=1` | `deflate`, `lzma`, `none` | deflate | `Bin\x64\Release\` |
| `zlib` | `MWR_WITH_ZLIB=1;MWR_WITH_LZMA=0` | `deflate`, `none` | deflate | `Bin\x64\Release-zlib\` |
| `lzma` | `MWR_WITH_ZLIB=0;MWR_WITH_LZMA=1` | `lzma`, `none` | lzma | `Bin\x64\Release-lzma\` |

```powershell
msbuild MiniWinrar.sln /t:"MiniWinrar;TestTask" /p:Configuration=Release /p:Platform=x64 /p:MwrCompression=zlib /m
```

In Visual Studio, change the `MwrCompression` line in `MwrCompression.props`. A build without a library cannot read archives made with it (`Unsupported CompressionAlgo 2` or `3`, exit 2); the file format does not change. `TestTask` skips the rows of a missing mode and `bench_mwr.bat` measures only the modes listed by `MiniWinrar version`.

## 📘 Usage

**Key management**

| Command | Description |
| --- | --- |
| `MiniWinrar keygen [--name <name>]` | Generate a new RSA-3072 key pair (Public + Private Key) |
| `MiniWinrar keys list` | List keys: `pair` = can decrypt, `public` = encrypt only |
| `MiniWinrar keys export <keyid> --out <dir>` | Write `<keyid>.pub.pem` (Public Key only) to send to someone |
| `MiniWinrar keys import <file.pub.pem> [--name <name>]` | Add someone else's Public Key (files containing a Private Key are refused) |
| `MiniWinrar keys delete <keyid> [--yes]` | Delete a key (asks for confirmation without `--yes`) |

**Encryption and decryption**

| Command | Description |
| --- | --- |
| `MiniWinrar encrypt <file or folder> --key <keyid> [--out <file.mwr>] [--compression deflate\|lzma\|none] [--no-mac]` | Compress and encrypt; writes `<input>.mwr` and uses `deflate` by default (`lzma`: smaller, slower, about 400 MB of memory). `--no-mac`: AES-256-CBC without HMAC (prints a warning; changes to the file are not detected) |
| `MiniWinrar decrypt <file.mwr> [--out <dir>] [--overwrite]` | Decrypt, decompress, restore metadata; extracts next to the `.mwr` file by default |
| `MiniWinrar info <file.mwr> [--verbose]` | Show the Header; with the Private Key, also the entry list |
| `MiniWinrar version` | List the installed bricks |

Common option: `--keystore <dir>` (or the `MWR_KEYSTORE` environment variable) selects the key folder; the default is `%APPDATA%\MiniWinrar\keystore\`.

**Exit codes**

| Code | Meaning |
| :---: | --- |
| `0` | Success |
| `1` | Usage error (command, option, Key ID) |
| `2` | Invalid file format (signature, version, unsafe entry path, damaged compressed data…) |
| `3` | Key or file not found |
| `4` | Wrong key, or file modified/truncated (MAC mismatch) |
| `5` | I/O error (including an existing target without `--overwrite`) |
| `6` | Internal error (a bug in `MiniWinrar`) |

> ⚠️ `encrypt` overwrites an existing target `.mwr` file without asking. Never point `--out` at the source file (F-01, F-02 in [EVALUATION_REPORT.md](docs/en/EVALUATION_REPORT.md)).

Step-by-step examples (sending a file to someone, no compression, a separate keystore…) and common errors: **[USAGE.md](docs/en/USAGE.md)**.

## 📂 Project layout

```text
MiniWinrar/
├── MiniWinrar.sln
├── MiniWinrar/            # the MiniWinrar program (C++14)
│   ├── core/       #   core: interfaces + pipeline, standard C++ only
│   ├── platform/   #   shared Windows helpers (RAII handles, error codes)
│   ├── bricks/     #   bricks: win32fs, cng, zlib, lzma, store, folderkeystore
│   └── app/        #   main.cpp: assembly + command line
├── zlib/           # zlib.vcxproj        → zlib.lib (static)
├── lzma/           # lzma.vcxproj        → lzma.lib (static)
├── external/       # zlib 1.3.1 and LZMA SDK 25.01 (C/ part) sources (unmodified)
├── docs/           # documentation: en/ (English), vi/ (Vietnamese)
├── Bin/            # build output: Bin\<Platform>\<Configuration>\ (MiniWinrar.exe, zlib.lib, lzma.lib); <project>\Obj\ holds intermediate files
├── TASK_ANALYSIS.md, STEPS.md   # task analysis and module/function plan (Vietnamese)
└── bench_mwr.bat   # test + benchmark: creates a key and data, writes a Markdown table (docs/en/TESTING.md)
```

## ✅ Verification

| Item | Result |
| --- | --- |
| `bench_mwr.bat` on all 4 builds (x64/x86 × Release/Debug), `none`/`deflate`/`lzma` | ✅ every restored file identical, every exit code 0 |
| Build at warning level `/W4` | ✅ 0 warnings, 0 errors |
| Round trip (empty file, large file, Unicode names, nested folders), cross x64 ↔ x86 | ✅ identical to the original (content, atime/mtime to the ms) |
| Modified / truncated file, wrong key | ✅ rejected with the right exit code, nothing left behind |
| Malicious archives (`..`, `C:/`, `CON`, `a:stream`…) | ✅ rejected, nothing written to disk |
| Backward compatibility: `.mwr` files and keystore of the previous version | ✅ decrypted correctly; recomputed Key IDs match |

How to run the tests: [TESTING.md](docs/en/TESTING.md). Commands run and their real output (Vietnamese): [VERIFICATION_LOG.md](docs/vi/VERIFICATION_LOG.md). Automated evaluation of 2026-12-08 (709 PASS, 16 WARN, 4 FAIL; all 4 FAILs are finding F-01): [EVALUATION_REPORT.md](docs/en/EVALUATION_REPORT.md).

## 📊 Benchmark

Run `bench_mwr.bat` (repository root, plain cmd, one file). It creates its own key and a generated data set (or uses `--data <folder>`), runs `encrypt`, `info` and `decrypt` for every compression mode, checks that every restored file equals the original, and writes a Markdown table to `verify\bench-report.md` and a run log to `verify\bench-log.txt`. Options and details: [TESTING.md](docs/en/TESTING.md).

Default run on 2026-12-09: x64 Release, a desktop PC. Generated data: 406 files, 202.8 MB (50 % text, 30 % random bytes, 20 % folder tree of small files). `MiniWinrar version` starts in 11 ms.

| Compression | Data MB | Archive MB | Saved % | Encrypt s | Encrypt MB/s | Decrypt s | Decrypt MB/s | Check |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| none | 202.8 | 202.9 | 0.0 | 0.52 | 390.1 | 0.66 | 307.3 | OK |
| deflate | 202.8 | 88.6 | 56.3 | 4.31 | 47.0 | 0.84 | 241.4 | OK |
| lzma | 202.8 | 62.0 | 69.4 | 27.59 | 7.3 | 0.65 | 312.0 | OK |

MB = 1,000,000 bytes; MB/s = MB of original data per second of wall-clock time, reading and writing files included. `MiniWinrar` is single-threaded except the `lzma` match finder (2 threads). The generated text repeats every few hundred KB, which favours `lzma`; the comparison below uses real data. Numbers depend on the disk, the Windows file cache and antivirus scanning: use `--runs 3` for numbers you want to compare.

### deflate vs lzma vs WinRAR

`--compression lzma` (LZMA2, the 7-Zip format, 32 MiB dictionary) makes smaller archives than `deflate` and, on real data, smaller than WinRAR's best setting. The cost is time and memory. Measured on 2026-12-09, x64 Release, same machine:

| Data | `deflate` | `lzma` | WinRAR 5 `-m3` (default) | WinRAR 5 `-m3 -s` (solid) | WinRAR 5 `-m5 -s` (best) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Real folder: `MSBuild` of Visual Studio, 218 MB (DLL, XML, `.targets`) | 76.8 MB | **42.1 MB** | 71.9 MB | 46.3 MB | 46.0 MB |
| Generated benchmark mix, 512 MB (30 % random bytes) | 246.9 MB | **228.8 MB** | — | — | — |

| On the 218 MB folder | `deflate` | `lzma` | WinRAR `-m5 -s` |
| --- | ---: | ---: | ---: |
| Encrypt (compress) time | 8.7 s | 27.5 s | 7.0 s (multi-threaded, no encryption) |
| Peak memory, encrypt | 11 MB | 399 MB | — |
| Peak memory, decrypt | 9 MB | 41 MB | — |

`deflate` stays the default because it is fast and needs almost no memory. Use `lzma` when the archive size matters more than the time. Random or already-compressed data (`.zip`, `.jpg`, `.mp4`) does not shrink with any algorithm.

## ⚠️ Limitations

- **Windows** 8 or later only (x64 and x86).
- `ctime` (ChangeTime) is stored and shown but cannot be restored (the OS manages it). Creation time and file attributes are not stored.
- Symlinks/junctions inside folders are skipped. Paths longer than 260 characters are not supported yet.
- Private Keys in the keystore have no password; protect the keystore folder.

## 📜 Third-party licenses

| Library | License | Location |
| --- | --- | --- |
| [zlib](https://github.com/madler/zlib) 1.3.1 | zlib License | `external/zlib-1.3.1/LICENSE` |
| [LZMA SDK](https://www.7-zip.org/sdk.html) 25.01 | Public domain | `external/lzma-25.01/DOC/lzma-sdk.txt` |
