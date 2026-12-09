# MiniWinrar — `.mwr` file format specification (FormatVersion 2)

English · [Tiếng Việt](../vi/FORMAT_SPEC.md) · [Documentation index](../README.md)

Why each algorithm and parameter was chosen is explained in [DESIGN_RATIONALE.md](DESIGN_RATIONALE.md).

This is the single source of truth for the `MiniWinrar` program (C++14 / Windows CNG / zlib), for both encryption and decryption. FormatVersion 2 is kept stable so that existing `.mwr` files can still be opened.

## 1. Algorithms

| Component | Choice | Parameters | API in `MiniWinrar` |
| --- | --- | --- | --- |
| Content encryption | AES-256-CBC, PKCS#7 padding | 32-byte key, random 16-byte IV per chunk | CNG `BCryptEncrypt`/`BCryptDecrypt` + `BCRYPT_BLOCK_PADDING` |
| Authentication | HMAC-SHA256, Encrypt-then-MAC | 32-byte key, 32-byte MAC | CNG SHA-256 with `BCRYPT_ALG_HANDLE_HMAC_FLAG` |
| Session Key | 64 random bytes = `EncKey (32)` ‖ `MacKey (32)`, new for every `.mwr` file | — | `BCryptGenRandom` |
| Session Key encryption (stored in the Header) | RSA-OAEP | RSA-3072, SHA-256, MGF1-SHA-256, no label | CNG `BCRYPT_PAD_OAEP` |
| Compression | raw DEFLATE (RFC 1951, no zlib/gzip header), the default | default level | zlib `deflateInit2`/`inflateInit2`, windowBits = -15 |
| Compression (`--compression lzma`) | LZMA2 (the 7-Zip format), one solid stream | level 5, 32 MiB dictionary | LZMA SDK `Lzma2Enc_Encode2`/`Lzma2Dec_DecodeToBuf`; the stream starts with the 1-byte LZMA2 property (see below) |
| Random numbers | `BCryptGenRandom` (the OS CSPRNG) | — | — |
| Byte order | Little-endian for every integer | — | — |
| Chunk size | 1 MiB (1048576 bytes) of plaintext | must be a multiple of 16 | — |

### Algorithm ↔ brick

Every ID byte in the Header maps to a brick in `MiniWinrar/bricks/`, looked up by `AlgorithmRegistry` (`core/Components.h`) when a file is read. An ID with no registered brick → error `Unsupported SymAlgo/KeyWrapAlgo/CompressionAlgo N` (exit code 2).

| Header field | ID | Brick | Interface |
| --- | --- | --- | --- |
| `SymAlgo` | `2` | `bricks/cng/CngAesCbcHmac` (`CngAesCbcHmacSuite`), the default | `ICipherSuite` |
| `SymAlgo` | `3` | `bricks/cng/CngAesCbc` (`CngAesCbcSuite`), written by `MiniWinrar encrypt --no-mac` | `ICipherSuite` |
| `KeyWrapAlgo` | `1` | `bricks/cng/CngRsa` (`CngRsaKeyFactory`) | `IKeyFactory`, `IPublicKey`, `IPrivateKey` |
| `CompressionAlgo` | `2` | `bricks/zlib/DeflateCodec` | `ICompressionCodec` |
| `CompressionAlgo` | `3` | `bricks/lzma/LzmaCodec` (written by `MiniWinrar encrypt --compression lzma`) | `ICompressionCodec` |
| `CompressionAlgo` | `0` | `bricks/store/StoreCodec` (written by `MiniWinrar encrypt --compression none`) | `ICompressionCodec` |

A new algorithm = a new brick with a new ID. The pipeline (`core/`) does not change, but files using the new ID can only be opened by an `MiniWinrar` build that has that brick.

Processing order: **compress → encrypt**. All entries (metadata + data) are compressed into **one** stream ("solid" compression, like RAR); that stream is then split into chunks and encrypted.

The LZMA2 stream (`CompressionAlgo = 3`) is `[1 byte property][LZMA2 packets][0x00]`. The property byte `p` (0…40) gives the dictionary size `(2 | (p & 1)) << (p / 2 + 11)` bytes; the writer uses `26` (32 MiB). The reader refuses `p > 32` (more than 256 MiB), because the decompressor allocates the whole dictionary. The final `0x00` packet is the end marker: a stream without it is truncated.

## 2. File layout

Every integer is **little-endian**. With RSA-3072 the Header is 434 bytes:

```text
offset 0                                       offset 434 (RSA-3072: 50 + 384)
|<------------------ HEADER ------------------>|<---------------- CONTENT ---------------->|
+------------------+---------------------------+-----------+-----------+-------+-----------+
|  50 bytes fixed  |  EncSessionKey (N bytes)  |  CHUNK 0  |  CHUNK 1  |  ...  |  CHUNK n  |
+------------------+---------------------------+-----------+-----------+-------+-----------+
```

A full chunk (1 MiB of plaintext) is `4 + 16 + 1048592 + 32 = 1048644` bytes.

```text
+--------------------------------------------+
| HEADER (HeaderSize bytes, not encrypted)   |  covered by the MAC of every chunk
+--------------------------------------------+
| CONTENT                                    |
|   Chunk 0: [u32 Len][IV 16][Ct Len][MAC 32]|
|   ...                                      |
|   Chunk N (isFinal = 1)                    |
+--------------------------------------------+

Content plaintext (after decrypting and joining the chunks) = Compress(
    [Entry record 0][Data 0][Entry record 1][Data 1] ... [Entry record EntryCount-1][Data])
```

## 3. Header

| Offset | Size | Type | Field | Value / notes |
| --- | --- | --- | --- | --- |
| 0 | 8 | byte[8] | Signature | ASCII `MINIWRAR` = `4D 49 4E 49 57 52 41 52` |
| 8 | 2 | u16 | FormatVersion | `2` |
| 10 | 2 | u16 | HeaderSize | `50 + N` (RSA-3072: `434` = `B2 01`) |
| 12 | 1 | u8 | SymAlgo | `2` = AES-256-CBC + HMAC-SHA256 (default), `3` = AES-256-CBC without MAC (`--no-mac`) |
| 13 | 1 | u8 | KeyWrapAlgo | `1` = RSA-OAEP-SHA256 |
| 14 | 1 | u8 | CompressionAlgo | `0` = none, `2` = raw DEFLATE, `3` = LZMA2 |
| 15 | 1 | u8 | ArchiveType | `1` = single file, `2` = folder |
| 16 | 8 | u64 | OriginalSize | Total content size of all files (bytes) — the "File Size" field |
| 24 | 16 | byte[16] | KeyID | First 16 bytes of SHA-256(DER SubjectPublicKeyInfo) |
| 40 | 4 | u32 | ChunkSize | `1048576` |
| 44 | 4 | u32 | EntryCount | Number of entries (files + folders); `1` when ArchiveType = 1 |
| 48 | 2 | u16 | EncSessionKeyLen | N (RSA-3072: `384` = `80 01`) |
| 50 | N | byte[N] | EncSessionKey | **Encrypted Session Key** = RSA-OAEP(PublicKey, 64-byte SessionKey) |

"The information needed to recover the Session Key" is `KeyWrapAlgo`, `KeyID`, `EncSessionKeyLen` and `EncSessionKey`.

## 4. Chunk (Encrypt-then-MAC)

| Field | Size | Notes |
| --- | --- | --- |
| CipherLen | 4 (u32) | Ciphertext length, a multiple of 16, `16..ChunkSize+16` |
| IV | 16 | Random, one IV per chunk |
| Ciphertext | CipherLen | AES-256-CBC(EncKey, IV, PKCS#7(chunk plaintext)) |
| MAC | 32 | HMAC-SHA256(MacKey, `Header` ‖ `LE64(index)` ‖ `u8 isFinal` ‖ `IV` ‖ `Ciphertext`). **Absent (0 bytes) for `SymAlgo 3`** |

**`SymAlgo 3` (`--no-mac`)**: same layout without the MAC field, so a chunk is `[CipherLen][IV][Ciphertext]`. The Session Key is 32 bytes (EncKey only). Nothing is authenticated: not the chunks, not the Header, not the chunk order nor the final chunk. A modified ciphertext decrypts to wrong data without an error; only damage that breaks a structure (RSA-OAEP, padding, compressed stream, entry records, sizes) is still rejected. See [SECURITY.md](SECURITY.md#archives-without-mac---no-mac).

- The plaintext stream is split into chunks of `ChunkSize` bytes. Every chunk except the last has **exactly** `ChunkSize` bytes of plaintext; the last one has `0..ChunkSize`. There is always at least 1 chunk.
- `isFinal = 1` only on the last chunk. The reader determines `isFinal` by checking whether the chunk just read ends exactly at the end of the file.
- **The MAC must be verified before decrypting** (constant-time comparison), so there is no padding oracle.
- Because the Header, the chunk index and the isFinal flag are all covered by the MAC, modifying the Header, reordering chunks, truncating, or dropping the last chunk is detected.

## 5. Entry record

Writers always write **EntryVersion 2**. A record is `4 + 39 + P + E` bytes long.

| Offset | Size | Type | Field | Notes |
| --- | --- | --- | --- | --- |
| 0 | 4 | u32 | EntryLen | Number of bytes after this field (`39 + P + E`) |
| 4 | 2 | u16 | EntryVersion | `2` |
| 6 | 8 | i64 | atime | Unix ms — last access time |
| 14 | 8 | i64 | ctime | Unix ms — metadata change time (Windows: `ChangeTime`) |
| 22 | 8 | i64 | mtime | Unix ms — content modification time |
| 30 | 1 | u8 | FileType | `1` = file, `2` = folder |
| 31 | 8 | u64 | DataSize | Number of data bytes right after the record (`0` for folders) |
| 39 | 2 | u16 | PathLen | P |
| 41 | P | UTF-8 | FilePath | Path inside the archive, `/` separator |
| 41+P | 2 | u16 | ExtLen | E |
| 43+P | E | UTF-8 | Extension | File type by extension, e.g. `.pdf` (empty for folders) |

Times are Unix timestamps in **milliseconds**, type `int64` (8 bytes). Conversion from Windows: `(FILETIME − 116444736000000000) / 10000`.

Creation time (birthtime) and Windows attributes are **not stored**. Extracted files get the extraction time as their creation time and default attributes.

### EntryVersion 1 (legacy, still readable)

`.mwr` files created before 2026-12-08 use EntryVersion 1: it adds `birthtime` (i64, right after `mtime`) and `Attributes` (u32, right after `FileType`). The record is `4 + 51 + P + E` bytes; PathLen is at offset 51.

| Offset | Size | Field (differences from version 2) |
| --- | --- | --- |
| 30 | 8 | birthtime (i64) |
| 38 | 1 | FileType |
| 39 | 4 | Attributes (u32) |
| 43 | 8 | DataSize |
| 51.. | | PathLen, FilePath, ExtLen, Extension as in version 2 |

Readers accept both version 1 and version 2 but **ignore** the version 1 `birthtime` and `Attributes`. Any EntryVersion other than 1 and 2 is rejected (`Unsupported entry version N`, exit code 2). The Header's `FormatVersion` stays `2` because the Header did not change; each entry record carries its own version.

### Path rules

- **ArchiveType = 1 (single file):** exactly 1 file entry, `FilePath` = the file name (no `/`).
- **ArchiveType = 2 (folder):**
  - The first entry is the root folder, `FilePath` = the folder name.
  - Every other entry is under the root folder (`<root>/...`).
  - Pre-order traversal: a folder always comes before its content.
  - Empty folders have their own entry.
  - Symlinks/junctions/reparse points are skipped, never followed.
- **The reader rejects:**
  - Generic rules (pipeline, `core/Decryptor.cpp`):
    - empty segments, `.`, `..`
    - the characters `/`, `\`, control characters (codes 0–31)
    - entries outside the root folder
  - Rules of the target file system (`IFileSystem::IsValidName`; on Windows `Win32FileSystem`):
    - characters invalid in Windows file names (`<>:"|?*`)
    - segments ending in a space or a dot
    - reserved device names (`CON`, `NUL`, `COM1`…)

## 6. Key files and Key ID

| Item | Format | Location |
| --- | --- | --- |
| Public Key | PEM `-----BEGIN PUBLIC KEY-----` (SubjectPublicKeyInfo, canonical DER) | `<keystore>\<keyid>\public.pem`; exported for sharing as `<keyid>.pub.pem` |
| Private Key | PEM `-----BEGIN PRIVATE KEY-----` (PKCS#8, unencrypted) | `<keystore>\<keyid>\private.pem` (only for your own key pairs) |
| Key information | `key=value` text (`id`, `name`, `algorithm`, `created`, `kind` = `pair`/`public`) | `<keystore>\<keyid>\key.info` |

**Key ID** = first 16 bytes of SHA-256(DER SubjectPublicKeyInfo), shown as 32 lowercase hex characters.

- From a PEM file: `CryptDecodeObjectEx(X509_PUBLIC_KEY_INFO)` → `CryptEncodeObjectEx` (canonical DER) → SHA-256 (CNG).
- From a Private Key / newly generated key: `BCRYPT_RSAPUBLIC_BLOB` → `CNG_RSA_PUBLIC_KEY_BLOB` (PKCS#1) → SPKI with `rsaEncryption` + `NULL` parameters → same process as above.
- These DER bytes match what earlier versions computed, so existing keystores keep working.

## 7. Decryption rules

1. Check the Header:
   - Correct signature, `FormatVersion = 2`, `ArchiveType ∈ {1, 2}`.
   - `SymAlgo`, `KeyWrapAlgo`, `CompressionAlgo` all have a registered brick (current build: `{2, 3}`, `1`, `{0, 2, 3}`).
   - `HeaderSize = 50 + EncSessionKeyLen`.
   - `ChunkSize` between 1 and 64 MiB and valid for the cipher suite (AES-CBC: a multiple of 16).
   - `EntryCount ≥ 1`.
2. Find the Private Key by KeyID (the key must have the same `KeyWrapAlgo`), decrypt with RSA-OAEP-SHA256. The Session Key must be exactly the cipher suite's `session_key_size()` (AES-CBC + HMAC: 64 bytes; AES-CBC without MAC: 32 bytes).
3. For each chunk:
   - Check `CipherLen`.
   - Verify the MAC (constant time).
   - Decrypt AES-CBC.
   - Check the plaintext size: exactly `ChunkSize` unless it is the last chunk.
4. Decompress (inflate or LZMA2), read exactly `EntryCount` entries, write `DataSize` bytes for each file.
5. After the last entry there must be no extra data; the last chunk must have been authenticated; the sum of `DataSize` must equal `OriginalSize`.
6. Write everything into a hidden staging folder inside the target folder, and move it into place only when every check has passed. On error, delete the staging folder. With `--overwrite`, the old copy is first renamed as a backup and deleted only after the move succeeds.
7. Restore mtime and atime for files and folders. Folders are processed deepest first, after all content is written. ctime is managed by the OS, so it is only shown, never set. Creation time and attributes are not stored, so they are not restored.
