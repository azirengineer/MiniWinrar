# MiniWinrar (`MiniWinrar`) — Evaluation report of the compression and encryption tool

English · [Tiếng Việt](../vi/EVALUATION_REPORT.md) · [Documentation index](../README.md)

- **Evaluation date:** 2026-12-08
- **Version:** commit `82f2c8c`, rebuilt from source the same day, all 4 configurations (x64/x86 × Release/Debug), `/W4`: 0 warnings, 0 errors.
- **Machine:** a Windows desktop PC (x64), Python 3.
- **Tools:** `tools/test_mwr.py` (automated test), `tools/mwrref.py` (a Python reference implementation of the `.mwr` format, written independently from `FORMAT_SPEC.md`).
- **Note (2026-12-08):** both scripts were later removed from the project on request. This report is kept as the result of that evaluation; the commands in §6 no longer run. The current test script is `tools\test_mwr.bat` ([TESTING.md](TESTING.md)).
- **Update after the report (2026-12-08):** on request, metadata no longer stores `birthtime` and `Attributes` (EntryVersion 2; old files still open). Items below that say "attributes, birthtime match" describe the evaluated version. Results after the change: [VERIFICATION_LOG.md §19](../vi/VERIFICATION_LOG.md#19-bỏ-birthtime-và-attributes-khỏi-metadata-entryversion-2-2026-12-08) (Vietnamese).
- New terms (fuzzing, reference implementation, throughput…) are in [GLOSSARY.md §9](GLOSSARY.md#9-testing-and-evaluation).

## 1. Summary

| | Result |
| --- | --- |
| Total checks | **729** (178 × 4 builds + 17 shared checks) |
| PASS | **709** |
| WARN (works, but with a risk or limitation) | **16** = 4 issues × 4 builds |
| FAIL | **4** = **1 defect** × 4 builds |
| Run time | 150 seconds (including benchmarks) |

**Conclusion:** the core of `MiniWinrar` is very solid: cryptography, format, tamper resistance and protection against malicious archives. The test suite threw more than 100 kinds of damaged or malicious input at it, and none made the tool crash, hang, write outside the target folder or leave garbage behind.

The weak spot is **handling of the output file during encryption**. There is **1 High-severity defect**: `encrypt --out` pointing at the input file deletes the original data. There are 3 smaller issues in the same area. All 4 are easy to fix and need no format change.

### Scorecard

The ratings below are the evaluator's judgement, based on the figures in the following sections.

| Criterion | Rating | Main evidence |
| --- | :---: | --- |
| Cryptographic algorithms and parameters | ✅ Good | AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC), RSA-3072 OAEP-SHA256, a new session key per file (§3.1) |
| Integrity and tamper resistance | ✅ Very good | 31/31 kinds of modification rejected, 240/240 fuzz cases cleanly rejected (§3.2) |
| Safe extraction (path traversal) | ✅ Very good | 36/36 malicious archives blocked, 0 files escaped (§3.3) |
| Round-trip and metadata correctness | ✅ Very good | 13/13 data sets byte-identical; attributes, mtime, birthtime, atime match to the ms (§3.4) |
| Specification conformance, compatibility | ✅ Very good | An independent Python implementation reads/writes `MiniWinrar` files in both directions; 16/16 cross-build combinations (§3.5) |
| Compression ratio | 🟡 Average | Same as zlib level 6 / ZIP; 30% behind bzip2 and 24% behind LZMA on text (§3.6) |
| Speed | 🟡 Fair | Compression 47 MB/s (single thread), decompression 390–700 MB/s; many small files extract slowly (14 MB/s) (§3.6) |
| Memory | ✅ Very good | Peak RAM about 8 MB, constant from 16 MB to 256 MB files (§3.6) |
| Error handling and exit codes | ✅ Good | Correct error class, clear message, no partial files left (§3.7) |
| Safety of output-file handling | 🔴 Needs fixing | F-01 (High), F-02, F-05, F-06 (§4) |
| Private key protection | 🟠 Limited | Private Key stored unencrypted (F-03) |

## 2. Method

### 2.1. How it was tested

`python tools/test_mwr.py` ran **the built `MiniWinrar.exe` files themselves**, without modifying the tool. Each build had its own work folder and keystore under `verify/auto/` (in `.gitignore`), passed with `--keystore` / `MWR_KEYSTORE`. The script checked that the user's real keystore (`%APPDATA%\MiniWinrar`) was not touched, and that check passed.

| Group | Content | Checks per build |
| --- | --- | ---: |
| `CLI` | help, version, usage errors → exit 1 | 9 |
| `KEY` | keygen, list, export, import, delete; Key ID recomputed in Python | 17 |
| `RT` | Round trip of 13 data sets (+ long path); encryption with a keystore holding **only the Public Key**; atime; `info` | 40 |
| `FMT` | Header, chunk layout, exact sizes, IV, session key, compatibility with the Python implementation | 22 |
| `TAMPER` | 31 kinds of file modification and 3 kinds of wrong key | 34 |
| `PATH` | 40 archives **validly encrypted** with a real Public Key: 36 malicious or malformed, 3 controls, 1 behaviour-dependent; plus 1 check that no file escaped | 41 |
| `FUZZ` | 60 random mutations (seed 1772) | 1 |
| `IO` | Overwrite, default target folder, locked file, junction, name clashes | 14 |

Plus 16 cross-build decryption combinations (`XBUILD`) and 1 keystore isolation check.

### 2.2. Why a reference implementation

If only `MiniWinrar` is used to check `MiniWinrar`, a defect present in both directions (written wrong and read wrong in the same way) would never show up. `tools/mwrref.py` was rewritten from the specification in pure Python: a hand-written AES-256 checked against the FIPS-197 test vector; RSA-OAEP with `pow()`; HMAC and DEFLATE from the standard library. It was used for two things:

1. Reading archives created by `MiniWinrar`, and letting `MiniWinrar` read archives it created. Both directions passed, including with ChunkSize 16 bytes, 1 KiB and 4 KiB. This proves **the on-disk format matches the specification**, not just that `MiniWinrar` "agrees with itself".
2. Creating malicious archives that `MiniWinrar` would never produce, for example an entry `root/../evil.txt` that is encrypted and MAC-signed correctly. Only `MiniWinrar`'s path checks can stop these; the authentication layer does not help.

### 2.3. Test data

| Data set | Purpose |
| --- | --- |
| `empty.txt` (0 bytes), `hello.txt` | Edge case, basic path |
| `tài liệu 中文 😀 𝄞.txt` | Unicode, characters outside the BMP (UTF-16 surrogate pairs) |
| `random.bin` 3.5 MB | Incompressible, 4 chunks |
| `server.log` 6 MB | Compresses well |
| `Dự án mẫu/` | 168 entries: deep nesting, empty folders, 150 small files; Hidden/ReadOnly/System files; deliberately old mtime and birthtime |
| `edge1/2/3.bin` (`--compression none`) | Data streams of exactly 1 MiB, 2 MiB, 1 MiB + 1 byte: chunk boundaries |
| `withlink/` | A junction pointing to itself (loop) and one pointing outside (data leak) |
| `longpath/` | A path longer than 260 characters |

## 3. Detailed results

All figures below come from the 2026-12-08 run. The four builds gave identical results unless stated otherwise.

### 3.1. Cryptography

| Check | Result |
| --- | --- |
| Key ID = first 16 bytes of SHA-256(DER SPKI), recomputed independently in Python | ✅ matches |
| RSA modulus 3072 bits, e = 65537; Private Key matches Public Key | ✅ |
| Encrypting the same file twice → different EncSessionKey, completely different content | ✅ |
| Each chunk has its own IV (checked on every sample archive) | ✅ |
| Only the Public Key is needed to encrypt (keystore with only the Public Key) | ✅ |
| MAC checked before decryption, constant-time comparison | ✅ by code review (`CngAesCbcHmac.cpp:130-142`, `Bytes.cpp:17`) |

Overall security is about 128 bits, limited by RSA-3072. AES-256 and HMAC-SHA256 are both stronger.

### 3.2. Integrity: modified files and wrong keys (`TAMPER`, `FUZZ`)

The modification offsets were computed from the real layout of the `random.bin` archive (4 chunks). Every case was rejected, and the target folder was **completely empty** afterwards (no files, no staging folder left).

| Kind of modification | Examples | Exit code |
| --- | --- | :---: |
| Header structure | Signature, version, HeaderSize, unknown algorithm ID, ArchiveType, ChunkSize, EncSessionKeyLen | 2 |
| Header content (MAC-protected) | OriginalSize, EntryCount | 4 |
| Key | Changed Key ID → 3; modified EncSessionKey → 4 | 3 / 4 |
| Chunk | IV, first/middle ciphertext, MAC of chunk 0, MAC of last chunk, ciphertext of chunk 1 | 4 |
| Chunk order | Dropped last chunk, dropped middle chunk, swapped chunks 0 ↔ 1, duplicated chunk 0, extra copy of last chunk | 4 |
| Length | Cut 1 / 100 bytes → 2; 1 byte appended → 4; Header only, empty file, text file → 2 | 2 / 4 |
| Wrong key | Keystore with only the Public Key, a different key pair → 3; swapped Private Key → 2 (`Private key in key store does not match key ID`) | 2 / 3 |

**Fuzzing:** 60 random mutations per build (bit flips, byte overwrites, cuts, insertions, deletions) on a small archive. Result: **240/240 cleanly rejected**. The exit-code distribution was identical on all 4 builds: `{2: 14, 3: 3, 4: 43}`. No crash, no hang; the slowest case took 0.04 s.

### 3.3. Malicious archives (`PATH`)

36/36 malicious archives were rejected and **no file was written outside the target folder**. The three valid control archives extracted correctly. One case was classed "behaviour-dependent" (see below) and was handled safely.

| Attack type | Cases |
| --- | --- |
| Path traversal | `root/../evil.txt`, `root/a/../../evil.txt`, `..`, `root/./evil.txt` |
| Absolute paths | `C:/evil.txt`, `/evil.txt`, `//server/share/evil.txt`, `root\..\evil.txt` |
| Special Windows names | `CON.txt`, `nul`, `COM1`, `evil.` (trailing dot), `evil ` (trailing space), `a.txt:evil` (ADS), `a?.txt`, control characters, invalid UTF-8 |
| Tree structure | Leaving the root folder, duplicate names, names differing only in case (`A.txt` and `a.txt`), a file later used as a folder, a single-file archive containing a folder |
| Lying about sizes | Too many/too few/zero EntryCount, extra data after the last entry, wrong OriginalSize, DataSize = 10¹² bytes, EntryLen ≈ 4 GB, PathLen overflow |
| Unusual parameters | ChunkSize 1000 (not a multiple of 16) rejected; a valid ChunkSize 16 extracted correctly |

Two notable cases:

- **DataSize = 10¹² bytes** is rejected immediately because `DataSize` is capped by `OriginalSize` before writing (`Decryptor.cpp:446`). **EntryLen ≈ 4 GB** is rejected by `kMaxEntryLen`. No huge memory allocation happens.
- A child entry appearing before its parent folder (`root/sub/x.txt` before `root/sub`) is extracted safely, and the parent folder is created automatically. This is acceptable, but the specification does not say so explicitly.

### 3.4. Round-trip correctness (`RT`)

| Data set | Result |
| --- | --- |
| empty, hello, Unicode, random 3.5 MB, log 6 MB, 168-entry tree, mini, tree and random with `--compression none`, edge1/2/3 | ✅ 13/13 identical: content SHA-256, ReadOnly/Hidden/System/Archive attributes, mtime and birthtime to the ms, for **every** file and folder |
| atime | ✅ Matches the value stored in the archive (read before any content read) |
| Junction | ✅ Junctions are not followed: no infinite loop, the outside `secret.txt` is not archived (EntryCount = 3) |
| Path longer than 260 characters | ⚠️ Not supported: `Cannot open ...`, exit 3, clean failure, nothing left behind. See F-04 |

### 3.5. Specification conformance and compatibility (`FMT`, `XBUILD`)

| Check | Result |
| --- | --- |
| Header of 4 sample archives: version 2, HeaderSize 434, bytes 12..15, OriginalSize, KeyID, ChunkSize, EntryCount, EncSessionKeyLen 384 | ✅ matches §3 of the specification |
| Every non-final chunk is exactly 1 048 644 bytes (4 + 16 + 1 048 592 + 32); the final chunk ends exactly at EOF; the chunk count equals what `MiniWinrar` reports | ✅ |
| Exact sizes at chunk boundaries: 1 049 078 / 2 097 722 / 1 049 146 bytes | ✅ byte-exact against the formula |
| Python reads `MiniWinrar` archives (mini, hello, empty) | ✅ |
| `MiniWinrar` reads Python archives (DEFLATE chunk 4 KiB, store chunk 1 KiB, DEFLATE chunk 1 MiB), including attributes and times | ✅ |
| Cross decryption 4 × 4 builds (x64 ↔ x86, Debug ↔ Release) | ✅ 16/16 |

### 3.6. Performance (`BENCH`, x64 Release, median of 3 runs)

**Compression ratio and speed** (64 MB of data; smaller ratio is better):

| Data | Tool | Ratio | Compress MB/s | Decompress MB/s | Peak RAM enc / dec |
| --- | --- | ---: | ---: | ---: | ---: |
| Text log | **MiniWinrar** | **0.2429** | **47.3** | **387** | **8.1 / 7.8 MB** |
| Text log | ZIP (`tar.exe`, Deflate) | 0.2428 | 47.1 | — | — |
| Text log | zlib level 6 / level 9 | 0.2495 / 0.2362 | 74.2 / 45.7 | — | — |
| Text log | bzip2 -9 | 0.1696 | 19.1 | — | — |
| Text log | LZMA preset 6 | 0.1851 | 1.7 | — | — |
| Random | **MiniWinrar** | **1.0004** | **47.8** | **694** | **8.2 / 7.8 MB** |
| Random | **MiniWinrar `--compression none`** | **1.0001** | **514** | **700** | **7.8 / 7.8 MB** |
| 2000 small files (7.8 MB) | **MiniWinrar** | **0.2421** | **28.1** | **13.8** | **9.0 / 8.5 MB** |
| 2000 small files (7.8 MB) | ZIP (`tar.exe`) | 0.3377 | 24.5 | — | — |

The `MiniWinrar` "decompress MB/s" column includes decryption, MAC checks, writing files and setting metadata. The other tools were measured for compression only, and do not encrypt. 7-Zip was not installed, so the 7-Zip comparison was skipped; the script uses 7-Zip automatically when it finds it.

**Observations:**

- **Compression ratio equals ZIP/Deflate**, as expected from the chosen algorithm. On text it is about 30% behind bzip2 and 24% behind LZMA, but about 28× faster than LZMA.
- **With many small files `MiniWinrar` beats ZIP by 28%**: 0.24 vs 0.34. `MiniWinrar` compresses "solid", putting every file into one DEFLATE stream, so similar files share a dictionary.
- **Cryptography is not the bottleneck.** Store mode reaches 514 MB/s, so the ~47 MB/s with compression is entirely single-threaded DEFLATE. On random data the tool still runs DEFLATE and is 10× slower than store for no gain.
- **Extracting many small files is slow (13.8 MB/s).** Each file costs creating it, setting times and attributes, and moving it from staging. It is slower than compression.
- **Memory does not grow with file size:**

| Random input | Peak RAM encrypt | Peak RAM decrypt | Encrypt | Decrypt |
| ---: | ---: | ---: | ---: | ---: |
| 16 MB | 8.2 MB | 7.8 MB | 0.34 s | 0.03 s |
| 256 MB | 8.2 MB | 7.8 MB | 4.97 s | 0.27 s |

- **Fixed overhead:** a file of 0, 1 or 100 bytes becomes a 534-byte archive (434-byte Header + 1 chunk). For large files each MiB adds 68 bytes (0.0065%).

### 3.7. Error handling and file operations (`CLI`, `KEY`, `IO`)

| Check | Result |
| --- | --- |
| Unknown command, unknown option, missing argument, malformed Key ID, `--compression zip` | ✅ exit 1 with a message |
| Duplicate import → 5; importing a Private Key → 2; importing garbage → rejected; deleting a missing key → 3 | ✅ |
| `keys delete` without `--yes`, answer `n` → key kept; with `--yes` → deleted | ✅ |
| `--keystore` takes precedence over `MWR_KEYSTORE` | ✅ |
| Decrypting when the target exists, without `--overwrite` → exit 5, old file kept | ✅ |
| `--overwrite` on a ReadOnly file; on a folder with extra files → result equals the archive content | ✅ |
| `--out` to a folder that does not exist → created automatically, correct result | ✅ |
| Encrypting a missing file → 3; a file locked by another process → error; a missing target folder → error. None leaves a `.mwr` or `.tmp` behind | ✅ |
| `encrypt X --out X` | ❌ **F-01** |
| `encrypt` onto an existing `.mwr` file | ⚠️ F-02 |
| A user's own existing `<out>.tmp` file | ⚠️ F-05 |
| `--out` inside the folder being encrypted | ⚠️ F-06 |

## 4. Findings

| ID | Severity | Finding | Suggested fix |
| --- | :---: | --- | --- |
| **F-01** | 🔴 High | `MiniWinrar encrypt a.txt --out a.txt` reports success (exit 0) and **replaces the original with the archive**. If it was encrypted for someone else's Public Key, the user cannot get their data back. | In `EncryptToMwr`, compare the full path (or the File ID via `GetFileInformationByHandle`) of the output with the input; for folders, refuse an output inside the input tree. Return exit 1. |
| **F-02** | 🟠 Medium | `encrypt` overwrites an existing `.mwr` without asking, while `decrypt` requires `--overwrite`. The two commands are inconsistent, and an old archive is easily lost. | Add `--overwrite` to `encrypt`; return exit 5 by default, like `decrypt`. |
| **F-03** | 🟠 Medium | `private.pem` is **unencrypted** PKCS#8. Anyone who can read the keystore folder (a backup, a compromised machine, cloud sync) can decrypt every archive. The README states this limitation. | Protect the Private Key with DPAPI (`CryptProtectData`, tied to the Windows account), or use password-protected PKCS#8 (PBKDF2 + AES). |
| **F-04** | 🟡 Low | Paths longer than 260 characters are not supported (`Cannot open`, exit 3). Clean failure, no data loss. | Prefix absolute paths with `\\?\` in `Win32FileSystem`, or declare `longPathAware` in the manifest. |
| **F-05** | 🟡 Low | The temporary file has a fixed name, `<out>.tmp`. A user's existing file with that name is overwritten and then deleted. | Use a random temporary name (e.g. `<out>.<8 hex>.tmp`) created with `CREATE_NEW`. |
| **F-06** | 🟡 Low | `--out` inside the folder being encrypted: the first run is correct, but later runs pack the old archive in too, so the archive keeps growing. | Skip the output path while walking the tree, or refuse it like F-01. |
| F-07 | ℹ️ Design | No sender signature. Anyone with the Public Key can create a valid archive; the recipient knows the file was **not modified**, but not **who** created it. The unencrypted Header reveals the total size, the entry count and the recipient's Key ID. | If sender authentication is needed, add a signature (e.g. RSA-PSS or ECDSA) over the Header + last chunk MAC in a new FormatVersion. Document what the Header reveals. |
| F-08 | ℹ️ Performance | Single-threaded DEFLATE (~47 MB/s) is the bottleneck; incompressible data is still compressed; extracting many small files is slow. | Switch to store automatically when a chunk does not shrink (needs a format design); parallel block compression; batch metadata operations on extraction. |
| F-09 | ℹ️ Documentation | The specification does not say whether readers accept a child entry before its parent folder (currently: yes, and the parent is created). | State it in `FORMAT_SPEC.md` §5. |

## 5. Limits of this evaluation

- Run on **one machine** only. Speed figures are relative; each is the median of 3 runs.
- 7-Zip was not installed, so there is no comparison with 7z/AES. The baselines are Python's zlib, bzip2, LZMA and the ZIP of `tar.exe`, and these **do not encrypt**.
- Fuzzing was random mutation (60 cases per build), not coverage-guided like libFuzzer. It complements the deliberate modifications, it does not replace them.
- The crypto library (Windows CNG) was treated as a black box. The constant-time comparison and the "check MAC before decrypting" order were confirmed by **code review**, not by timing analysis.
- Not tested: disk full mid-way, no write permission (ACL), a file modified during encryption, power loss.
- `ctime` (ChangeTime) is managed by Windows and cannot be restored; the tool only stores and shows it.

## 6. How to re-run

> No longer applicable: `tools/test_mwr.py` and `tools/mwrref.py` have been removed from the project. The section below is kept for history.

```powershell
# Build the 4 configurations (see README), then:
python tools/test_mwr.py                    # every build found, fuzz 60, benchmark 64 MB × 3
python tools/test_mwr.py --quick            # fuzz 20, benchmark 16 MB × 1
python tools/test_mwr.py --build x64-Release=x64\Release\MiniWinrar.exe --no-bench --fuzz 500
```

The results were in `verify/auto/results.md` (a detailed table of every check, with `MiniWinrar`'s real error message for every TAMPER/PATH case) and `verify/auto/results.json`. The script's exit code was 0 when there was no FAIL. After fixing F-01, re-running would show the `IO out-equals-input` check turn to PASS.

> `verify/auto/` contains test Private Keys. It is in `.gitignore`; delete it when no longer needed.
