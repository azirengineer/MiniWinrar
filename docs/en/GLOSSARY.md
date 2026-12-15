# Glossary

English · [Tiếng Việt](../vi/GLOSSARY.md) · [Documentation index](../README.md)

Technical terms used in MiniWinrar, with a short meaning and where they appear in the code. In the C++ source, comments are written in English using **Doxygen** (`/// @brief`, `@param`, `@return`, `@pre`); Visual Studio shows them when you hover over a function name.

## Contents

1. [Cryptography](#1-cryptography)
2. [File format and data encoding](#2-file-format-and-data-encoding)
3. [Compression](#3-compression)
4. [C++ design (C++ Core Guidelines, Google Style)](#4-c-design-c-core-guidelines-google-style)
5. [Windows and build](#5-windows-and-build)
6. [File-handling security](#6-file-handling-security)
7. [Verification](#7-verification)
8. [Modular architecture](#8-modular-architecture)
9. [Testing and evaluation](#9-testing-and-evaluation)

## 1. Cryptography

| Term | Meaning | In the project |
| --- | --- | --- |
| **Plaintext / Ciphertext** | Original data / encrypted data | `IChunkCipher::Seal(…, plaintext, …)` |
| **Symmetric encryption** | The same key encrypts and decrypts; very fast | AES-256 |
| **Asymmetric encryption** | A key pair: the **public key** encrypts, the **private key** decrypts | RSA-3072 |
| **Key pair** | Public key (shareable) + private key (kept secret) | `MiniWinrar keygen`, `CngRsaKeyFactory::Generate` |
| **Hybrid encryption** | Encrypt data with a symmetric key, then encrypt that key with a public key | The whole design |
| **Session key** | A random key used for one file only; here 64 bytes = EncKey 32 ‖ MacKey 32 | `ICipherSuite::session_key_size()` (= 64 for `CngAesCbcHmacSuite`; = 32 for `CngAesCbcSuite` of `--no-mac`, EncKey only) |
| **Key wrapping / unwrapping** | Encrypting / decrypting a key with another key | `IPublicKey::Wrap`, `IPrivateKey::Unwrap`, `UnwrapSessionKey` |
| **AES** (Advanced Encryption Standard) | Symmetric encryption standard; works on 16-byte **blocks**; AES-256 uses a 256-bit key | `BCRYPT_AES_ALGORITHM` |
| **Block cipher mode** | How blocks are chained together: ECB, CBC, GCM… | — |
| **CBC** (Cipher Block Chaining) | Each block is mixed with the previous encrypted block; needs an IV | `BCRYPT_CHAIN_MODE_CBC` |
| **IV** (Initialization Vector) | 16 random bytes that make two identical plaintexts encrypt differently; not secret | `SealedChunk::iv` |
| **Padding / PKCS#7** | Append N bytes of value N (1..16) so the length is a multiple of 16 | `BCRYPT_BLOCK_PADDING` |
| **AEAD** (Authenticated Encryption with Associated Data) | Authenticated encryption in one step (e.g. AES-GCM) | Design v1; see DESIGN_RATIONALE |
| **Hash function** | Maps any data to a fixed-size **digest**; not reversible | SHA-256 |
| **Digest** | Output of a hash function (SHA-256: 32 bytes) | `Sha256Digest` |
| **MAC** (Message Authentication Code) | A "keyed checksum": cannot be forged without the key → detects any modification | `SealedChunk::tag` |
| **HMAC** | A MAC built on a hash function (HMAC-SHA256) | `BCRYPT_ALG_HANDLE_HMAC_FLAG` |
| **Encrypt-then-MAC** | Encrypt first, MAC the ciphertext; the reader checks the MAC **before** decrypting | `IChunkCipher::Seal` / `IChunkCipher::Open` (`AesCbcHmacCipher`) |
| **Authentication / Integrity** | Assurance that the data was not modified | The MAC of each chunk |
| **RSA** | Asymmetric algorithm based on integer factorisation; key length = **modulus** length (3072 bits) | `RsaPublicKey`, `RsaPrivateKey` |
| **RSA padding scheme** | How data is formatted before RSA encryption: PKCS#1 v1.5 (old), **OAEP** (modern) | `BCRYPT_PAD_OAEP` |
| **OAEP** (Optimal Asymmetric Encryption Padding) | Secure RSA padding; SHA-256 here | `RsaPublicKey::Wrap`, `RsaPrivateKey::Unwrap` |
| **MGF1** (Mask Generation Function 1) | The mask generation function inside OAEP; uses the same SHA-256 hash | `BCRYPT_OAEP_PADDING_INFO{BCRYPT_SHA256_ALGORITHM}` |
| **Key ID / Fingerprint** | Short identifier of a public key: first 16 bytes of SHA-256(SPKI) | `RsaPublicKey::key_id()` |
| **CSPRNG** | Cryptographically secure (unpredictable) random number generator | `IRandom::Fill` → `CngRandom` → `SystemRandom` → `BCryptGenRandom` |
| **CTR_DRBG** | A NIST SP 800-90A CSPRNG, running inside CNG | — |
| **Security level** (bits) | Estimated number of operations to break it: RSA-3072 ≈ 128 bits | DESIGN_RATIONALE §4 |
| **Constant-time comparison** | Compare every byte without stopping early, so timing leaks nothing | `ConstantTimeEquals` |
| **Padding oracle attack** | An attack exploiting padding error messages; blocked because the MAC is checked first. **Not** blocked with `--no-mac` (SymAlgo 3) | `AesCbcHmacCipher::Open`; `AesCbcKey::Decrypt` |
| **Malleability** | An attacker changes the ciphertext so that the plaintext changes in a predictable way, without the key. In CBC, flipping a ciphertext bit flips the same bit of the next plaintext block. A MAC prevents it | Not prevented by `CngAesCbcSuite` (`--no-mac`) |
| **Timing attack** | An attack that measures processing time to guess secrets | Why constant-time is used |
| **Zeroize / wipe** | Overwrite a key with zeros after use | `SecureZero`, `SecretBytes` |
| **Rejection sampling** | Drawing a uniform random index in [0, n): random values from the incomplete last block of size n are thrown away and drawn again, because `value % n` alone would favour small results | `RandomIndex()` in `app/MiniWinrarApi.cpp` |
| **Built-in (embedded) key** | A key pair compiled into the program instead of read from a key store. Anyone who has the program can decrypt with it | `app/DefaultKeys.h` (`kPublicPemDefault`, `kPrivatePemDefault`) |

## 2. File format and data encoding

| Term | Meaning | In the project |
| --- | --- | --- |
| **File format** | The convention for which bytes go where in a file | `docs/en/FORMAT_SPEC.md` |
| **Header** | The start of a file, describing how to read the rest | `BuildHeader`, `ParseHeader` |
| **Signature / Magic number** | Fixed bytes at the start of a file that identify the format | `kSignature` = "MINIWRAR" |
| **Offset** | Position in bytes from the start of the file / structure | Header table |
| **Field** | One value in a structure, with an offset, size and type | `HeaderInfo` |
| **Endianness** | Byte order of multi-byte numbers | — |
| **Little-endian (LE)** | Low byte first: 434 = 0x01B2 → `B2 01` | `ByteWriter`, `ByteReader` |
| **u8 / u16 / u32 / u64 / i64** | Unsigned integers of 1/2/4/8 bytes; signed 8 bytes | Format tables |
| **Serialization / Deserialization** | Turning values into bytes / reading bytes back into values | `ByteWriter` / `ByteReader`, `ParseHeader` |
| **Chunk** | A 1 MiB piece of data, encrypted and authenticated separately | `ChunkWriter`, `ChunkReader` |
| **Entry / Entry record** | One file or folder in the archive, plus its metadata | `BuildEntryRecord`, `ParseEntryRecord` |
| **Archive** | A file that contains several files/folders (like .zip, .rar) | ArchiveType = folder |
| **Metadata** | Data *about* a file: times, type, size, path | `FileMetadata` |
| **atime / mtime / ctime** | Access time / content modification time / metadata change time | `FileMetadata` |
| **birthtime** | When the file was created; the current format (EntryVersion 2) **does not store** it, so extracted files carry the extraction time | Ignored when reading EntryVersion 1 (`ParseEntryRecord`) |
| **File attributes** | Windows flags: ReadOnly, Hidden, System, Archive. Not stored by the current format | Only `kAttributeHidden` remains, for the staging folder |
| **Backward compatibility** | A newer version can still read files written by an older one | `kEntryVersionLegacy` (EntryVersion 1) |
| **Unix timestamp** | Milliseconds since 1970-01-01 UTC | `FileTimeToUnixMs`, `UnixMsToFileTime` |
| **FILETIME** | Windows time: 100 ns units since 1601-01-01 UTC | `bricks/win32fs/Win32FileSystem.cpp` |
| **UTF-8 / UTF-16** | Unicode character encodings; Windows uses UTF-16 (`wchar_t`), the file uses UTF-8 | `ToUtf8`, `FromUtf8`, `FromUtf8Strict` |
| **Base64** | Binary data written as letters and digits | Content of PEM files |
| **ASN.1** | A language for describing data structures (used for keys, certificates) | — |
| **DER** | The **unique** (canonical) binary encoding of ASN.1, as Tag-Length-Value | `CryptEncodeObjectEx`, `CryptDecodeObjectEx` |
| **TLV** (Tag-Length-Value) | Each DER element = type + length + content | (handled by CryptoAPI) |
| **PEM** | Base64-wrapped DER between `-----BEGIN …-----` and `-----END …-----` | `.pub.pem`, `private.pem` |
| **SPKI** (SubjectPublicKeyInfo) | Standard DER structure holding the algorithm + public key | `RsaPublicKey::FromSpkiDer`, `CngRsaKeyFactory::PublicFromPem` |
| **PKCS#8** | Standard DER structure holding a private key | `RsaPrivateKey::ToPem`, `CngRsaKeyFactory::PrivateFromPem` (`PKCS_PRIVATE_KEY_INFO`) |
| **Canonical encoding** | Each value has exactly one encoding → both sides compute the same Key ID | `CryptEncodeObjectEx` |
| **Versioning** | Numbering format versions so changes never cause old files to be misread | `kFormatVersion` = 2 |

## 3. Compression

| Term | Meaning | In the project |
| --- | --- | --- |
| **DEFLATE** (RFC 1951) | The compression algorithm of ZIP/gzip/PNG | `DeflateCompressor`, `InflateDecompressor` |
| **Raw DEFLATE** | Compressed data only, no zlib/gzip header | `deflateInit2(…, -15, …)`, `inflateInit2(…, -15)` |
| **zlib / gzip wrapper** | A layer around DEFLATE (header + Adler-32/CRC-32 checksum) | Not used |
| **Solid compression** | Compress all files in one shared stream → better ratio | One compressed stream per archive (DEFLATE or LZMA2) |
| **LZMA / LZMA2** | The compression algorithm of 7-Zip and `.xz`. LZMA2 wraps LZMA in packets and stores incompressible data as is | `bricks/lzma/LzmaCodec`, CompressionAlgo 3 |
| **Dictionary (window)** | How far back the compressor may look for a repeated sequence: DEFLATE 32 KiB, LZMA2 here 32 MiB. Bigger = better ratio, more memory | `kLevel` in `LzmaCodec.cpp`; property byte of the LZMA2 stream |
| **Range coder** | An arithmetic coder: writes each symbol with a fractional number of bits according to its probability; LZMA uses it instead of Huffman codes | Inside the LZMA SDK |
| **Pull vs push API** | Pull: the library asks for input through a callback (LZMA SDK encoder). Push: the caller hands input over (zlib, `ICompressor::Feed`) | `LzmaCompressor` joins them with a worker thread and a bounded queue |
| **Streaming** | Processing data piece by piece without loading the whole file into RAM | `ICompressor::Feed` / `Finish`, `IDecompressor::Decompress` |
| **Compress-then-encrypt** | Compress first, encrypt second (encrypted data does not compress) | `EncryptToMwr` |

## 4. C++ design (C++ Core Guidelines, Google Style)

| Term | Meaning | In the project |
| --- | --- | --- |
| **Exception** | The `throw`/`catch` error mechanism; **not used** by the project | — |
| **Error code** | A return value that tells the *kind* of error (not found, wrong key…); `kOk` = success. Same idea as C's `errno` or Windows' `GetLastError()` | `core/Error.h`: `enum class ErrorCode` |
| **Default message / Custom message** | Each error code has a default message; pass a custom one when details are needed | `SetError(ErrorCode::kNotFound)` → "Not found"; `SetError(ErrorCode::kNotFound, "No key ...")`; `DefaultErrorMessage`, `LastErrorMessage()` |
| **Output parameter** | A reference parameter the function writes its result into, because the return value is the error code | `ErrorCode List(std::vector<KeyInfo>& out)` |
| **Error translation** | Turning another library's error into an `ErrorCode` + message right next to the call; the library's API is unchanged | `SetWin32Error` (`GetLastError()`), `SetNtStatusError` (CNG `NTSTATUS`), `SetZlibError` (`Z_DATA_ERROR`…) |
| **thread_local** | Each thread has its own copy of the variable; one thread's error never overwrites another's message | The `LastError` variable in `core/Error.cpp` |
| **Precondition / Contract** | A condition the caller must guarantee. The function checks it and returns an error (`kInvalidArgument`, or `kInternalError` for a bug) instead of stopping the program with `assert`/`abort` | `@pre`, `SetError(ErrorCode::kInternalError, ...)` |
| **RAII** | An object releases its resource in its destructor | `UniqueHandle`, `SecretBytes`, `TempFileGuard` |
| **Handle** | An identifier the OS gives for a resource (file, key…) | `UniqueFile`, `UniqueKey` |
| **Ownership** | Who is responsible for releasing a resource | `Release()`, `Put()` |
| **Move-only type** | Can be moved but not copied → never released twice | `UniqueHandle`, `SecretBytes` |
| **Rule of zero / five** | Either write none of the special member functions, or all five (destructor, copy, move) | `SecretBytes`, `UniqueHandle` |
| **Scope guard** | An RAII object that cleans up when leaving a scope (unless told it succeeded) | `TempFileGuard`, `StagingGuard` |
| **View** | A (pointer, length) pair referring to memory owned by someone else. C++20 has `std::span`; the project uses C++14, so it has a small class of its own | `BasicByteView`, `ByteView`, `MutableByteView` (`core/Bytes.h`) |
| **C++14** | The C++ standard the project uses (`/std:c++14`); no `std::span`, `std::string_view`, `if constexpr`, structured bindings, nested namespace `a::b` | `MiniWinrar.vcxproj`: `LanguageStandard = stdcpp14` |
| **Civil from days** | Algorithm turning days since 1970-01-01 into year/month/day (Howard Hinnant), replacing C++20 `<chrono>` calendars | `ToCalendar` in `core/Time.cpp` |
| **Narrowing conversion** | Converting to a smaller type that could lose data; done only when the value is known to fit | `Length()`, `CheckLength()` in `bricks/cng/CngCommon` |
| **Secret buffer** | Memory holding a secret, wiped with zeros on destruction | `SecretBytes` |
| **Bounds-checked reader** | A reader that never reads past the end of its buffer; errors are recorded and checked once | `ByteReader::ok()` |
| **Template / lambda** | A function over a generic type / an anonymous function passed as an argument | `ForEachEntry(…, visit, …)` |
| **In / out / in-out parameter** | A parameter that is only read / only receives a result / both | `@param[in,out] out` |
| **`noexcept`** | The function promises not to throw | Many small functions |
| **Internal linkage** (file-level `static`) | A function or variable declared `static` outside a class is usable only in its own `.cpp` file; another file with the same name does not clash. Namespace-scope `const`/`constexpr` constants already behave this way | Helpers in `Decryptor.cpp`, `Encryptor.cpp`, `Utf8.cpp`… (the project does not use unnamed namespaces) |
| **ODR** (One Definition Rule) | Every class/function with external linkage may have only one definition in the whole program. Two `.cpp` files defining different classes with the same name in the same namespace is an error the compiler does not report | File-local classes (`ChunkWriter`, `PlainReader`…) have unique names |
| **Named constructor / factory** | A static function that creates an object and can return an error | `RsaPublicKey::FromSpkiDer`, `FolderKeyStore::Open`, `DeflateCompressor::Create` |
| **Interface** | The public declarations (the `.h` file): users only need to read this part | `*.h` |
| **Magic statics** | Since C++11 a function-local `static` variable is initialized exactly once, even when several threads call the function at the same time | `GetBricks()` in `app/MwrApi.cpp` |

## 5. Windows and build

| Term | Meaning | In the project |
| --- | --- | --- |
| **Win32 API** | The C functions of Windows; the **W** suffix is the UTF-16 version | `CreateFileW`, `FindFirstFileExW` |
| **CNG** (Cryptography API: Next Generation) | The Windows cryptography library (`bcrypt.dll`) | `bricks/cng/` |
| **CryptoAPI** (`crypt32.dll`) | Functions that encode/decode certificate structures, PEM/DER | `CryptStringToBinaryA` |
| **NTSTATUS / GetLastError** | Error codes of CNG / of Win32 | `SetNtStatusError`, `SetWin32Error` (`platform/windows/WinError`) |
| **Reparse point** | An NTFS redirection object (symlink, junction); never followed | `FileType::kSymlink` |
| **Atomic rename** | A rename that either fully happens or changes nothing | `MoveReplace` |
| **Solution / Project** (`.sln`, `.vcxproj`) | Visual Studio build structure | `MiniWinrar.sln` |
| **Static library** (`.lib`) | A library linked directly into the `.exe` | `zlib.lib` |
| **Runtime Library** (`/MT`, `/MTd`) | Which C/C++ runtime (CRT: `printf`, `new`, `std::string`...) the program uses. `/MT` (Release) and `/MTd` (Debug) copy it into the `.exe` (static CRT), so no Visual C++ Redistributable is needed; `/MD` would load it from a DLL. All projects linked together must use the same one, otherwise LNK2038 | `RuntimeLibrary` in every `.vcxproj` |
| **Linker / dependency** | The step that joins code; the DLLs the `.exe` needs at run time | `bcrypt.lib`, `crypt32.lib` |
| **Vendoring** | Keeping a third-party library's source inside the repository | `external/zlib-1.3.1` |
| **Platform toolset** | The MSVC compiler version | `v143` |
| **PE header** | The start of an `.exe`, telling whether it is x86 or x64 | x86 verification |

## 6. File-handling security

| Term | Meaning | In the project |
| --- | --- | --- |
| **Path traversal** | Names like `..\..\x` that try to write outside the target folder | `ValidateEntryPath`, `IsGenericSafeSegment` |
| **Reserved device name** | Special Windows names (`CON`, `NUL`, `COM1`…) | `IFileSystem::IsValidName` (`Win32FileSystem`) |
| **Staging directory** | A temporary folder; moved into place only when every check passes | `DecryptMwr`, `StagingGuard`, `MoveIntoPlace` |
| **Truncation attack** | Cutting an encrypted file short so the reader thinks it is complete | The `isFinal` flag in the MAC (`is_final` in code) |
| **Tampering** | Unauthorised modification of data | Detected by the MAC |
| **Defense in depth** | Several overlapping layers of protection | MAC + size checks + path checks |

## 7. Verification

| Term | Meaning | In the project |
| --- | --- | --- |
| **Round trip** | Encrypt, decrypt, compare with the original | `docs/vi/VERIFICATION_LOG.md` |
| **Snapshot comparison** | Compare paths, hashes, attributes and times of two folder trees | `compare_snapshots.py` (skill `verifying-cli-tools-manually`) |
| **Tamper test / Negative test** | Try damaged data; the tool must reject it | `make_tampered_copies.py` (skill `verifying-cli-tools-manually`) |
| **Interoperability** | Two programs / versions / architectures work with each other | x86 ↔ x64; files and keys of the previous version ↔ current `MiniWinrar` |
| **Exit code** | The value a program returns (0 = success) | `ExitCodeOf(ErrorCode)` |
| **Backward compatibility** | A new version still reads data created by an old one | FormatVersion 2 unchanged |
| **Evidence** | Real proof (command output, logs) for a checkpoint | `TASK_ANALYSIS.md` |

## 8. Modular architecture

| Term | Meaning | In the project |
| --- | --- | --- |
| **Module** | A part of the program with a clear boundary, here a folder | `core/`, `bricks/<name>/`, `app/` |
| **Abstract interface** | A class with only `virtual ... = 0` functions: says *what* is needed, not *how* | `IFileSystem`, `ICompressionCodec`, `ICipherSuite`, `IKeyFactory`, `IRandom`, `IKeyStore` |
| **Implementation** | A class that derives from an interface and provides the "how" | `Win32FileSystem`, `DeflateCodec`, `CngAesCbcHmacSuite` |
| **Brick** | The project's name for an implementation packaged in a `bricks/` folder, replaceable on its own | `bricks/zlib`, `bricks/store`, `bricks/cng` |
| **Polymorphism / virtual call** | Calling through an interface reference; the real function is chosen at run time | `codec.CreateCompressor()` |
| **Dependency** | A depends on B if A `#include`s or calls B; without B, A does not build | Layer rules in `ARCHITECTURE.md` §2 |
| **Dependency inversion** | The core depends on interfaces, and the details (Windows, zlib) depend on those interfaces, not the other way round | `core/` includes nothing from `bricks/` |
| **Dependency injection** | An object receives the parts it needs from outside instead of creating them | `Components`, `EncryptSettings` passed to `EncryptToMwr` |
| **Composition root** | The single place that creates every brick and wires them together | `app/main.cpp`: `struct Bricks`, `Assemble()` |
| **Registry** | An ID → object lookup table; used to pick algorithms by Header byte | `AlgorithmRegistry::FindCipher(id)` |
| **Factory** | An object/function that creates other objects; returns `std::unique_ptr<Interface>` | `ICompressionCodec::CreateDecompressor`, `IKeyFactory::Generate` |
| **Plug-in / extensibility** | Adding features by adding new code, not changing old code | New codec = new brick folder + one `Add(...)` line |
| **Platform abstraction** | Hiding OS details behind an interface so the core can be used elsewhere | `IFileSystem` ↔ `Win32FileSystem` |
| **Layer** | A group of modules with rules about who may use whom | core → platform → bricks → app |
| **In-memory key provider** | An `IKeyProvider` that parses keys from PEM text held in memory; it replaces the folder key store without changing the pipeline | `DefaultKeyProvider` in `app/MiniWinrarApi.cpp` |

## 9. Testing and evaluation

| Term | Meaning | In the project |
| --- | --- | --- |
| **End-to-end test** | Run the built `.exe` like a real user, then check the results on disk | The method of `docs/en/EVALUATION_REPORT.md` |
| **Reference implementation** | A second program written independently from the specification. If each reads the other's files, both follow the specification | `docs/en/EVALUATION_REPORT.md` §2.2 |
| **Interoperability** | Files written by program A can be read by program B, and vice versa | `FMT` group (`ref-reads-*`, `mwr-reads-python-*`) |
| **Test vector** | A published standard input/output pair used to check an algorithm | FIPS-197 C.3 (`docs/en/EVALUATION_REPORT.md`) |
| **Tamper test** | Deliberately modify each part of the file (header, IV, MAC, chunk order) and check that the reader rejects it | `TAMPER` group |
| **Fuzzing** | Generating many random damaged inputs to find crashes, hangs or wrong handling | `FUZZ` group, `--fuzz`, `--seed` options |
| **Seed** | The starting value of a random generator; the same seed gives the same sequence, so a failing case can be replayed | `--seed 1772` |
| **Zip Slip** | Common name for path traversal when extracting archives | `PATH` group |
| **Decompression bomb** | A tiny archive that expands to something huge, filling the disk or RAM | `DataSize` is capped by `OriginalSize` (`Decryptor.cpp`) |
| **Benchmark** | A controlled performance measurement (same data, several runs, median) for comparison | `BENCH` group |
| **Compression ratio** | Compressed size / original size; smaller is better | `Ratio` column |
| **Throughput** | Amount of data processed per second, e.g. MB/s | `Compress MB/s` column |
| **Peak working set** | The largest amount of physical RAM the process ever used | `K32GetProcessMemoryInfo` (Windows API) |
| **Median** | The middle value when sorted; barely affected by one odd measurement | `--bench-repeat` |
| **Severity** | Classification of findings: High / Medium / Low | `docs/en/EVALUATION_REPORT.md` |
| **Black-box test** | Testing only a program's inputs and outputs, without calling its internal code | `TestTask/TestTask.cpp` |
| **Exit code** | The number a program returns when it ends; 0 is success | `RunCase()` in `TestTask.cpp` |
| **Pipe** | An in-memory channel: one process writes, the other reads | `RunMwr()` (`CreatePipe`, `CreateProcessW`) |
| **Table-driven test** | Each test case is a row of data; one shared function runs them all | The `kTests` table in `TestTask.cpp` |
