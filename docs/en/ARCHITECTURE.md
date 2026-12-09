# `MiniWinrar` architecture

English · [Tiếng Việt](../vi/ARCHITECTURE.md) · [Documentation index](../README.md)

Detailed UML diagrams (classes, sequences, states) are in [UML.md](UML.md). This page is the overview.

## 1. Encryption and decryption flow

```mermaid
flowchart LR
    subgraph ENC["MiniWinrar encrypt"]
        A["File / Folder"] --> B["Collect metadata<br/>+ entry records"]
        B --> C["raw DEFLATE"]
        C --> D["Split into 1 MiB chunks"]
        D --> E["AES-256-CBC<br/>+ HMAC-SHA256"]
        K1["Public Key"] --> W["RSA-OAEP-SHA256:<br/>Session Key → Header"]
    end

    E --> F[(".mwr file")]
    W --> F

    subgraph DEC["MiniWinrar decrypt"]
        F --> H["Read Header<br/>pick key by Key ID"]
        K2["Private Key"] --> H
        H --> I["Check HMAC, then<br/>decrypt each chunk"]
        I --> J["Inflate + read entries"]
        J --> L["Write to staging<br/>then move into place"]
        L --> M["File / Folder<br/>+ timestamps"]
    end
```

Key exchange between two people who both use `MiniWinrar`:

```mermaid
sequenceDiagram
    participant R as Recipient
    participant S as Sender
    R->>R: MiniWinrar keygen → RSA-3072 pair + Key ID
    R->>S: MiniWinrar keys export → keyid.pub.pem (Public Key only)
    S->>S: MiniWinrar keys import → MiniWinrar encrypt file/folder → .mwr
    S->>R: send the .mwr file
    R->>R: MiniWinrar decrypt (Private Key chosen by Key ID)
```

## 2. Lego-style architecture

The program has 3 layers. Each brick plugs into the core only through an interface; no brick knows about another:

```mermaid
flowchart TB
    subgraph APP["app/ — composition root"]
        MAIN["main.cpp<br/>struct Bricks + Assemble()"]
    end
    subgraph CORE["core/ — standard C++ only, no Windows, no zlib"]
        IF["Interfaces<br/>IFileSystem · ICompressionCodec<br/>ICipherSuite · IKeyFactory · IRandom · IKeyStore"]
        PIPE["Pipeline<br/>Encryptor · Decryptor · FileFormat<br/>AlgorithmRegistry"]
        PIPE --> IF
    end
    subgraph BRICKS["bricks/ — one folder per brick"]
        FS["win32fs<br/>Win32FileSystem"]
        CNG["cng<br/>AES-CBC+HMAC · RSA-OAEP · Random"]
        ZL["zlib<br/>DeflateCodec"]
        LZ["lzma<br/>LzmaCodec"]
        ST["store<br/>StoreCodec (no compression)"]
        KS["folderkeystore<br/>FolderKeyStore"]
    end
    FS -.implements.-> IF
    CNG -.implements.-> IF
    ZL -.implements.-> IF
    LZ -.implements.-> IF
    ST -.implements.-> IF
    KS -.implements.-> IF
    MAIN --> PIPE
    MAIN --> BRICKS
```

| Layer | May `#include` | Content |
| --- | --- | --- |
| `core/` | Only the C++ standard library and `core/` | `Error`, `Bytes`, `Utf8`, `Time`, `KeyId`, `Metadata`; the interfaces (`FileSystem.h`, `Compression.h`, `Crypto.h`, `KeyStore.h`); `Components.h` (algorithm registry); the `Encryptor`, `Decryptor`, `FileFormat` pipeline |
| `platform/windows/` | `core/` + Windows SDK | `WinHandles.h` (RAII for handles), `WinError` (Windows `GetLastError()`/`NTSTATUS` → `ErrorCode` + message); shared by the Windows bricks |
| `bricks/win32fs/` | `core/`, `platform/windows/` | `Win32FileSystem`: files, folders, timestamps, Windows naming rules |
| `bricks/cng/` | `core/`, `platform/windows/` | `CngAesCbcHmacSuite` (SymAlgo 2), `CngRsaKeyFactory` (KeyWrapAlgo 1), `CngRandom` |
| `bricks/zlib/` | `core/`, `zlib.h` | `DeflateCodec` (CompressionAlgo 2) |
| `bricks/lzma/` | `core/`, LZMA SDK headers (`Lzma2Enc.h`, `Lzma2Dec.h`, `Alloc.h`, `Threads.h`) | `LzmaCodec` (CompressionAlgo 3). The SDK encoder pulls its input, so it runs on a worker thread fed by `Feed()` through a bounded queue |
| `bricks/store/` | `core/` only | `StoreCodec` (CompressionAlgo 0, no compression) |
| `bricks/folderkeystore/` | `core/` only | `FolderKeyStore`: one folder per key; files through `IFileSystem`, keys through `IKeyFactory` |
| `app/` | everything | `main.cpp`: creates the bricks, registers algorithms, command line, exit codes |

Check these rules when you review a change: every `#include` must be allowed for its layer (the table above). In addition, `core/` (with `store` and `folderkeystore`) compiles with the Windows and zlib headers removed from the include path.

## 3. Error reporting (module `core/Error`)

A function that can fail returns an `ErrorCode` (`kOk` = success) and writes its result to an out parameter. On failure it calls `SetError(code)` (the code's default message) or `SetError(code, "custom message")` and returns that code. `main` prints `LastErrorMessage()` and maps the code to an exit code. Errors from other libraries are translated right next to the call, without changing their API: Windows in `platform/windows/WinError`, zlib in `bricks/zlib/DeflateCodec.cpp`, the LZMA SDK in `bricks/lzma/LzmaCodec.cpp`.

```cpp
std::vector<KeyInfo> keys;
ErrorCode rc = store.List(keys);
if (rc != ErrorCode::kOk)
{
    return rc;  // the message is kept for main to print
}
```

## 4. Choosing the algorithms when reading a file

The Header stores 3 ID bytes (`SymAlgo`, `KeyWrapAlgo`, `CompressionAlgo`). `AlgorithmRegistry` maps each ID to its brick. An ID with no registered brick is rejected with `Unsupported ...` (exit code 2).

## 5. Adding or replacing a brick

For example, compression with another library:

1. Create `MiniWinrar/bricks/<name>/` with a class derived from `ICompressionCodec` and a new ID.
2. Add the files to `MiniWinrar.vcxproj` (and `MiniWinrar.vcxproj.filters`); add the library's include folder and project reference if it needs one.
3. In `app/main.cpp`: add a member to `struct Bricks` and one `Add(...)` line in `Assemble()`.

Neither `core/` nor the other bricks change. `MiniWinrar version` lists the installed bricks.
