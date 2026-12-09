# Detailed usage

English · [Tiếng Việt](../vi/USAGE.md) · [Documentation index](../README.md)

The command summary and exit codes are in the [README](../../README.md#-usage). This page has the full examples.

## 1. Examples: encrypting with `encrypt`

The examples run in PowerShell, in the folder that holds the data. The output is real output; the Key IDs belong to that run, yours will differ. Get your Key ID with `MiniWinrar keys list`.

**1. Create a key, then encrypt one file.** By default the `.mwr` file is written next to the original as `<file name>.mwr`, and the content is compressed with DEFLATE.

```text
PS> MiniWinrar keygen --name "Alice"
Generated RSA-3072 key pair. Key ID: e61a492ccc8151132476ee13d900d9f4

PS> MiniWinrar encrypt hello.txt --key e61a492ccc8151132476ee13d900d9f4
Encrypted: hello.txt -> hello.txt.mwr
  Key ID  : e61a492ccc8151132476ee13d900d9f4
  Entries : 1 file(s), 0 folder(s)
  Size    : 47 -> 582 bytes
  Chunks  : 1
```

For a small file the `.mwr` is larger than the original: every archive has a 434-byte Header (mostly the RSA-3072-encrypted Session Key), plus an IV and a MAC per chunk.

**2. Encrypt a whole folder.** The full tree (including empty folders and Vietnamese names) goes into one file. Quote names that contain spaces.

```text
PS> MiniWinrar encrypt "Dự án mẫu" --key e61a492ccc8151132476ee13d900d9f4
Encrypted: Dự án mẫu -> Dự án mẫu.mwr
  Key ID  : e61a492ccc8151132476ee13d900d9f4
  Entries : 6 file(s), 5 folder(s)
  Size    : 2600089 -> 2601950 bytes
  Chunks  : 3
```

**3. Choose the output with `--out`.** The target folder must already exist; `MiniWinrar` does not create it.

```text
PS> mkdir backup
PS> MiniWinrar encrypt "tài liệu lớn.txt" --key e61a492ccc8151132476ee13d900d9f4 --out backup\tai-lieu.mwr
Encrypted: tài liệu lớn.txt -> backup\tai-lieu.mwr
  Key ID  : e61a492ccc8151132476ee13d900d9f4
  Entries : 1 file(s), 0 folder(s)
  Size    : 2700000 -> 8470 bytes
  Chunks  : 1
```

Repetitive text compresses very well: 2.7 MB down to 8.5 KB.

**4. No compression: `--compression none`.** Use it for data that is already compressed or random (JPEG, MP4, ZIP…). Compressing it again saves nothing and only costs time.

```text
PS> MiniWinrar encrypt big.bin --key e61a492ccc8151132476ee13d900d9f4 --compression none
Encrypted: big.bin -> big.bin.mwr
  Key ID  : e61a492ccc8151132476ee13d900d9f4
  Entries : 1 file(s), 0 folder(s)
  Size    : 3500000 -> 3500754 bytes
  Chunks  : 4
```

**5. Encrypt for someone else.** You only need the recipient's (Bob's) Public Key. After encrypting, even you cannot open the file; only Bob, who holds the Private Key, can.

```text
# Bob: export the Public Key and send the .pub.pem file to Alice
PS> MiniWinrar keys export 2fbe982992b04c8216db0c32af36728e --out .

# Alice: import Bob's Public Key, then encrypt for Bob
PS> MiniWinrar keys import 2fbe982992b04c8216db0c32af36728e.pub.pem --name "Bob"
Public key imported. Key ID: 2fbe982992b04c8216db0c32af36728e

PS> MiniWinrar keys list
2fbe982992b04c8216db0c32af36728e  public  RSA-3072   2026-12-08 15:57:51Z  Bob
e61a492ccc8151132476ee13d900d9f4  pair    RSA-3072   2026-12-08 15:57:41Z  Alice

PS> MiniWinrar encrypt hello.txt --key 2fbe982992b04c8216db0c32af36728e --out for-bob.mwr
Encrypted: hello.txt -> for-bob.mwr

PS> MiniWinrar decrypt for-bob.mwr --out alice-try          # Alice does not have Bob's Private Key
Error: No private key for key ID 2fbe982992b04c8216db0c32af36728e in key store ...
```

**6. Use another keystore with `--keystore`** (or the `MWR_KEYSTORE` environment variable). Handy for experiments that should not touch the real keystore.

```text
PS> MiniWinrar encrypt hello.txt --key 2fbe982992b04c8216db0c32af36728e --keystore D:\keys-test
PS> $env:MWR_KEYSTORE = "D:\keys-test"     # applies to the following commands in this window
```

**7. Inspect the new file without decrypting it:** `MiniWinrar info backup\tai-lieu.mwr` (see [section 3](#3-sample-miniwinrar-info-output)).

**8. Encrypt without HMAC (`--no-mac`, not recommended):** AES-256-CBC only. The content stays secret, but a modified file is **not** detected: it decrypts to wrong data without an error (see [SECURITY.md](SECURITY.md#archives-without-mac---no-mac)). Both commands print a warning, and `MiniWinrar info` shows `SymAlgo : 3`. Decrypt as usual; `MiniWinrar` reads the algorithm from the Header.

```text
PS> MiniWinrar encrypt my-folder --key 35de0f4a86c9a6dac01cf7f5c1a13a69 --out s.mwr --no-mac
Warning: --no-mac: the archive is encrypted with AES-256-CBC only, without HMAC.
         Modified, truncated or reordered data will NOT be detected when decrypting.
Encrypted: my-folder -> s.mwr
  Key ID  : 35de0f4a86c9a6dac01cf7f5c1a13a69
  Cipher  : AES-256-CBC, no MAC - modifications are NOT detected (Windows CNG)
  ...
PS> MiniWinrar decrypt s.mwr --out out
Decrypted: s.mwr -> out\my-folder
  ...
  Warning : archive made with --no-mac (AES-256-CBC only): modifications could not be detected
```

**9. Smallest archive: `--compression lzma`.** LZMA2 (the 7-Zip format) looks back 32 MiB for repeated data instead of DEFLATE's 32 KiB, so it compresses noticeably better: the same text file as in example 3 becomes 1,062 bytes instead of 8,470, and a real 218 MB program folder 42 MB instead of 77 MB (smaller than WinRAR's best setting, see [README](../../README.md#deflate-vs-lzma-vs-winrar)). It is about 3–10× slower to encrypt and needs about 400 MB of memory; decryption needs about 40 MB. Decrypt as usual: `MiniWinrar` reads `Compression : 3` from the Header.

```text
PS> MiniWinrar encrypt "tài liệu lớn.txt" --key d43d798dce2b5637e2afbdc5941d2945 --compression lzma
Encrypted: tài liệu lớn.txt -> tài liệu lớn.txt.mwr
  Key ID  : d43d798dce2b5637e2afbdc5941d2945
  Cipher  : AES-256-CBC + HMAC-SHA256 (Windows CNG)
  Entries : 1 file(s), 0 folder(s)
  Size    : 2700000 -> 1062 bytes
  Chunks  : 1
PS> MiniWinrar info "tài liệu lớn.txt.mwr"
  ...
  Compression   : 3 (LZMA2 level 5, 32 MiB dictionary (LZMA SDK 25.01))
```

## 2. Common encryption errors

| Situation | Output | Exit code |
| --- | --- | :---: |
| `--key` missing | `Error: Usage: MiniWinrar encrypt <file\|folder> --key <keyid> ...` | `1` |
| Malformed Key ID | `Error: Invalid key ID (expected 32 hex characters): 1234` | `1` |
| Unsupported compression | `Error: Unknown compression: zstd` | `1` |
| Key not in the keystore | `Error: Key 0123…cdef not found in key store …` | `3` |
| Source file/folder does not exist | `Error: Cannot open '…\missing.txt' (Win32 error 2: …)` | `3` |
| Folder of `--out` does not exist | `Error: Cannot create 'backup\du-an.mwr.tmp' (Win32 error 3: …)` | `5` |

> ⚠️ If the target `.mwr` file exists, `encrypt` **overwrites it without asking**. Never set `--out` to the source file: the original would be lost. Both issues are recorded in [EVALUATION_REPORT.md](EVALUATION_REPORT.md) (F-01, F-02).

## 3. Sample `MiniWinrar info` output

```text
[Header]
  Signature     : MINIWRAR
  Version       : 2
  HeaderSize    : 434
  SymAlgo       : 2 (AES-256-CBC + HMAC-SHA256 (Windows CNG))
  KeyWrapAlgo   : 1 (RSA-OAEP-SHA256 (Windows CNG, new keys RSA-3072))
  Compression   : 2 (raw DEFLATE (zlib 1.3.1))
  ArchiveType   : 2 (folder)
  File Size     : 2600089 bytes (total of all files)
  Key ID        : 1eaeef6d34f9b579e13cadc43e4fd970
  ChunkSize     : 1048576
  EntryCount    : 11
  EncSessionKey : 384 bytes (session key encrypted with the public key)
[Entries]
  <DIR>            0  2026-12-01T17:30:05.401Z  Dự án mẫu
  <DIR>            0  2020-01-02T03:04:05.678Z  Dự án mẫu/docs
             2600000  2026-12-01T17:30:05.397Z  Dự án mẫu/docs/data.bin
                  24  2026-12-01T17:30:05.376Z  Dự án mẫu/README.md
```

The `[Entries]` part is shown only when the keystore holds the archive's Private Key.

## 4. Keystore layout

Default: `%APPDATA%\MiniWinrar\keystore\`. Change it with `--keystore <dir>` or the `MWR_KEYSTORE` environment variable (`--keystore` wins).

```text
keystore\
└── <keyid>\
    ├── public.pem     -----BEGIN PUBLIC KEY-----   (always present)
    ├── private.pem    -----BEGIN PRIVATE KEY-----  (PKCS#8; only for your own key pairs)
    └── key.info       id, name, algorithm, created, kind
```
