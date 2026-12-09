# MiniWinrar — Nhật ký xác minh thủ công (FormatVersion 2)

- **Ngày chạy:** 2026-12-02
- **Phương pháp:** chạy CLI thủ công trong PowerShell, không dùng chương trình kiểm thử (CNS-06).
- **Môi trường cách ly:** `MWDEC_KEYSTORE=verify\keystore`, `MWENC_PUBKEYS=verify\pubkeys`. Thư mục `verify\` nằm trong `.gitignore`.
- **Lưu ý:** Key ID và hash dưới đây là giá trị của lần chạy này. Chạy lại sẽ ra Key ID khác vì key được sinh ngẫu nhiên.
- Mọi bước giải mã đều chạy trên **cả 3 bản `mwdec`**: `net8.0`, `net48`, `net462`.
- **Ghi chú (2026-12-05):** mục 1–13 là nhật ký của thời còn hai công cụ `mwenc` (C++) và `mwdec` (C#). Từ mục 14, dự án chỉ còn một chương trình C++ `mwr`; xem [mục 14](#14-gộp-thành-một-chương-trình-c-mwr-bỏ-mwdec-c-2026-12-05).

## 1. Môi trường và build (CHK-02, CHK-06, CHK-10)

| Thành phần | Phiên bản |
| --- | --- |
| Visual Studio | Professional 2022 17.14.37328.6, MSVC 14.44.35207 (toolset v143) |
| Windows SDK | 10.0.26100.0 |
| .NET | SDK 9.0.315; runtime .NET 8.0.28 và .NET Framework 4.8.1; targeting pack .NET Framework 4.6.2 / 4.8 |
| mbedTLS | 3.5.2 (`external\mbedtls-3.5.2`, có sẵn file sinh tự động) |
| zlib | 1.3.1 (`external\zlib-1.3.1`) |

- Project `mbedcrypto` gồm 79 file `.c`, khớp chính xác danh sách `src_crypto` trong `library/CMakeLists.txt` của mbedTLS.
- `mwdec.csproj` khai báo `TargetFrameworks = net8.0;net48;net462`, `LangVersion = 7.3`, không có PackageReference.

```text
> msbuild MiniWinrar.sln /t:Rebuild /restore /p:Configuration=Release /p:Platform=x64 /m
Build succeeded.    0 Warning(s)    0 Error(s)
-> x64\Release\mwenc.exe
-> mwdec\bin\Release\{net8.0, net48, net462}\mwdec.exe

> mwenc version
mbedTLS 3.5.2
zlib    1.3.1
```

## 2. Quản lý key trên nhiều runtime (CHK-07, CHK-08, CHK-09)

```text
> mwdec(net462) keygen --name fx462      (RSACng + bộ mã hóa PKCS#8/SPKI tự viết)
Generated RSA-3072 key pair. Key ID: b5b876b35c8ad70f10538109c0aca88c
> mwdec(net8.0) keygen --name net8
Generated RSA-3072 key pair. Key ID: 636c19d0fec42d98b1cf45b8a40d99b1
> mwdec(net48) keys list                 (đọc được key do cả 2 runtime sinh)
636c19d0fec42d98b1cf45b8a40d99b1  RSA-3072   2026-12-01 17:30:13Z  net8
b5b876b35c8ad70f10538109c0aca88c  RSA-3072   2026-12-01 17:30:13Z  fx462
> mwdec keys export <id> --out verify\pub      -> verify\pub\<id>.pub.pem (chỉ có "BEGIN PUBLIC KEY")
```

## 3. CP-02 — Key ID tương thích C# ↔ C++ (CHK-11) — **Passed**

```text
> mwenc import-key verify\pub\636c19d0fec42d98b1cf45b8a40d99b1.pub.pem
Public key imported. Key ID: 636c19d0fec42d98b1cf45b8a40d99b1
> mwenc import-key verify\pub\b5b876b35c8ad70f10538109c0aca88c.pub.pem
Public key imported. Key ID: b5b876b35c8ad70f10538109c0aca88c
> mwenc import-key <private.pem>   -> Error: File contains a private key ... (exit=2)      (FR-05)
```

mbedTLS tính lại Key ID từ PEM do C# (cả .NET Framework lẫn .NET 8) ghi ra, và kết quả trùng khớp. Điều này cho thấy DER của SPKI là canonical ở cả hai phía.

## 4. CP-05 — Round-trip file và folder trên 3 runtime (CHK-14, CHK-16, CHK-21, CHK-22, CHK-25) — **Passed**

| Đầu vào | Nội dung | Gốc (byte) | `.mwr` (byte) | Chunk |
| --- | --- | --- | --- | --- |
| `Dự án mẫu\` (folder) | 6 file, 5 thư mục (gồm thư mục rỗng, thư mục tên Unicode lồng nhau, file Hidden, file ReadOnly, file 2,6 MB) | 2 600 089 | 2 601 982 | 3 |
| `big.bin` | ngẫu nhiên, không nén được | 3 500 000 | 3 501 842 | 4 |
| `empty.txt` | rỗng | 0 | 534 | 1 |
| `hello.txt` | text | 47 | 582 | 1 |
| `tài liệu lớn.txt` | text lặp, nén tốt | 2 700 000 | 8 486 | 1 |

Với mỗi đầu vào, tôi so sánh "snapshot" của bản gốc và bản khôi phục. Snapshot gồm, cho **mọi** file và thư mục: đường dẫn tương đối, SHA-256, thuộc tính (ReadOnly/Hidden/System/Archive), mtime (ms), creation time (ms).

| Runtime | Dự án mẫu | big.bin | empty.txt | hello.txt | tài liệu lớn.txt |
| --- | --- | --- | --- | --- | --- |
| net8.0 | identical | identical | identical | identical | identical |
| net48 | identical | identical | identical | identical | identical |
| net462 | identical | identical | identical | identical | identical |

Kết quả: 15/15 giống hệt. Folder được mã hóa bằng key sinh trên .NET 8; các file đơn được mã hóa bằng key sinh trên .NET Framework 4.6.2.

## 5. CP-04 — Cấu trúc nhị phân khớp đặc tả (CHK-17, CHK-18) — **Passed**

`mwdec info "Dự án mẫu.mwr"`:

```text
[Header]
  Signature     : MINIWRAR
  Version       : 2
  HeaderSize    : 434
  SymAlgo       : 2 (AES-256-CBC + HMAC-SHA256)
  KeyWrapAlgo   : 1 (RSA-OAEP-SHA256)
  Compression   : 2 (raw DEFLATE)
  ArchiveType   : 2 (folder)
  File Size     : 2600089 bytes (total of all files)
  Key ID        : 636c19d0fec42d98b1cf45b8a40d99b1
  ChunkSize     : 1048576
  EntryCount    : 11
  EncSessionKey : 384 bytes
[Entries]
  <DIR>            0  2026-12-01T17:30:05.401Z  Dự án mẫu
  <DIR>            0  2020-01-02T03:04:05.678Z  Dự án mẫu/docs
  <DIR>            0  2026-12-01T17:30:05.377Z  Dự án mẫu/docs/báo cáo
                  21  2026-12-01T17:30:05.378Z  Dự án mẫu/docs/báo cáo/Q4.txt
             2600000  2026-12-01T17:30:05.397Z  Dự án mẫu/docs/data.bin
  <DIR>            0  2021-06-07T08:09:10.111Z  Dự án mẫu/empty folder
                   8  2026-12-01T17:30:05.398Z  Dự án mẫu/hidden.txt
                  24  2026-12-01T17:30:05.376Z  Dự án mẫu/README.md
                  10  2026-12-01T17:30:05.402Z  Dự án mẫu/readonly.txt
  <DIR>            0  2026-12-01T17:30:05.377Z  Dự án mẫu/src
                  26  2026-12-01T17:30:05.377Z  Dự án mẫu/src/main.cpp
```

Các chunk bắt đầu tại offset 434, 1049078, 2097722 (= 434 + 4 + 16 + 1048592 + 32), đúng với bố cục chunk trong đặc tả.

## 6. CP-03 và CP-07 — Metadata và thời gian (CHK-12, CHK-13, CHK-23) — **Passed**

`mwdec(net48) info hello.txt.mwr`:

```text
  - File Path   : hello.txt
    File Type   : 1 (File)
    Extension   : .txt
    Size        : 47 bytes
    Attributes  : 0x00000020
    atime       : 1796145357778 (2026-12-01T17:15:57.778Z)
    ctime       : 1796145332104 (2026-12-01T17:15:32.104Z)
    mtime       : 1796145332104 (2026-12-01T17:15:32.104Z)
    birthtime   : 1796145332103 (2026-12-01T17:15:32.103Z)
```

Giải mã bằng net462 ra một thư mục mới và đọc thời gian ngay, không đọc nội dung: `atime=1796145357778 mtime=1796145332104 birth=1796145332103`. Cả 3 giá trị trùng metadata đến từng ms.

Thời gian của thư mục cũng được khôi phục: `docs` có mtime 2020-01-02T03:04:05.678Z và `empty folder` có mtime 2021-06-07T08:09:10.111Z, cả hai khớp snapshot ở §4. `ctime` được lưu và hiển thị, nhưng không khôi phục được (RSK-03).

## 7. CP-08 — Session Key riêng cho mỗi file (CHK-15) — **Passed**

- Mỗi lần mã hóa, `mwenc` sinh Session Key 64 byte và IV cho từng chunk bằng CTR_DRBG.
- Đã xác minh ở v1 (`a1.mwr` / `a2.mwr` có hash và EncSessionKey khác nhau). Code sinh khóa (`Rng::Fill` + `WrapSessionKey`) không đổi ở v2.
- Ở v2, hai file `.mwr` của cùng một input cũng khác nhau ở IV của mọi chunk.

## 8. CP-06 — Từ chối dữ liệu sai trên 3 runtime (CHK-19, CHK-20, CHK-21, CHK-26) — **Passed**

Nguồn: `Dự án mẫu.mwr` (3 chunk). Cột `out` là số mục trong thư mục đích sau khi chạy (0 nghĩa là không có file ra và không còn thư mục staging).

| Trường hợp | net8.0 | net48 | net462 | Thông báo |
| --- | --- | --- | --- | --- |
| Sửa byte 0 (Signature) | exit=2 out=0 | exit=2 out=0 | exit=2 out=0 | `Invalid signature - not a MiniWinrar (.mwr) file` |
| Lật 1 bit ciphertext chunk 0 | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Chunk 0: authentication failed (HMAC mismatch) ...` |
| Lật 1 bit IV chunk 1 | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Chunk 1: authentication failed ...` |
| Lật 1 bit MAC chunk cuối | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Chunk 2: authentication failed ...` |
| Bỏ nguyên chunk cuối | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Chunk 1: authentication failed ...` (nhờ cờ isFinal trong MAC) |
| Sửa 1 byte EncSessionKey | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Cannot recover the session key ...` |
| Sửa OriginalSize trong Header | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Chunk 0: authentication failed ...` (Header nằm trong MAC) |
| Đổi chỗ chunk 0 và chunk 1 | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Chunk 0: authentication failed ...` |
| Cắt 5000 byte cuối | exit=2 out=0 | exit=2 out=0 | exit=2 out=0 | `File is truncated inside a chunk` |
| Keystore không có key | exit=3 out=0 | exit=3 out=0 | exit=3 out=0 | `No private key for key ID 636c19d0… in keystore …` |
| Private Key khác nhưng đặt dưới đúng Key ID | exit=4 out=0 | exit=4 out=0 | exit=4 out=0 | `Private key in keystore does not match key ID …` |

Kết quả: 33/33 trường hợp bị từ chối.

**Chưa kiểm tra bằng file thực tế:** chống path traversal (entry chứa `..`, tên thiết bị…). `mwenc` không bao giờ tạo ra entry như vậy và không có công cụ nào để dựng file độc hại, nên phần này mới chỉ được kiểm qua code review (`ArchiveExtractor.SplitArchivePath` / `ValidateEntry`).

## 9. CLI, ghi đè, liên kết (CHK-18, CHK-24)

| Trường hợp | Kết quả |
| --- | --- |
| `mwdec frobnicate` | exit=1 |
| `mwdec decrypt` (thiếu file) | exit=1 |
| `mwdec decrypt x.mwr --bogus` | exit=1 |
| `mwdec decrypt nope.mwr` | exit=5 `Cannot open input file ...` |
| `mwenc encrypt nope --key ...` | exit=2 |
| Giải mã khi đích đã tồn tại, không có `--overwrite` | exit=5 `Output already exists: ... (use --overwrite)`; không còn staging |
| Giải mã với `--overwrite` khi đích có file ReadOnly | exit=0 trên cả 3 runtime; file ReadOnly được khôi phục đúng; không còn staging (sau khi sửa ISS-02) |
| `mwenc encrypt` folder chứa junction `link-to-samples` | `Entries : 1 file(s), 2 folder(s)` và `Skipped (link/reparse point): withlink/link-to-samples`; không đi theo liên kết |
| `mwdec info` khi không có key | exit=0; hiển thị Header và `[Entries] unavailable: No private key ...` |

## 10. CP-09 — Build lại từ thư mục sạch theo README (CHK-27) — **Passed**

- Copy dự án sang `D:\mwr-cleanbuild\MiniWinrar`, bỏ `x64`, `bin`, `obj`, `verify`.
- Chạy `msbuild MiniWinrar.sln /restore /p:Configuration=Release /p:Platform=x64 /m` → `0 Warning(s) 0 Error(s)`.
- Chạy `mwdec(net462) keygen` → `keys export` → `mwenc import-key` → `mwenc encrypt .\docs` (folder) → `mwdec(net462) decrypt` → so hash từng file: `MATCH = True`.
- Đã xóa thư mục thử sau khi xong.

## 11. Tổng kết Checkpoint

| CP | Nội dung | Kết quả |
| --- | --- | --- |
| CP-01 | Đặc tả đủ trường đề bài | Passed (`docs/vi/FORMAT_SPEC.md` §3, §5) |
| CP-02 | Key ID C# (.NET 8 + .NET Framework) = C++ | Passed |
| CP-03 | Thời gian metadata đúng Unix ms | Passed |
| CP-04 | Header và chunk khớp đặc tả | Passed |
| CP-05 | Round-trip 15/15 (5 đầu vào × 3 runtime) | Passed |
| CP-06 | Từ chối dữ liệu sai 33/33 | Passed |
| CP-07 | Khôi phục metadata file + thư mục + thuộc tính | Passed |
| CP-08 | Session Key riêng | Passed |
| CP-09 | README tái lập được | Passed |

## 12. Hỗ trợ Windows x86 (2026-12-02)

- Solution có thêm cấu hình `Debug|x86` và `Release|x86`: `zlib`, `mbedcrypto`, `mwenc` build theo `Win32`; `mwdec` build theo platform `x86` (apphost 32-bit cho net8.0).
- Build `Release|x86` và `Release|x64`: mỗi platform `0 Warning(s) 0 Error(s)`.
- Kiểm tra PE header: `Win32\Release\mwenc.exe` và `mwdec\bin\x86\Release\{net8.0,net48,net462}\mwdec.exe` đều là x86 (PE32); `x64\Release\mwenc.exe` là x64 (PE32+).
- Key sinh trên .NET 8 x86 (`f67931de…`) được `mwenc` x86 và x64 import với Key ID trùng khớp.
- Round-trip chéo kiến trúc (5 đầu vào, so bằng `compare_snapshots`: nội dung, thuộc tính, mtime, birthtime):

| Mã hóa bằng | net8.0-x86 | net48-x86 | net462-x86 | net8.0-x64 |
| --- | --- | --- | --- | --- |
| `mwenc` x86 | 5/5 | 5/5 | 5/5 | 5/5 |
| `mwenc` x64 | 5/5 | 5/5 | 5/5 | 5/5 |

- File hỏng (10 trường hợp, tạo bằng `make_tampered_copies`) × 3 bản `mwdec` x86: 30/30 bị từ chối (exit 2 hoặc 4), `out=0`.
- `mwenc` x86: thiếu input → exit 2; lệnh sai → exit 1.

## 13. `mwenc` chuyển sang Windows CNG, không dùng exception (2026-12-02)

- Mã hóa phía C++ chuyển từ mbedTLS 3.5.2 sang Windows CNG (`bcrypt.dll`, `crypt32.dll`); project `mbedcrypto` và `external/mbedtls-3.5.2` bị gỡ khỏi Solution. zlib được giữ lại.
- Code C++ không còn `throw`: mọi hàm trả về `Status` hoặc `Result<T>` (`[[nodiscard]]`); handle Windows/CNG được bọc RAII.
- Build `Release|x64` và `Release|x86`: mỗi platform `0 Warning(s) 0 Error(s)` (`/W4`).
- Kích thước `mwenc.exe`: x64 464 KB → **162 KB**, x86 384 KB → **135 KB**. Chỉ còn phụ thuộc `bcrypt.dll`, `CRYPT32.dll`, `KERNEL32.dll` và runtime C++ (`dumpbin /dependents`).
- Key ID tính qua CNG/CryptoAPI trùng với `mwdec` cho key sinh trên .NET 8 (`dcc98fef…`) và trên .NET Framework 4.6.2 (`7a2fa6df…`), ở cả `mwenc` x64 lẫn x86. Import `private.pem` bị từ chối (exit 2).
- Round-trip (5 đầu vào, so bằng `compare_snapshots`): `mwenc` CNG x64 và x86, giải mã bằng `mwdec` net8.0-x64, net8.0-x86, net48, net462 → **40/40 giống hệt**.
- File hỏng do `mwenc` CNG x86 tạo (12 trường hợp) × `mwdec` net8.0-x64 và net462: tất cả bị từ chối, `out=0`.
- Đường lỗi: thiếu input (exit 2, Win32 error 2), Key ID không có trong kho, Key ID sai định dạng, ổ đĩa gốc `C:\`, thiếu `--key` (exit 1), lệnh sai; không để lại file `.tmp`.

## 14. Gộp thành một chương trình C++ `mwr`, bỏ `mwdec` (C#) (2026-12-05)

**Thay đổi:** bỏ `mwdec` (C#). Quản lý key, mã hóa và giải mã nằm chung trong `mwr.exe` (C++20). Bỏ các tiện ích kiểu GSL (`Span`, `Expects`, `Finally`, `CheckedNarrow`), thay bằng `std::span` và các lớp RAII riêng. Session Key vẫn được mã hóa bằng RSA-OAEP và lưu trong Header (`EncSessionKey`). FormatVersion 2 giữ nguyên.

**Build:** `msbuild MiniWinrar.sln /p:Configuration={Release,Debug} /p:Platform={x64,x86} /m`, ở mức `/W4`: **0 warning, 0 error** cho cả 4 cấu hình.

**Môi trường:** thư mục `verify\v3\` (nằm trong `.gitignore`), keystore truyền bằng `--keystore`, không động tới `%APPDATA%`.

| Hạng mục | Cách làm | Kết quả |
| --- | --- | --- |
| Keystore cũ do `mwdec` (C#) tạo | `mwr keys list --keystore verify\keystore`: Key ID tính lại từ `public.pem` khớp tên thư mục; khi giải mã, `private.pem` (PKCS#8 do .NET ghi) được nạp, và Key ID suy ra từ Private Key cũng khớp | ✅ 2/2 key |
| File `.mwr` cũ do `mwenc` tạo | `mwr decrypt verify\out\*.mwr` rồi `cmp` / `diff -r` với `samples\` | ✅ 6/6 archive, nội dung giống hệt |
| Key mới | `mwr keygen` → `keys export` → `keys import` vào keystore thứ hai chỉ có Public Key; `private.pem` mở đầu bằng `-----BEGIN PRIVATE KEY-----` | ✅ cùng Key ID ở hai keystore |
| Round-trip | Mã hóa bằng keystore chỉ có Public Key, giải mã bằng keystore có cặp key; file rỗng, file 1 dòng, file lớn, tên Unicode, thư mục lồng nhau (có file ReadOnly/Hidden, thư mục rỗng) | ✅ nội dung giống hệt |
| Thời gian, thuộc tính | So mtime, birthtime với bản gốc (độ chính xác ms, vì định dạng lưu ms); so atime với giá trị lưu trong archive (`mwr info --verbose`), đọc bằng `GetFileAttributesEx` trên bản giải nén mới, chưa bị đọc lần nào | ✅ 0 khác biệt trên 11 entry; ReadOnly/Hidden/Archive khớp |
| Keystore chỉ có Public Key thì không giải mã được | `mwr decrypt … --keystore ks-pubonly` | ✅ exit 3, "No private key for key ID …" |
| `keys delete`, `keys import` sai loại file | Không có `--yes` + stdin rỗng thì hủy; có `--yes` thì xóa; import file text / private.pem bị từ chối | ✅ |

**File bị sửa** (từ `big.bin.mwr`, 4 chunk): lật 1 bit ở từng vị trí, cắt bớt, thêm byte, bỏ nguyên chunk cuối.

| Trường hợp | Exit | Thông báo |
| --- | :---: | --- |
| Signature | 2 | Invalid signature - not a MiniWinrar (.mwr) file |
| FormatVersion | 2 | Unsupported format version 3 |
| OriginalSize (Header) | 4 | Chunk 0 failed authentication … |
| Key ID | 3 | No private key for key ID 1faeef6d… |
| EncSessionKey | 4 | Cannot recover the session key - wrong private key or modified header |
| IV / ciphertext chunk 0 | 4 | Chunk 0 failed authentication … |
| MAC chunk cuối | 4 | Chunk 3 failed authentication … |
| Cắt 100 byte cuối | 2 | File is truncated inside a chunk |
| Thêm 1 byte | 4 | Chunk 3 failed authentication … (chunk 3 không còn là chunk cuối) |
| Bỏ nguyên chunk cuối | 4 | Chunk 2 failed authentication … (cờ isFinal trong MAC) |
| Key pair khác | 3 | No private key for key ID … |

Không trường hợp nào để lại file hay thư mục staging trong thư mục đích.

**Archive độc hại:** dùng một công cụ tạm (không thuộc repo) để tạo archive mã hóa **đúng** bằng Public Key thật, nhưng có đường dẫn entry độc hại. Như vậy chỉ phần kiểm tra đường dẫn của `mwr` mới chặn được.

| Đường dẫn entry | Exit | Thông báo |
| --- | :---: | --- |
| `root/ok.txt` (đối chứng) | 0 | Giải nén đúng |
| `root/../evil.txt`, `..` | 2 | Unsafe entry path |
| `C:/evil.txt`, `/evil.txt`, `root\..\evil.txt` | 2 | Unsafe entry path |
| `root/CON.txt`, `root/evil.`, `root/a.txt:stream`, `root//x` | 2 | Unsafe entry path |
| `other/evil.txt` | 2 | Entry outside the archive root folder |
| Archive một file nhưng entry là thư mục; archive thư mục nhưng entry đầu là file | 2 | Single-file archive contains an unexpected entry / First entry … must be its root folder |

Không có file nào được ghi ra ngoài (`evil.txt` không xuất hiện ở đâu cả).

**Lỗi tìm ra khi chạy và đã sửa:** trường hợp đối chứng ban đầu báo "Compressed data is truncated". Nguyên nhân: lần đọc cuối lấp đầy vừa khít buffer output, zlib còn giữ dấu kết thúc stream ở bên trong, trong khi phía input đã hết, và `PlainReader` báo lỗi mà không gọi `inflate` thêm lần nữa. Đã sửa: khi hết input vẫn gọi `inflate` một lần, rồi mới kết luận dữ liệu bị cắt.

**Ma trận sau khi sửa** (chạy lại toàn bộ trên cả 4 bản build; mỗi bản 52 kiểm tra: 6 archive cũ + 5 so sánh, 5 mã hóa + 5 giải mã + 5 so sánh, 11 file bị sửa, 13 archive đường dẫn, 2 kiểm tra không để lại file):

```text
x64/Release: pass=52 fail=0
x64/Debug: pass=52 fail=0
Win32/Release: pass=52 fail=0
Win32/Debug: pass=52 fail=0
```

## 15. Kiến trúc lắp ráp "lego" (2026-12-05)

Thay đổi: code `mwr/` chia thành `core/` (interface + pipeline, chỉ C++ chuẩn), `platform/windows/`, `bricks/` (`win32fs`, `cng`, `zlib`, `store`, `folderkeystore`) và `app/main.cpp` (nơi lắp ráp). Không còn `assert`/`abort`; code format bằng `.clang-format` (một lệnh một dòng, Allman). Định dạng `.mwr` không đổi.

**Build** — 4 cấu hình (x64/x86 × Release/Debug), `/W4`: 0 warning, 0 error.

**Ma trận xác minh** — các bộ dữ liệu như §14 (file `.mwr` cũ + keystore cũ, 5 mẫu mới, 11 file bị sửa, 12 archive độc hại), thêm 5 lần giải mã chéo các file do bản x64 Release tạo:

```text
x64/Release: pass=57 fail=0
x64/Debug: pass=57 fail=0
Win32/Release: pass=57 fail=0
Win32/Debug: pass=57 fail=0
```

**Ranh giới module:**

```text
$ python tools/check_dependencies.py mwr
187 includes checked, 0 violation(s)
```

Trên một bản sao có cài 3 include sai (core → windows.h, brick → brick khác, brick → zlib.h không được phép): công cụ báo đúng 3 vi phạm, exit 1.

`core/*.cpp` + `bricks/store` + `bricks/folderkeystore` biên dịch bằng `cl /std:c++20 /W4` với `INCLUDE` chỉ gồm MSVC + UCRT (không có `um\`, `shared\` của Windows SDK, không zlib): exit 0.

**Kiểm tra riêng cho thiết kế mới (x64 Release):**

| Kiểm tra | Kết quả |
| --- | --- |
| `mwr version` | Liệt kê 7 viên gạch: win32fs, cng random, folderkeystore, SymAlgo 2, KeyWrapAlgo 1, Compression 2 (zlib 1.3.1), Compression 0 |
| `--compression none` (thư mục mẫu, `big.bin`) | Header byte 12..15 = `[2, 1, 0, 2]`; giải mã giống hệt bản gốc; `big.bin`: 3 500 770 byte (deflate: 3 501 842) |
| `--compression zip` | `Error: Unknown compression: zip`, exit 1 |
| Sửa byte SymAlgo = 9 / KeyWrapAlgo = 9 / CompressionAlgo = 7 | `Unsupported SymAlgo 9` / `Unsupported KeyWrapAlgo 9` / `Unsupported CompressionAlgo 7`, đều exit 2, không ghi file nào |
| keygen (tên tiếng Việt) → list → export → import (kho khác) → import trùng → import Private Key → delete | Đúng; trùng: exit 5; Private Key: exit 2; `key.info` ghi `algorithm=RSA-3072` |
| Giải mã bằng kho chỉ có Public Key | `No private key for key ID ...`, exit 3 |
| Keystore cũ (do `mwdec` C# tạo) | `keys list` đọc được 2 key |
| `FormatIsoUtc` (C++20 chrono) so với .NET `DateTimeOffset` | 44/44 timestamp khớp |
| Metadata khôi phục (mtime, birthtime đến ms; ReadOnly/Hidden/System/Archive) | 11/11 entry khớp trên cả 4 bản build |
| Tên có emoji / CJK / ký tự ngoài BMP (`😀`, `中文`, `𝄞`) — bộ chuyển UTF-8 ↔ UTF-16 mới | Round-trip đúng trên x64 và x86 |
| Doxygen coverage (`check_doc_comments.py mwr`) | 299/299 khai báo (100%) |

## 16. Module lỗi `core/Error` và chuẩn C++14 (2026-12-05)

**Thay đổi:**

- Bỏ `Status` và `Result<T>`. Hàm có thể lỗi trả `ErrorCode`; kết quả ghi vào tham số out (`T& out`, hoặc `std::unique_ptr<T>& out` cho đối tượng tạo bởi factory).
- Module `core/Error.h/.cpp`:
  - `SetError(code)` ghi lời nhắn mặc định, `SetError(code, msg)` ghi lời nhắn riêng.
  - `LastErrorMessage()` trả lời nhắn đó; lưu theo `thread_local`.
- Lỗi của thư viện khác được dịch, API của chúng không đổi:
  - Win32 `GetLastError()` → `SetWin32Error`;
  - CNG `NTSTATUS` → `SetNtStatusError`;
  - zlib `Z_*` → `SetZlibError` (kèm `zError()`).
- Code dọn dẹp không gọi `SetError`, để không ghi đè lời nhắn của lỗi đang báo.
- Chuẩn ngôn ngữ C++20 → C++14 (`LanguageStandard = stdcpp14`):
  - `std::span` → `BasicByteView` tự viết;
  - `string_view` → `const std::string&`;
  - bỏ `[[nodiscard]]`, `if constexpr`, structured binding, nested namespace và `inline constexpr`;
  - lịch C++20 trong `Time.cpp` → thuật toán *civil from days*.
- PEM của private key truyền dưới dạng byte (`ByteView`), nên không có bản sao `std::string` không được xóa.

**Build 4 cấu hình (`/W4`, C++14):** x64/x86 × Release/Debug: 0 warning, 0 error.

**Ma trận kiểm tra (giống §15, đầu ra `verify/v3/cpp14/`):**

```text
x64/Release: pass=57 fail=0
x64/Debug: pass=57 fail=0
Win32/Release: pass=57 fail=0
Win32/Debug: pass=57 fail=0
```

**Lời nhắn lỗi và mã thoát (x64 Release):**

| Trường hợp | Kết quả |
| --- | --- |
| `sig.mwr` | `Invalid signature - not a MiniWinrar (.mwr) file`, exit 2 |
| `version.mwr` | `Unsupported format version 3`, exit 2 |
| `keyid.mwr` | `No private key for key ID 1faeef6d... in key store ...`, exit 3 |
| `enckey.mwr` | `Cannot recover the session key - wrong private key or modified header`, exit 4 |
| `chunk0-ct.mwr`, `last-mac.mwr`, … | `Chunk N failed authentication - ...`, exit 4 |
| Mã hóa file không tồn tại | `Cannot open '...nothere.txt' (Win32 error 2: The system cannot find the file specified.)`, exit 3 (lỗi Windows được dịch) |
| `keys export 123` | `Invalid key ID (expected 32 hex characters): 123`, exit 1 |
| `encrypt x --bogus` | `Unknown option: --bogus` + help, exit 1 |

**Ngày giờ (`FormatIsoUtc`, thuật toán mới) so với .NET `DateTime`:** 9/9 khớp, gồm 1970-01-01, 2000-02-29, 2024-02-29, 2100-03-01 (năm không nhuận), 9999-12-31T23:59:59.999Z. 8/8 timestamp của `mwr info --verbose` khớp với Python `datetime`.

**Công cụ kiểm tra:**

| Kiểm tra | Kết quả |
| --- | --- |
| `python tools/check_dependencies.py mwr` | 189 includes checked, 0 violation(s) |
| `check_doc_comments.py mwr` | 300/300 khai báo (100%) |
| `clang-format --dry-run` | 0 cảnh báo |
| grep `string_view`, `std::span`, `[[nodiscard]]`, `if constexpr`, `Status`, `Result<` trong `mwr/` | Không còn (trừ một câu chú thích nhắc tới `std::span`) |

## 17. Đề bài mới: một công cụ duy nhất; chạy lại toàn bộ Checkpoint trên `mwr` (2026-12-05)

Đề bài được cập nhật: nén, giải nén, mã hóa và giải mã trong cùng một công cụ C/C++; bỏ yêu cầu giải mã bằng C# (CHG-30). Mọi Checkpoint được chạy lại trên `mwr` (x64 Release trừ khi ghi khác).

| Checkpoint | Cách kiểm | Kết quả |
| --- | --- | --- |
| CP-01 | Đối chiếu từng dòng của đề bài mới với `docs/vi/FORMAT_SPEC.md` và `mwr info` | Signature, File Size, Key ID, EncSessionKey (Header); atime, ctime, mtime, File Path, File Type (Entry record, i64 ms) đều có |
| CP-02 | `keygen` ×2, `keys list`, `keys export`, `keys import` vào kho khác; tính SHA-256(DER) bằng Python | 2 ID khác nhau; SHA-256(SPKI)[0..16] = Key ID; ID sau import giống hệt; file export không chứa `PRIVATE` |
| CP-03 | Đặt thời gian file bằng `os.utime`, đọc `os.stat` trước khi mã hóa, so với `mwr info --verbose` | atime 1700000000123, mtime 1600000000456, birthtime khớp đúng ms |
| CP-04 | Đọc byte Header của file `.mwr` | `MINIWRAR`, version 2, HeaderSize 434, byte 12..15 = `[2, 1, 2, 1]`, EncSessionKeyLen 384, đúng Key ID và File Size |
| CP-05 | Ma trận 57 kiểm tra | x64/x86 × Release/Debug: `pass=57 fail=0` cả 4 bản |
| CP-06 | Nằm trong ma trận (11 file bị sửa/sai key, 13 archive đường dẫn); thêm giải mã bằng kho chỉ có Public Key | Bị từ chối đúng mã thoát, không để lại file; kho Public Key: exit 3 |
| CP-07 | So `os.stat` của file khôi phục với bản gốc (file 2 097 275 byte, 3 chunk) | atime, mtime, birthtime khớp đúng ms; nội dung giống hệt |
| CP-08 | Mã hóa cùng một file 2 lần | EncSessionKey khác nhau, hai file `.mwr` khác nhau |
| CP-09 | Copy sạch (file git theo dõi + file mới, `samples/`) → build Release x64 và x86 → mã hóa / giải mã thư mục mẫu | Build thành công (chỉ có cảnh báo MSB8029 vì bản copy nằm trong thư mục Temp); 6 file / 5 thư mục, `diff -r` giống hệt |

`python tools/check_dependencies.py`: 189 includes checked, 0 violation(s).

## 18. Test tự động `tools/test_mwr.py` và báo cáo đánh giá (2026-12-08)

**Thay đổi:** thêm `tools/test_mwr.py` (test end-to-end tự động, chỉ dùng thư viện chuẩn Python) và `tools/mwrref.py` (hiện thực tham chiếu định dạng `.mwr` viết độc lập từ đặc tả; AES-256 đã kiểm bằng test vector FIPS-197 C.3). Từ nay archive độc hại được tạo bằng `mwrref.py` trong repo, thay cho công cụ tạm ở §14.

**Build:** 4 cấu hình build lại từ commit `82f2c8c`, `/W4`: 0 warning, 0 error.

```text
> python tools/test_mwr.py
=== x64-Release / x64-Debug / Win32-Release / Win32-Debug: mỗi bản 173 PASS, 4 WARN, 1 FAIL
=== cross-build: 17 PASS
PASS 709  WARN 16  FAIL 4  SKIP 0  (150 s)
```

| Nhóm | Kết quả (mỗi bản build) |
| --- | --- |
| CLI, KEY | 26/26 |
| RT (13 bộ dữ liệu + atime + info) | 39/40; đường dẫn dài hơn 260 ký tự: WARN (`Cannot open`, exit 3, thất bại sạch) |
| FMT (header, chunk, kích thước chính xác, đọc/ghi chéo với `mwrref.py`) | 22/22 |
| TAMPER (31 kiểu sửa + 3 kiểu sai khóa) | 34/34, không để lại file |
| PATH (40 archive tạo bằng `mwrref.py`) | 41/41, không có file thoát ra ngoài |
| FUZZ (60 đột biến, seed 1772) | 60/60 bị từ chối; mã thoát `{2: 14, 3: 3, 4: 43}` giống nhau trên 4 bản build |
| IO | 10 PASS, 3 WARN, 1 FAIL |
| XBUILD (4 × 4) + cách ly `%APPDATA%` | 17/17 |

**Lỗi tìm ra (chưa sửa):**

- FAIL `out-equals-input`: `mwr encrypt precious.txt --out precious.txt` trả exit 0 và thay file gốc bằng archive.
- WARN: `encrypt` ghi đè `.mwr` đã có mà không cần `--overwrite`; file `<out>.tmp` của người dùng bị ghi đè; `--out` nằm trong thư mục nguồn thì lần sau gói luôn archive cũ.

Chi tiết, benchmark và đề xuất sửa: [EVALUATION_REPORT.md](EVALUATION_REPORT.md).

Chỉ có bản tiếng Việt · [Mục lục tài liệu](../README.md)

## 19. Bỏ birthtime và Attributes khỏi metadata: EntryVersion 2 (2026-12-08)

**Thay đổi:** theo yêu cầu của người dùng, Entry record không còn lưu `birthtime` (i64) và `Attributes` (u32).

- `kEntryVersion` = 2. Record dài `4 + 39 + P + E` byte, trước đây là `4 + 51 + P + E`.
- `FormatVersion` của Header giữ là 2, vì Header không đổi.
- Bên đọc vẫn chấp nhận EntryVersion 1 (`kEntryVersionLegacy`) và bỏ qua hai trường cũ.
- Khi giải nén, `SetTimes` chỉ đặt mtime và atime, nên thời gian tạo là lúc giải nén. Không còn khôi phục ReadOnly/Hidden/System/Archive.
- `mwr info --verbose` không in hai trường này nữa.
- Đặc tả: [FORMAT_SPEC.md §5](FORMAT_SPEC.md#5-entry-record).

**Build:** 4 cấu hình (x64/x86 × Release/Debug), `/W4`: 0 warning, 0 error.

**Test tự động** (`python tools/test_mwr.py --no-bench --fuzz 20`):

```text
| x64-Release   | 177 PASS | 4 WARN | 1 FAIL |
| x64-Debug     | 177 PASS | 4 WARN | 1 FAIL |
| Win32-Release | 177 PASS | 4 WARN | 1 FAIL |
| Win32-Debug   | 177 PASS | 4 WARN | 1 FAIL |
| cross-build   |  17 PASS |        |        |
PASS 725  WARN 16  FAIL 4  SKIP 0  (35 s)
```

WARN và FAIL trùng với §18; thay đổi này không gây ra lỗi mới.

Các kiểm tra mới, đạt trên cả 4 bản build:

| Kiểm tra | Kết quả |
| --- | --- |
| `ref-reads-mini/hello/empty`: Python reference đọc archive của `mwr`; mọi entry là EntryVersion 2, độ dài record khớp `39 + P + E` | PASS |
| `mwr-reads-python-legacy-entry-v1`: archive EntryVersion 1 (có birthtime = 2005, attributes = ReadOnly) do `mwrref.py` tạo | PASS: nội dung và mtime đúng; file **không** bị đặt ReadOnly |
| `attributes-not-restored`: `readonly.txt`, `hidden.txt`, `system.txt` sau khi giải nén | PASS: attributes = `0x20` (chỉ Archive) |
| `birthtime-not-restored`: thời gian tạo của `old.txt`, `README.md` và thư mục gốc | PASS: bằng thời điểm giải nén, không phải 2005 |
| `info-no-removed-fields`: `mwr info --verbose` | PASS: không còn dòng `birthtime` / `Attributes` |
| `size-edge1/2/3-store`: ranh giới chunk với record 56 byte | PASS: 1 049 078 / 2 097 722 / 1 049 146 byte |
| Round-trip 13 bộ dữ liệu (nội dung + mtime của mọi file và thư mục) + atime | PASS |

**File cũ thật** (EntryVersion 1, do `mwenc` tạo năm 2026-12-02, `verify\out\*.mwr`, keystore `verify\keystore`), giải mã bằng x64 Release mới:

```text
big.bin.mwr            exit=0
Dự án mẫu.mwr          exit=0
empty.txt.mwr          exit=0
hello.txt.mwr          exit=0
tài liệu lớn.txt.mwr   exit=0
withlink.mwr           exit=0
hello.txt / empty.txt / big.bin / tài liệu lớn.txt: SHA-256 = samples\  (True ×4)
Dự án mẫu: 10 / 10 mục, identical
```

## 20. Gỡ script test Python (2026-12-08)

Theo yêu cầu của người dùng, đã xóa `tools/test_mwr.py` và `tools/mwrref.py` (cùng `tools/__pycache__/`). §18 và §19 giữ nguyên làm bằng chứng của các lần chạy trước. `tools/check_dependencies.py` (kiểm quy tắc include) vẫn giữ.

README đã bỏ mục "Kiểm thử (test)". GLOSSARY §9 và EVALUATION_REPORT không còn trỏ tới hai script này như công cụ đang dùng.

## 21. Script test qua dòng lệnh `tools\test_mwr.bat` (2026-12-08)

**Thay đổi:** thêm `tools\test_mwr.bat`. Script chạy `mwr.exe` qua dòng lệnh, có 5 nhóm (`cli`, `keys`, `roundtrip`, `tamper`, `errors`). Tham số chỉnh được ở khối `SETTINGS` đầu file hoặc bằng tùy chọn `--exe`, `--work`, `--samples`, `--big`, `--comp`, `--groups`, `--stop`, `--keep`. Keystore riêng nằm trong thư mục làm việc (qua `MWR_KEYSTORE`). Hướng dẫn: README mục "Kiểm thử (test)".

**Kết quả:**

```text
> tools\test_mwr.bat                              (x64 Release)
 124 passed, 0 failed, 124 checks                 exit 0, ~8 s
> tools\test_mwr.bat --exe x64\Debug\mwr.exe
 124 passed, 0 failed, 124 checks                 exit 0
> tools\test_mwr.bat --exe Win32\Debug\mwr.exe --groups "roundtrip errors" --comp none --big 1 --keep --stop
 48 passed, 0 failed, 48 checks                   exit 0, thư mục làm việc được giữ
```

**Script có thật sự bắt lỗi không:** chạy với một `mwr` giả (file `.cmd` gọi `mwr.exe` thật nhưng luôn trả mã 0 cho `decrypt`):

```text
> tools\test_mwr.bat --exe fake_mwr.cmd --groups tamper
  [FAIL] flip-signature is rejected  -- expected exit 2, got 0
         mwr: Error: Invalid signature - not a MiniWinrar (.mwr) file
  ...
 12 passed, 11 failed, 23 checks                  exit 1
> ... --stop
 1 passed, 1 failed, 2 checks, stopped at the first failure   exit 1
```

Sai tham số trả exit 2 kèm thông báo: `--exe nothere.exe`, `--big abc`, `--frob 1`.

Hai lỗi của script phát hiện khi thử và đã sửa: (1) gọi `--exe` là file `.cmd` mà thiếu `call` thì không quay lại script; (2) `echo ... got 0>> log` bị cmd hiểu `0>>` là chuyển hướng handle 0, nên giờ đặt chuyển hướng trước `echo`.

## 22. Bỏ buffer lớn trên stack (2026-12-08)

**Thay đổi:**
- `core/FileSystem.cpp` `ReadAll`: mảng cục bộ `std::uint8_t buffer[16 * 1024]` được thay bằng `std::vector` cấp phát trên heap (`kReadAllBufferSize`).
- `bricks/zlib/DeflateCodec.cpp` `DeflateCompressor::Run`: mảng cục bộ 64 KiB được thay bằng thành viên `out_buffer_`, cấp phát một lần trên heap và dùng lại cho mọi lần gọi `deflate()`.
- Các mảng cục bộ còn lại đều không quá 32 byte.

**Kết quả:**
- Build 4 cấu hình ở `/W4`: 0 warning, 0 error.
- `clang-format --dry-run --Werror` đạt.
- `check_dependencies.py`: 193 include, 0 vi phạm.
- `tools\test_mwr.bat --big 20`: 124/124 trên cả x64 Release, x64 Debug, Win32 Release và Win32 Debug.

## 23. Bỏ namespace không tên (2026-12-08)

**Thay đổi:** theo yêu cầu của người dùng, bỏ `namespace { }` ở 15 file `.cpp` của `mwr`.
- Hàm, hàm template và biến không phải hằng dùng riêng trong một file được khai báo `static` (internal linkage), tổng cộng 63 chỗ.
- Hằng `const`/`constexpr` ở cấp namespace không đổi, vì chúng vốn đã có internal linkage.
- Class và struct dùng riêng trong một file chuyển ra namespace có tên bao ngoài. Trước khi chuyển đã kiểm rằng không có hai file nào định nghĩa trùng tên trong cùng namespace, và không trùng với tên khai báo trong header, để tránh vi phạm ODR.

**Kết quả:**
- Không còn `namespace` không tên trong `mwr/`.
- `clang-format --dry-run --Werror` đạt.
- `check_dependencies.py`: 193 include, 0 vi phạm.
- Build 4 cấu hình ở `/W4`: 0 warning, 0 error.
- `tools\test_mwr.bat`: 124/124 trên cả x64 Release, x64 Debug, Win32 Release và Win32 Debug.

## 24. Tách README và tài liệu song ngữ (2026-12-08)

**Thay đổi:**
- `README.md` viết lại bằng tiếng Anh. Chỉ còn các mục: Introduction, Features, Quick start, Build, Usage, Project layout, Verification, Limitations, Third-party licenses.
- Bản README tiếng Việt nằm ở `docs/vi/README.md`.
- Phần chuyển ra khỏi README:
  - Kiến trúc → `ARCHITECTURE.md`
  - Ví dụ `encrypt`, lỗi thường gặp, output của `info`, cấu trúc keystore → `USAGE.md`
  - Kiểm thử → `TESTING.md`
  - Bảo mật → `SECURITY.md`
  - Sơ đồ byte của định dạng → `FORMAT_SPEC.md` §2
  - Mỗi trang có trong cả `docs/en/` và `docs/vi/`.
- Tài liệu cũ chuyển vào `docs/vi/`. FORMAT_SPEC, DESIGN_RATIONALE, GLOSSARY, UML và EVALUATION_REPORT có thêm bản tiếng Anh trong `docs/en/`. THINKING và VERIFICATION_LOG chỉ có tiếng Việt.
- Mục lục song ngữ ở `docs/README.md`.
- Đường dẫn `docs/X.md` trong TASK_ANALYSIS, STEPS và các tài liệu được đổi thành `docs/vi/X.md`. Trong code (`FileFormat.h`) và `tools/test_mwr.bat`, đường dẫn trỏ tới `docs/en/FORMAT_SPEC.md`.
- Số liệu ở mục Xác minh của README được cập nhật theo lần chạy gần nhất (§23): 124/124 × 4 bản build, 193 include.

**Kiểm tra:**
- Script Python kiểm mọi link tương đối và anchor (`#...`) trong `README.md`, `STEPS.md`, `TASK_ANALYSIS.md` và `docs/**/*.md`: 0 lỗi.
- `validate_task_analysis.py`: All checks passed (v2.3, CHG-34).

## 25. Benchmark hiệu năng và sửa lỗi đổi tên thư mục tạm khi giải nén (2026-12-08/09)

**Thay đổi:**
- `tools\test_mwr.bat` có thêm nhóm `bench` (không chạy mặc định; `--bench`, `--bench-mb`, `--bench-runs`, `--bench-par`, `--bench-verify`, `--bench-data`). Mỗi bước đo là một block riêng: `:bench_setup`, `:bench_startup`, `:bench_encrypt`, `:bench_decrypt`, `:bench_compress`, `:bench_decompress`, `:bench_scalability`, `:bench_report`.
- Script mới `tools\bench_mwr.ps1`: sinh bộ dữ liệu, đo thời gian thực, CPU time và peak working set của từng tiến trình `mwr` (qua handle tiến trình), ghi báo cáo Markdown/CSV.
- Hướng dẫn dùng các script: `tools/README.md`. Mục Benchmark trong `README.md`; mục benchmark trong `docs/en/TESTING.md` và `docs/vi/TESTING.md`.
- `mwr/bricks/win32fs/Win32FileSystem.cpp`: `Move` và `MoveReplace` thử lại `MoveFileExW` tối đa 10 lần (chờ 50, 100, … 450 ms, tổng khoảng 2,7 giây) khi gặp `ERROR_ACCESS_DENIED`, `ERROR_SHARING_VIOLATION` hoặc `ERROR_LOCK_VIOLATION`. Các lỗi khác vẫn trả về ngay.

**Issue phát hiện khi chạy benchmark:** `decrypt` một cây lớn thỉnh thoảng thất bại ở bước cuối, khi đổi tên thư mục staging thành thư mục đích:

```text
[FAIL] decryption (decrypt, no compression)  -- mwr exited with 5 (process 1 of 1, run 1)
       mwr: Error: Cannot move '...\verify\bat\bench\restored\.mwr-extract-103800005bb7\data' to '...\verify\bat\bench\restored\data' (Win32 error 5: Access is denied.)
```

Lặp lại `decrypt` một cây 200 MB, 960 thư mục, 8 lần trên bản build cũ: lần thứ 4 lỗi đúng như trên, 7 lần còn lại thành công. Nguyên nhân có khả năng cao nhất: một tiến trình khác (quét antivirus, Windows Search) còn giữ handle tới file vừa ghi trong thư mục staging, nên Windows tạm thời không cho đổi tên thư mục. Nguyên nhân này là suy luận; chưa xác định được chính xác tiến trình nào giữ handle. Dữ liệu không hỏng: staging bị dọn đi, không để lại kết quả dở dang, đúng thiết kế.

**Issue thứ hai, trong script:** sau khi sửa file bằng `sed` trong Git Bash, `test_mwr.bat` bị chuyển sang xuống dòng LF. Khi đó cmd nhảy sai nhãn, `goto expect_ok` bị bỏ qua mà không báo lỗi, nên 3 dòng `[ ok ]` sau `:bench_ps` không được in và không được đếm. Đã chuyển lại CRLF và ghi chú trong `tools/README.md`.

**Kết quả sau khi sửa** (x64 Release, máy tính để bàn):
- Lặp lại `decrypt` 20 lần trên một nhánh 640 MB: `fails=0 of 20`. Đây là bằng chứng thống kê, không chứng minh lỗi đã hết hẳn; lỗi chỉ còn nếu handle bị giữ quá khoảng 2,7 giây.
- Build 4 cấu hình: 0 warning, 0 error. `clang-format --dry-run --Werror` trên file đã sửa: đạt. `check_dependencies.py`: `193 includes checked, 0 violation(s)`.
- `tools\test_mwr.bat` trên x64 Release, x64 Debug, Win32 Release, Win32 Debug: `124 passed, 0 failed, 124 checks` cho cả 4.
- `tools\test_mwr.bat --bench --bench-verify` (bộ dữ liệu 5 GB: 3198 file, trong đó 42 file rỗng; 960 thư mục, 47 thư mục không có file; sâu 8 cấp):

```text
  [ ok ] data set ready (5120 MB, 8 branches)
  [ ok ] enough free disk in the work folder
  [ ok ] startup time: median 16.7 ms, min 15.6 ms, max 19.0 ms over 20 runs, peak 5.1 MB
  [ ok ] encryption (encrypt --compression none): 5120.0 MB in 9.12 s = 561.5 MB/s, CPU 0.92 cores, peak 10.3 MB, archive 5120.8 MB
  [ ok ] decryption (decrypt, no compression): 5120.0 MB in 7.84 s = 653.3 MB/s, CPU 0.94 cores, peak 8.3 MB, archive 5120.8 MB
  [ ok ] decryption: restored data set = original (SHA-256 of every file)
  [ ok ] compression (encrypt --compression deflate): 5120.0 MB in 117.63 s = 43.5 MB/s, CPU 0.99 cores, peak 10.7 MB, archive 2548.8 MB
  [ ok ] decompression (decrypt, deflate): 5120.0 MB in 12.44 s = 411.6 MB/s, CPU 0.97 cores, peak 8.3 MB, archive 2548.8 MB
  [ ok ] decompression: restored data set = original (SHA-256 of every file)
  [ ok ] scalability, 1 process(es): 640.0 MB in 14.89 s = 43.0 MB/s, CPU 0.98 cores, peak 8.6 MB, archive 328.8 MB
  [ ok ] scalability, 2 process(es): 1280.0 MB in 15.61 s = 82.0 MB/s, CPU 1.95 cores, peak 8.7 MB, archive 662.1 MB (2 processes, peak sum 17.3 MB)
  [ ok ] scalability, 4 process(es): 2560.0 MB in 17.47 s = 146.6 MB/s, CPU 3.71 cores, peak 8.7 MB, archive 1298.6 MB (4 processes, peak sum 34.7 MB)
  [ ok ] scalability, 8 process(es): 5120.0 MB in 19.48 s = 262.8 MB/s, CPU 7.29 cores, peak 8.7 MB, archive 2548.8 MB (8 processes, peak sum 69.1 MB)
  [ ok ] benchmark report written to ...\verify\bat-bench.md
 14 passed, 0 failed, 14 checks
```

**Lưu ý về độ ổn định số liệu:** lần chạy đầu tiên trên cùng máy, ngay sau khi sinh dữ liệu và với exe cũ, đo được encryption 327.9 MB/s và compression 32.4 MB/s. Lần chạy ở trên đo được 561.5 MB/s và 43.5 MB/s. Chênh lệch đến từ file cache của Windows và tải nền của máy. Muốn so sánh thì dùng `--bench-runs 3`.

## 26. Tùy chọn `--no-mac`: AES-256-CBC không HMAC (SymAlgo 3) (2026-12-09)

**Yêu cầu:** người dùng chọn phương án "thêm tùy chọn `--no-mac`, mặc định vẫn AES-256-CBC + HMAC".

**Thay đổi:**
- Brick mới `mwr/bricks/cng/CngAesCbc.{h,cpp}`:
  - `CngAesCbcSuite`: `SymAlgo 3`, session key 32 byte, tag 0 byte.
  - `AesCbcKey`: phần AES-256-CBC + PKCS#7 dùng chung. `CngAesCbcHmac.cpp` chuyển sang dùng lớp này, nên code CBC không bị lặp; thông báo lỗi và thứ tự "kiểm MAC trước, giải mã sau" giữ nguyên.
- `core/` không đổi: `ChunkWriter`/`ChunkReader` vốn lấy kích thước IV và tag từ cipher suite, nên `tag_size() == 0` chạy được ngay.
- `app/main.cpp`:
  - Đăng ký thêm suite `SymAlgo 3`; thêm switch `--no-mac` cho `encrypt`.
  - `encrypt --no-mac` in cảnh báo ra stderr; `encrypt` in thêm dòng `Cipher`; `decrypt` archive SymAlgo 3 in `Warning : archive made with --no-mac ...`.
- Định dạng: không tăng FormatVersion. `SymAlgo 3` là giá trị mới của trường đã có; bản `mwr` cũ đọc file mới sẽ báo `Unsupported SymAlgo 3` (exit 2).
- `tools\test_mwr.bat` có thêm nhóm `nomac` (chạy mặc định, 26 kiểm tra).
- Tài liệu: README (en/vi), FORMAT_SPEC (en/vi), SECURITY (en/vi), USAGE (en/vi) ví dụ 8, TESTING (en/vi), `tools/README.md`, GLOSSARY (en/vi): thêm Malleability, cập nhật Session key và Padding oracle.

**Hư hỏng với archive `--no-mac`** (x64 Release, file text 2.940.000 byte, lật 1 bit hoặc cắt, rồi `decrypt`; output thật):

```text
none     flip-ciphertext   exit 0  CORRUPTED OUTPUT WRITTEN
none     flip-iv           exit 2  no output                 Malformed entry record
none     flip-last-byte    exit 2  no output                 Invalid padding in chunk 2
none     flip-session      exit 4  no output                 Cannot recover the session key - wrong private key or modified header
none     flip-file-size    exit 2  no output                 Total size (2940000) differs from header (2940001)
none     cut-last-byte     exit 2  no output                 File is truncated inside a chunk
none     cut-after-header  exit 2  no output                 File is truncated - final chunk is missing
deflate  flip-ciphertext   exit 2  no output                 File data is truncated
deflate  flip-iv           exit 2  no output                 Compressed data is truncated
deflate  flip-last-byte    exit 2  no output                 Invalid padding in chunk 0
deflate  flip-session      exit 4  no output                 Cannot recover the session key - wrong private key or modified header
deflate  flip-file-size    exit 2  no output                 Total size (2940000) differs from header (2940001)
deflate  cut-last-byte     exit 2  no output                 File is truncated inside a chunk
deflate  cut-after-header  exit 2  no output                 File is truncated - final chunk is missing
```

Dòng đầu là điểm yếu đúng như dự kiến khi không có MAC: lật 1 bit ciphertext ở chế độ `none` vẫn giải mã thành công và ghi ra dữ liệu sai. Với `deflate`, các ca thử đều bị từ chối, nhưng đó là do luồng nén tình cờ bị vỡ, không phải được bảo đảm.

**Kết quả:**
- Round-trip `samples` với `--no-mac`: so từng file theo đường dẫn tương đối và SHA-256 (kể cả file ẩn): `IDENTICAL`.
- Build cả solution ở 4 cấu hình: 0 warning, 0 error. `clang-format --dry-run --Werror` trên các file đã sửa: đạt. `check_dependencies.py`: `205 includes checked, 0 violation(s)`.
- `tools\test_mwr.bat` trên Bin\x64\Release, Bin\x64\Debug, Bin\Win32\Release, Bin\Win32\Debug: `150 passed, 0 failed, 150 checks` cho cả 4 (124 kiểm tra cũ, gồm nhóm `tamper` của SymAlgo 2 sau khi refactor, cộng 26 kiểm tra mới của nhóm `nomac`).

## 27. Nén LZMA2 bằng LZMA SDK (CompressionAlgo 3) (2026-12-09)

**Mục tiêu:** tỉ lệ nén của `mwr` (DEFLATE, cửa sổ 32 KiB) thua WinRAR. Thêm viên gạch nén LZMA2 (định dạng của 7-Zip) để archive nhỏ hơn.

**Thay đổi:**
- `external/lzma-25.01/`: LZMA SDK 25.01 tải từ 7-zip.org (`lzma2501.7z`), chỉ giữ 29 file trong `C/` mà bản build cần và 4 file trong `DOC/` (gồm giấy phép public domain `lzma-sdk.txt`). Không sửa file nào.
- `lzma/lzma.vcxproj`: static lib 13 file `.c` (sinh bằng `gen_static_lib_vcxproj.py`, chỉnh OutDir/IntDir giống `zlib.vcxproj`).
- `mwr/bricks/lzma/LzmaCodec`: `ICompressionCodec` với ID 3, tên `lzma`. Mức 5, từ điển 32 MiB, một stream solid, match finder chạy 2 luồng. Bộ nén của SDK tự kéo dữ liệu (pull) nên nó chạy trên một luồng phụ. `Feed()` đẩy dữ liệu qua hàng đợi giới hạn 4 MiB. Lock, event và thread dùng `Threads.h` của SDK (trả mã lỗi, không có exception). Bộ giải nén từ chối byte thuộc tính > 32 (từ điển > 256 MiB).
- `app/main.cpp`: thêm vào `Bricks` và `Assemble()`; help có `--compression deflate|lzma|none`. `core/` không đổi (chỉ sửa chú thích trong `Compression.h`).
- Định dạng: không tăng FormatVersion. `CompressionAlgo 3` là giá trị mới của trường đã có.
- `tools\test_mwr.bat`: `COMPRESSIONS` mặc định thành `deflate lzma none` (thêm 39 kiểm tra).

**So sánh với WinRAR** (x64 Release; thư mục thật `MSBuild` của Visual Studio, 218 MB, gồm DLL/XML/`.targets`; output thật):

```text
deflate  archive     76.8 MB  saved  64.8 %  encrypt    8.7 s (  25.0 MB/s, peak 11.3 MB)  decrypt   9.0 s (  24.2 MB/s, peak 8.5 MB)
lzma     archive     42.1 MB  saved  80.7 %  encrypt   27.5 s (   7.9 MB/s, peak 398.6 MB)  decrypt   7.1 s (  30.5 MB/s, peak 40.5 MB)
original 218.0 MB
rar -m3    archive     71.9 MB  time    4.7 s
rar -m3 -s archive     46.3 MB  time    4.6 s
rar -m5 -s archive     46.0 MB  time    7.0 s
```

Trên bộ dữ liệu benchmark sinh tự động 512 MB (`bench_mwr.ps1 generate`, 30 % byte ngẫu nhiên), mức chênh nhỏ hơn:

```text
deflate  archive    246.9 MB  saved  51.8 %  encrypt   11.9 s (  43.0 MB/s, peak 8.6 MB)  decrypt   1.3 s ( 407.6 MB/s, peak 7.9 MB)
lzma     archive    228.8 MB  saved  55.3 %  encrypt  115.6 s (   4.4 MB/s, peak 408.1 MB)  decrypt   4.6 s ( 111.7 MB/s, peak 39.9 MB)
```

File text mẫu `tài liệu lớn.txt` (2.700.000 byte): `deflate` 8.470 byte, `lzma` 1.062 byte.

**Kết quả:**
- Build `mwr` ở 4 cấu hình: 0 warning, 0 error. `clang-format --dry-run` trên `LzmaCodec.*` và `main.cpp`: 0 vi phạm. `check_dependencies.py`: `217 includes checked, 0 violation(s)`. `check_doc_comments.py mwr/bricks/lzma mwr/bricks/zlib`: `14/14 (100%)`.
- `tools\test_mwr.bat` trên Bin\x64\Release, Bin\x64\Debug, Bin\Win32\Release, Bin\Win32\Debug: `189 passed, 0 failed, 189 checks` cho cả 4.
- Giải mã chéo: archive `lzma` của `samples` tạo bằng x64 giải mã bằng x86 và ngược lại; SHA-256 của cả 10 file trùng bản gốc. Hai bản build tạo archive cùng kích thước (6.103.098 byte).
- Dữ liệu nén hỏng: archive `lzma --no-mac` bị lật 1–4 bit hoặc cắt ngắn ngẫu nhiên 300 lần, rồi `decrypt`: `{0: 236, 2: 64}`. Không lần nào crash hay treo. Exit 0 là do không có MAC: phần dữ liệu ngẫu nhiên được LZMA2 lưu nguyên, nên lật bit chỉ làm sai nội dung (giống điểm yếu đã ghi ở mục 26).

## 28. Thay `tools/` bằng một file `bench_mwr.bat` (2026-12-09)

**Yêu cầu:** bỏ thư mục `tools/` cho project gọn; không dùng `samples/`; cần một file `.bat` duy nhất, chạy được trên cmd và PowerShell cũ, tự tạo key, tự lấy Key ID để nén và mã hóa, rồi xuất log dạng bảng benchmark.

**Thay đổi:**
- Xóa `tools/` (`test_mwr.bat`, `bench_mwr.ps1`, `check_dependencies.py`, `README.md`). Quy tắc include giữa các tầng giờ không còn được kiểm tra tự động; ARCHITECTURE, UML, GLOSSARY và CLAUDE.md đã ghi lại điều này.
- Thêm `bench_mwr.bat` ở gốc repo. Script chỉ dùng lệnh có sẵn của cmd (không dùng PowerShell, Python hay `wmic`). Nó tự tạo keystore và key trong `verify\bench`, sinh dữ liệu (hoặc dùng `--data`), chạy `encrypt`/`info`/`decrypt` với từng chế độ nén, so từng file khôi phục bằng `fc /b`, rồi ghi bảng Markdown ra màn hình và vào `verify\bench-report.md`.
- Tài liệu: TESTING (en/vi) viết lại; README (en/vi) thay phần Benchmark và Xác minh; `docs/README.md`, ARCHITECTURE, UML, GLOSSARY, SECURITY (en/vi), CLAUDE.md bỏ tham chiếu tới `tools/`.

**Kết quả (output thật):**
- Chạy mặc định trên x64 Release (yêu cầu 200 MB, tổng 86 s):

```text
| Compression | Data MB | Archive MB | Saved % | Encrypt s | Encrypt MB/s | Decrypt s | Decrypt MB/s | Check |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| none | 202.8 | 202.9 | 0.0 | 0.52 | 390.1 | 0.66 | 307.3 | OK |
| deflate | 202.8 | 88.6 | 56.3 | 4.31 | 47.0 | 0.84 | 241.4 | OK |
| lzma | 202.8 | 62.0 | 69.4 | 27.59 | 7.3 | 0.65 | 312.0 | OK |

Result: all checks passed.
```

- `--mb 50` trên Bin\Win32\Release, Bin\x64\Debug, Bin\Win32\Debug: cả ba chế độ đều `OK`, `Result: all checks passed.`, mã thoát 0. Lần chạy này dùng bộ sinh dữ liệu trước khi sửa cỡ cây thư mục, nên dữ liệu là 67 MB.
- Gọi từ Windows PowerShell 5.1 (`powershell -Command "& '.\bench_mwr.bat' --data ..."`) với dữ liệu riêng có tên tiếng Việt, file ẩn và file rỗng: `OK`, mã thoát 0.
- Code page: chạy trong console 437 thì cuối cùng vẫn là `Active code page: 437`.
- Tùy chọn sai (`--mb abc`, `--foo 1`, `--exe C:\nope\mwr.exe`): báo lỗi rõ ràng, mã thoát 2.
- Đường lỗi: thư mục `--data` chứa một junction (`mwr` bỏ qua link) thì bảng ghi `FAIL: 1 restored file(s) differ`, mã thoát 1, và archive cùng file khôi phục được giữ lại.
- Lỗi đã sửa khi thử: `shift` làm `%~dp0` đổi theo (script không tìm thấy `mwr.exe` khi có tham số), nên giờ lưu `HERE=%~dp0` trước khi đọc tham số. Phần `tree` từng lớn gấp 2,7 lần yêu cầu vì blob ngẫu nhiên tạo từ seed 3.000 dòng. Sau khi sửa, `--mb 20` cho 21,7 MB và `--mb 50` cho 53,6 MB.

## 29. Xóa thư mục `samples/` (2026-12-09)

- Xóa `samples/` (10 file, 8,5 MB). Không còn script nào dùng thư mục này: `bench_mwr.bat` tự sinh dữ liệu.
- Ví dụ Quick start trong README (en/vi) chuyển sang mã hóa thư mục `.\docs`. Ví dụ 8 trong USAGE (en/vi) dùng tên thư mục `my-folder`. TESTING (en/vi) bỏ câu nhắc tới `samples\`.
- Các mục cũ của nhật ký này vẫn nhắc tới `samples` vì đó là output thật của các lần chạy trước.

## 30. `TestTask`: thêm test cho deflate và lzma (2026-12-09)

- Bảng `kTests` trong `TestTask/TestTask.cpp` có thêm 8 dòng:
  - `version` phải liệt kê `lzma`.
  - `info note.txt.mwr` phải có `raw DEFLATE`, tức là mặc định nén bằng zlib.
  - Round trip thư mục `data` với `--compression deflate` và với `--compression lzma`: `encrypt` → `info` (phải có `raw DEFLATE` hoặc `LZMA2`) → `decrypt`, file khôi phục giống bản gốc về nội dung và thời gian sửa.
- Kết quả: build 0 warning trên x64 Release, Win32 Release, x64 Debug, Win32 Debug. `TestTask.exe` trên cả 4 bản: `40 passed, 0 failed` (32 test cũ và 8 test mới).

## 31. Chọn thư viện nén lúc build: `MwrCompression` (2026-12-09)

- `MwrCompression.props` (gốc repo, được `mwr.vcxproj` và `TestTask.vcxproj` import) đặt `MwrCompression=both|zlib|lzma` (mặc định `both`). Giá trị này thành macro `MWR_WITH_ZLIB` / `MWR_WITH_LZMA` (0/1). Project chỉ biên dịch và link brick được chọn. Bản `zlib` và `lzma` ghi ra `Bin\<Platform>\<Configuration>-zlib\` / `-lzma\`.
- `mwr/app/main.cpp`: `#if` quanh include, thành viên `Bricks`, `Assemble()`, chuỗi help/usage. Mặc định của `--compression` là `deflate`, riêng bản chỉ có lzma thì là `lzma`. `#error` nếu cả hai macro là 0. `core/` không đổi.
- `TestTask`: thêm cột `needs`. Dòng test cần chế độ không có trong `mwr version` thì in `SKIP`.
- `bench_mwr.bat`: mặc định `--comp` lấy từ `mwr version` (`none` cộng các chế độ có trong bản build).
- Build 3 biến thể × 4 cấu hình (x64/Win32 × Release/Debug): 0 warning. `TestTask.exe`:
  - `both`: `40 passed, 0 failed, 0 skipped`.
  - `zlib`: `36 passed, 0 failed, 4 skipped` (4 dòng lzma).
  - `lzma`: `36 passed, 0 failed, 4 skipped` (4 dòng deflate).
- `bench_mwr.bat --mb 20` trên x64 Release:
  - `both`: none / deflate 55,5% / lzma 68,7%.
  - `zlib`: none / deflate.
  - `lzma`: none / lzma.
  - Tất cả `OK`.
- Kích thước `mwr.exe` x64 Release: both 401.920 B, zlib 330.752 B, lzma 351.232 B.
- Tương thích chéo:
  - Bản `zlib` giải mã file lzma: `Error: Unsupported CompressionAlgo 3`, exit 2.
  - Bản `zlib` với `encrypt --compression lzma`: `Unknown compression: lzma`, exit 1.
  - Bản `lzma` giải mã file deflate: `Unsupported CompressionAlgo 2`, exit 2.
  - Bản `both` giải mã được cả hai file.
- `/p:MwrCompression=zstd`: MSBuild báo `MwrCompression must be both, zlib or lzma (got 'zstd')`.

## 32. `bench_mwr.bat`: ghi log ra file `.txt` (2026-12-09)

- Tùy chọn mới `--log FILE` (mặc định `verify\bench-log.txt`). Mỗi lần chạy được ghi nối thêm với tiêu đề `# bench_mwr run: <ngày giờ>`, `# options`, `# compressions`, và kết thúc bằng `# exit code N`. Nội dung gồm mọi dòng hiện trên màn hình, từng lệnh `mwr` (keygen, encrypt, decrypt, info) kèm mã thoát và thời gian, dòng `Compression` của `mwr info`, kết quả `fc /b`, và toàn bộ output của lệnh bị lỗi. `bench-report.md` vẫn bị ghi đè như cũ.
- `--mb 5 --runs 2` (bản `both`): log có đủ 2 lượt encrypt/decrypt cho mỗi chế độ và kết thúc bằng `# exit code 0`.
- `--exe Bin\x64\Release-lzma\mwr.exe --comp "lzma deflate"`: lần chạy thứ hai được nối vào cùng file. Log ghi `> mwr encrypt --compression deflate : exit 1` kèm `Error: Unknown compression: deflate` và output của mwr, bảng có `FAIL: encrypt exit 1`, kết thúc bằng `# exit code 1`.
- `--log verify\other.txt`: log được ghi vào file đó (61 dòng).

## 33. `bench-log.txt`: ghi nguyên văn lệnh `mwr` đã chạy (2026-12-09)

- Mỗi lần script gọi `mwr`, log ghi một dòng `$`: đường dẫn đầy đủ của `mwr.exe` cùng mọi tham số, đúng như đã chạy. Ví dụ: `$ "...\Bin\x64\Release\mwr.exe" encrypt "...\verify\bench\data" --key <id> --out "...\verify\bench\lzma.mwr" --compression lzma`.
- Ngay sau đó là dòng `-> exit N, T s` và output của `mwr` (`Encrypted: ...`, `Size : a -> b bytes`, `Decrypted: ...`). Riêng `info` chỉ ghi dòng `Compression`.
- Log còn ghi:
  - `$ set MWR_KEYSTORE=...` trước lệnh `keygen`.
  - Hai lệnh `encrypt --compression none` dùng để sinh dữ liệu ngẫu nhiên.
  - `mwr version` (chạy 10 lần để đo thời gian khởi động).
  - Bước `fc /b` cùng kết quả.
  - Phần tiêu đề ghi các chế độ nén đo trong lần chạy và nguồn của danh sách đó (`--comp` hoặc `mwr version`).
- Đã chạy thử:
  - `--mb 3` trên bản `both`: exit 0.
  - `--exe Bin\x64\Release-zlib\mwr.exe --comp "deflate lzma"`: log ghi `-> exit 1` kèm `Error: Unknown compression: lzma`, kết thúc bằng `# exit code 1`.

## 34. Đổi tên: namespace `mwr`, project/thư mục/exe `MiniWinrar`; Runtime Library `/MT`, `/MTd` (2026-12-09)

- Namespace C++ `mw` → `mwr` (cả `mwr::cng`, `mwr::zlib`, `mwr::lzma`...). Thư mục `mwr/` → `MiniWinrar/`, `mwr.vcxproj(.filters)` → `MiniWinrar.vcxproj(.filters)`. Project trong `MiniWinrar.sln` tên `MiniWinrar` (GUID giữ nguyên), nên file chạy là `MiniWinrar.exe` và target MSBuild là `/t:MiniWinrar`. `TestTask` tìm `MiniWinrar.exe`, `bench_mwr.bat` mặc định dùng `Bin\x64\Release\MiniWinrar.exe`. Help và usage in `MiniWinrar <lệnh>`, cột mô tả lùi thêm 7 ký tự.
- Giữ nguyên: đuôi file `.mwr`, chữ ký `MINIWRAR`, `MWR_KEYSTORE`, `MWR_WITH_*`, `%APPDATA%\MiniWinrar\keystore`, tên `bench_mwr.bat`. Định dạng file không đổi.
- Các mục cũ của nhật ký này vẫn ghi `mwr.exe`, `mwr/...`, `mw::` vì đó là output thật của các lần chạy trước.
- Runtime Library trong cả 4 project (`MiniWinrar`, `TestTask`, `zlib`, `lzma`): Debug `MultiThreadedDebug` (`/MTd`), Release `MultiThreaded` (`/MT`).
- Build 4 cấu hình (x64/Win32 × Release/Debug) × 3 biến thể (`both`/`zlib`/`lzma`): 0 warning, 0 lỗi (không có LNK2038). `TestTask.exe`:
  - `both`: `40 passed, 0 failed, 0 skipped`.
  - `zlib` và `lzma`: `36 passed, 0 failed, 4 skipped`.
- `dumpbin /dependents`:
  - `Bin\x64\Release\MiniWinrar.exe` và `Bin\Win32\Debug\MiniWinrar.exe` chỉ cần `bcrypt.dll`, `CRYPT32.dll`, `KERNEL32.dll`, không có `VCRUNTIME140*.dll` hay `MSVCP140*.dll`.
  - `TestTask.exe` chỉ cần `KERNEL32.dll`.
- `bench_mwr.bat --mb 5` (không truyền `--exe`): tự tìm `MiniWinrar.exe`. Cả ba chế độ OK (deflate 54,2%, lzma 64,4%), exit 0.
- Mọi anchor nội bộ trong tài liệu `.md` đều trỏ đúng (0 anchor gãy).
