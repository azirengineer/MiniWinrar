# MiniWinrar — Why these algorithms and parameters

English · [Tiếng Việt](../vi/DESIGN_RATIONALE.md) · [Documentation index](../README.md)

This document explains **why** each algorithm and parameter was chosen. The byte-level specification is in [FORMAT_SPEC.md](FORMAT_SPEC.md).

## Contents

1. [Design constraints](#1-design-constraints)
2. [Summary of choices](#2-summary-of-choices)
3. [Hybrid encryption](#3-hybrid-encryption)
4. [RSA-3072](#4-rsa-3072)
5. [OAEP with SHA-256](#5-oaep-with-sha-256)
6. [AES-256-CBC + HMAC-SHA256 instead of AES-GCM](#6-aes-256-cbc--hmac-sha256-instead-of-aes-gcm)
7. [64-byte Session Key and a random IV per chunk](#7-64-byte-session-key-and-a-random-iv-per-chunk)
8. [1 MiB chunks and the final-chunk flag](#8-1-mib-chunks-and-the-final-chunk-flag)
9. [Raw DEFLATE, compress before encrypting](#9-raw-deflate-compress-before-encrypting)
10. [Key ID = SHA-256 of the Public Key](#10-key-id--sha-256-of-the-public-key)
11. [Random number generator](#11-random-number-generator)
12. [Key format, byte order, time](#12-key-format-byte-order-time)
13. [Windows CNG instead of an external crypto library](#13-windows-cng-instead-of-an-external-crypto-library)
14. [Overall security level and limits](#14-overall-security-level-and-limits)
15. [Design history](#15-design-history)

## 1. Design constraints

| Constraint | Source | Effect on the choices |
| --- | --- | --- |
| Compress, decompress, encrypt and decrypt in one C/C++ tool | Assignment | One program, `MiniWinrar`; cryptography with Windows CNG, compression with zlib |
| Encryption needs only the Public Key; one Session Key per file, encrypted and stored in the Header | Assignment | Hybrid (asymmetric + symmetric) encryption is mandatory |
| A "high-security" symmetric algorithm of our choice | Assignment | Authenticated AES-256 |
| Files and keys already created must keep working | Backward compatibility | FormatVersion 2 is kept unchanged (sections 6, 15) |
| Whole folders and large files | User requirement | Chunked streaming, "solid" compression |

## 2. Summary of choices

| Component | Choice | Main reason (details below) |
| --- | --- | --- |
| Session Key wrapping | RSA-3072, OAEP-SHA256 | About 128 bits of security, fine beyond 2030; OAEP is the current standard |
| Content encryption | AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC) | Authenticated; kept so existing files still open |
| Session Key | 64 random bytes (32 for AES, 32 for HMAC), new per file | Independent encryption and MAC keys |
| IV | 16 random bytes per chunk | CBC needs an unpredictable IV |
| Chunk | 1 MiB | Constant memory, early error detection |
| Compression | raw DEFLATE, before encryption | zlib handles both directions; encrypted data does not compress |
| Key ID | First 16 bytes of SHA-256(DER SPKI) | Anyone with the Public Key computes the same value, no registration |
| Random numbers | `BCryptGenRandom` (the OS CSPRNG) | NIST SP 800-90A CSPRNG |

## 3. Hybrid encryption

RSA is not used to encrypt file content directly because:

- **RSA can only encrypt very small data.** With a 3072-bit key and OAEP-SHA256 the limit is 318 bytes.
- **RSA is thousands of times slower than AES.**

So the process is:

1. Generate a random **Session Key**.
2. Encrypt the content with AES using the Session Key.
3. Encrypt the Session Key separately with RSA.

Each file needs exactly one RSA operation, so speed depends almost entirely on AES. This is also exactly the model the assignment describes.

## 4. RSA-3072

| RSA key length | Equivalent security | According to NIST SP 800-57 Part 1 |
| --- | --- | --- |
| 2048 bits | ~112 bits | Acceptable only until the end of 2030 |
| **3072 bits** | **~128 bits** | **Acceptable beyond 2030** |
| 4096 bits | ~140 bits | No separate level in the NIST table |
| 7680 bits | ~192 bits | — |
| 15360 bits | ~256 bits | Impractical |

Why 3072 bits:

- **Long enough.** Encrypted files may be stored for years; 2048 bits is already close to the 2030 limit.
- **The weakest part sets the overall level.** AES-256 is about 256 bits strong, but an attacker only has to break RSA to get the Session Key. Matching AES-256 would need a 15360-bit key, far too big and slow. 128 bits is currently considered enough for most applications.
- **4096 bits is not worth it.** It goes from about 128 to about 140 bits, while key generation and RSA decryption get noticeably slower (decryption about 2×).
- **Compatibility.** Windows CNG generates and uses 3072-bit keys directly (`BCryptGenerateKeyPair`).

The file format **does not hard-code** the key length: it is stored in the Header's `EncSessionKeyLen`. `MiniWinrar` accepts Public Keys of 2048 bits or more, and can move to 4096 bits by changing `CngRsaKeyFactory::kDefaultBits` (`bricks/cng/CngRsa.h`) without touching the format.

## 5. OAEP with SHA-256

| Padding | Why rejected / chosen |
| --- | --- |
| PKCS#1 v1.5 | **Rejected.** Vulnerable to padding-oracle attacks (Bleichenbacher, 1998) |
| OAEP-SHA1 | Still secure inside OAEP, but SHA-1 is outdated |
| **OAEP-SHA256 (MGF1-SHA256)** | **Chosen.** The current standard (PKCS#1 v2.2, RFC 8017) |

In Windows CNG: `BCryptEncrypt`/`BCryptDecrypt` with `BCRYPT_PAD_OAEP` and `BCRYPT_OAEP_PADDING_INFO{BCRYPT_SHA256_ALGORITHM}`. CNG uses the same hash for OAEP and MGF1, which matches OAEP-SHA256/MGF1-SHA256.

## 6. AES-256-CBC + HMAC-SHA256 instead of AES-GCM

The hard requirement is **authenticated encryption**: every change to the file must be detected. Without authentication, ciphertext can be modified unnoticed.

| Option | Authenticated | Windows CNG |
| --- | --- | --- |
| AES-ECB | No | Yes (**rejected**: leaks data patterns) |
| Plain AES-CBC | No | Yes (**rejected**) |
| AES-GCM | Yes (AEAD) | Yes |
| ChaCha20-Poly1305 | Yes (AEAD) | Not used (missing on older Windows) |
| **AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC)** | **Yes** | **Yes** |

- **Why it is used:** it is authenticated and it is the format of existing `.mwr` files. It was chosen while the project still had an old compatibility constraint that ruled out AES-GCM; that constraint no longer exists.
- **Should it change:** CNG has AES-GCM, but switching would need FormatVersion 3 with a new `SymAlgo`, and the old read path would have to stay.
- **Why Encrypt-then-MAC:** it is the safest order. The reader verifies the MAC (constant-time) **before** decrypting, so there is no padding oracle and unauthenticated data is never processed.
- **MAC scope:** the MAC covers the whole Header, the chunk index, the final-chunk flag, the IV and the ciphertext. Modifying the Header, reordering chunks or truncating the file is therefore detected.
- **AES-256 rather than AES-128:** almost the same cost, with more security margin (including against Grover's algorithm on quantum computers).
- **HMAC-SHA256:** 256-bit tag, available everywhere; the tag is not truncated to keep the maximum margin.

## 7. 64-byte Session Key and a random IV per chunk

- **Two separate keys: 32 bytes for AES and 32 bytes for HMAC.** Using one key for both encryption and MAC is bad practice. Here both keys are generated randomly and independently, so no key derivation function (KDF) is needed.
- **A new Session Key per file.** A leaked key for one file does not affect others. Encrypting the same file twice gives two completely different results.
- **A random 16-byte IV per chunk.** CBC requires an unpredictable IV, and a random IV is the simplest way to guarantee that. The cost is 16 bytes per chunk, negligible next to 1 MiB.

## 8. 1 MiB chunks and the final-chunk flag

- **Constant memory** regardless of file size, so multi-GB files can be encrypted.
- **Each chunk is authenticated separately.** Bad data is detected at that chunk, and unauthenticated data never reaches the decompressor.
- **Why 1 MiB:** large enough for the per-chunk overhead (4 + 16 + 32 bytes, about 0.005%) to be negligible, small enough not to use much RAM.
- **The `isFinal` flag is in the MAC** to stop an attacker from dropping the whole last chunk. Without it, a file cut exactly at a chunk boundary would still look valid.

## 9. Raw DEFLATE, compress before encrypting

- **Compress first, encrypt second.** Encrypted data is nearly random and does not compress.
- **Raw DEFLATE (RFC 1951)** instead of zlib or gzip: no header or Adler-32 checksum is needed because HMAC already protects integrity and the reader also checks the total size. `MiniWinrar` decompresses with zlib (`inflateInit2` with windowBits = -15).
- **"Solid" compression** (all entries in one DEFLATE stream): a folder with many small files compresses much better than compressing each file separately.
- **zlib's default level (6):** a balance between speed and ratio.

## 10. Key ID = SHA-256 of the Public Key

- `KeyID` = first 16 bytes of SHA-256(DER SubjectPublicKeyInfo).
- **Anyone with the Public Key can compute it**; no ID registration or synchronisation. Two different Public Keys practically cannot collide (128 bits).
- **Canonical DER of the SPKI** is used because it is a normalised form that CryptoAPI (`CryptEncodeObjectEx`) and other libraries agree on. When generating a key, `MiniWinrar` builds the SPKI itself (`CNG_RSA_PUBLIC_KEY_BLOB` → PKCS#1 → SPKI with `NULL` parameters). Verified: Key IDs of keys generated by the previous version are recomputed identically.
- **Only 16 bytes** instead of all 32 to keep the Header compact; 128 bits is still far more than enough to avoid collisions.

## 11. Random number generator

- **C++:** `BCryptGenRandom` with `BCRYPT_USE_SYSTEM_PREFERRED_RNG` — the OS CSPRNG (NIST SP 800-90A CTR_DRBG inside CNG).
- **RSA key pair generation:** `BCryptGenerateKeyPair` also uses the OS CSPRNG.
- **No `rand()` or `std::mt19937`:** they are not cryptographically secure.

## 12. Key format, byte order, time

| Choice | Reason |
| --- | --- |
| Public Key as PEM SPKI, Private Key as PEM PKCS#8 | Standard formats readable by OpenSSL and CryptoAPI; text, so easy to exchange. `MiniWinrar` reads/writes them with `CryptEncodeObjectEx`/`CryptDecodeObjectEx` (`PKCS_PRIVATE_KEY_INFO`, `CNG_RSA_PRIVATE_KEY_BLOB`) |
| Little-endian, written byte by byte | Matches common x86/x64 machines; explicit writing does not depend on struct padding or CPU architecture (cross-checked x86 ↔ x64) |
| Times as Unix timestamps in milliseconds, 8 bytes | Required by the assignment; independent of time zone; `int64` covers hundreds of millions of years |
| UTF-8 strings with a `u16` length | Supports Vietnamese and other Unicode file names; independent of code pages |

## 13. Windows CNG instead of an external crypto library

- **Lighter:** CNG (`bcrypt.dll`, `crypt32.dll`) ships with Windows, so no crypto library has to be built or distributed. When mbedTLS was dropped, the encryption executable (the predecessor of `MiniWinrar.exe`) went from 464 KB to 162 KB (x64), and the Solution lost 79 mbedTLS `.c` files.
- **Has everything needed:** RSA key pair generation, RSA-OAEP-SHA256, AES-CBC (PKCS#7 padding), HMAC-SHA256, SHA-256, CSPRNG; PEM/DER through `CryptStringToBinaryA`, `CryptBinaryToStringA`, `CryptDecodeObjectEx`, `CryptEncodeObjectEx`, `CryptImportPublicKeyInfoEx2`. Requires Windows 8 or later (because of `CNG_RSA_PRIVATE_KEY_BLOB`).
- **zlib is kept:** the Windows Compression API only offers MSZIP/XPRESS/LZMS, not raw DEFLATE; zlib (15 `.c` files) is still the lightest way to compress and decompress raw DEFLATE. The earlier design used mbedTLS 3.5.2 (see section 15).

## 14. Overall security level and limits

- **Overall security ≈ 128 bits**, limited by RSA-3072. AES-256 and HMAC-SHA256 are stronger than that.
- **Quantum computers:** RSA of any key length is broken by Shor's algorithm. Quantum resistance would need a post-quantum algorithm (for example ML-KEM, FIPS 203) to wrap the Session Key. The format already has the `KeyWrapAlgo` field for this.
- **Private Keys are stored without a password:** real-world security depends on protecting the keystore folder.
- **The Header is not encrypted:** algorithm names, Key ID and total data size can be read without a key. The assignment requires this (File Size and Key ID are in the Header). Content, file names and all metadata are encrypted.

## 15. Design history

| Version | Change | Reason |
| --- | --- | --- |
| FormatVersion 1 | AES-256-GCM, zlib compression, single file | Initial design |
| **FormatVersion 2** | **AES-256-CBC + HMAC-SHA256, raw DEFLATE**, multiple entries | Whole-folder encryption and the compatibility constraint of the time |
| FormatVersion 2 (format unchanged) | From mbedTLS 3.5.2 to Windows CNG | Lighter, no external crypto library |
| FormatVersion 2 (format unchanged) | Encryption, decryption, compression, decompression and key management in one C++ program, `MiniWinrar` | Assignment: a single tool |
| FormatVersion 2 (format unchanged) | "Lego" architecture: `core/` uses only interfaces, bricks in `bricks/`, assembled in `app/main.cpp` | Replace or remove parts without touching the core |
| FormatVersion 2 (format unchanged) | Functions return `ErrorCode` with module `core/Error`; C++14 standard | Simple error reporting; builds with C++14 compilers |
| FormatVersion 2 (EntryVersion 2) | birthtime and Attributes removed from entry records; EntryVersion 1 still readable | User request |
