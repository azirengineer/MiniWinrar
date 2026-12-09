# Hướng dẫn sử dụng chi tiết

[English](../en/USAGE.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

Bảng lệnh tóm tắt và mã thoát có trong [README](README.md#-hướng-dẫn-sử-dụng). Trang này là các ví dụ đầy đủ.

## 1. Ví dụ: mã hóa với `encrypt`

Các ví dụ dưới đây chạy trong PowerShell, ở thư mục chứa dữ liệu. Output là output thật; Key ID là giá trị của lần chạy đó, của bạn sẽ khác. Lấy Key ID bằng `MiniWinrar keys list`.

**1. Tạo key, rồi mã hóa một file.** Mặc định file `.mwr` được ghi cạnh file gốc, tên là `<tên file>.mwr`, và nội dung được nén bằng DEFLATE.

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

File nhỏ thì `.mwr` lớn hơn bản gốc: mỗi archive có Header 434 byte (chủ yếu là Session Key đã mã hóa bằng RSA-3072), cộng IV và MAC của mỗi chunk.

**2. Mã hóa cả thư mục.** Toàn bộ cây thư mục (kể cả thư mục rỗng và tên tiếng Việt) được gói vào một file. Tên có dấu cách thì đặt trong dấu nháy.

```text
PS> MiniWinrar encrypt "Dự án mẫu" --key e61a492ccc8151132476ee13d900d9f4
Encrypted: Dự án mẫu -> Dự án mẫu.mwr
  Key ID  : e61a492ccc8151132476ee13d900d9f4
  Entries : 6 file(s), 5 folder(s)
  Size    : 2600089 -> 2601950 bytes
  Chunks  : 3
```

**3. Chọn nơi ghi bằng `--out`.** Thư mục đích phải có sẵn, vì `MiniWinrar` không tự tạo nó.

```text
PS> mkdir backup
PS> MiniWinrar encrypt "tài liệu lớn.txt" --key e61a492ccc8151132476ee13d900d9f4 --out backup\tai-lieu.mwr
Encrypted: tài liệu lớn.txt -> backup\tai-lieu.mwr
  Key ID  : e61a492ccc8151132476ee13d900d9f4
  Entries : 1 file(s), 0 folder(s)
  Size    : 2700000 -> 8470 bytes
  Chunks  : 1
```

File text lặp nhiều nén rất tốt: 2,7 MB còn 8,5 KB.

**4. Không nén: `--compression none`.** Dùng cho dữ liệu đã nén sẵn hoặc ngẫu nhiên (JPEG, MP4, ZIP…). Với loại dữ liệu này, nén lại không giảm được kích thước mà chỉ tốn thời gian.

```text
PS> MiniWinrar encrypt big.bin --key e61a492ccc8151132476ee13d900d9f4 --compression none
Encrypted: big.bin -> big.bin.mwr
  Key ID  : e61a492ccc8151132476ee13d900d9f4
  Entries : 1 file(s), 0 folder(s)
  Size    : 3500000 -> 3500754 bytes
  Chunks  : 4
```

**5. Mã hóa gửi cho người khác.** Bạn chỉ cần Public Key của người nhận (Bob). Sau khi mã hóa, chính bạn cũng không mở lại được file này; chỉ Bob, người giữ Private Key, giải mã được.

```text
# Bob: xuất Public Key rồi gửi file .pub.pem cho Alice
PS> MiniWinrar keys export 2fbe982992b04c8216db0c32af36728e --out .

# Alice: nhập Public Key của Bob, rồi mã hóa cho Bob
PS> MiniWinrar keys import 2fbe982992b04c8216db0c32af36728e.pub.pem --name "Bob"
Public key imported. Key ID: 2fbe982992b04c8216db0c32af36728e

PS> MiniWinrar keys list
2fbe982992b04c8216db0c32af36728e  public  RSA-3072   2026-12-08 15:57:51Z  Bob
e61a492ccc8151132476ee13d900d9f4  pair    RSA-3072   2026-12-08 15:57:41Z  Alice

PS> MiniWinrar encrypt hello.txt --key 2fbe982992b04c8216db0c32af36728e --out for-bob.mwr
Encrypted: hello.txt -> for-bob.mwr

PS> MiniWinrar decrypt for-bob.mwr --out alice-try          # Alice không có Private Key của Bob
Error: No private key for key ID 2fbe982992b04c8216db0c32af36728e in key store ...
```

**6. Dùng một keystore khác bằng `--keystore`** (hoặc biến môi trường `MWR_KEYSTORE`). Cách này hữu ích khi thử nghiệm mà không muốn đụng vào keystore thật.

```text
PS> MiniWinrar encrypt hello.txt --key 2fbe982992b04c8216db0c32af36728e --keystore D:\keys-test
PS> $env:MWR_KEYSTORE = "D:\keys-test"     # áp dụng cho các lệnh sau trong cửa sổ này
```

**7. Xem file vừa tạo mà không giải mã:** `MiniWinrar info backup\tai-lieu.mwr` (xem [mục 3](#3-ví-dụ-output-của-miniwinrar-info)).

**8. Mã hóa không có HMAC (`--no-mac`, không khuyên dùng):** chỉ dùng AES-256-CBC. Nội dung vẫn được giữ bí mật, nhưng file bị sửa sẽ **không** bị phát hiện: giải mã vẫn thành công và ra dữ liệu sai (xem [SECURITY.md](SECURITY.md)). Cả hai lệnh đều in cảnh báo, và `MiniWinrar info` hiển thị `SymAlgo : 3`. Giải mã như bình thường; `MiniWinrar` tự đọc thuật toán trong Header.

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

**9. Archive nhỏ nhất: `--compression lzma`.** LZMA2 (định dạng của 7-Zip) tìm dữ liệu lặp trong 32 MiB phía trước thay vì 32 KiB như DEFLATE, nên nén tốt hơn rõ rệt: cùng file văn bản ở ví dụ 3 chỉ còn 1.062 byte thay vì 8.470, và một thư mục chương trình thật 218 MB còn 42 MB thay vì 77 MB (nhỏ hơn cả mức tốt nhất của WinRAR, xem [README](README.md#-deflate-lzma-và-winrar)). Mã hóa chậm hơn khoảng 3–10 lần và cần khoảng 400 MB bộ nhớ; giải mã cần khoảng 40 MB. Giải mã như bình thường: `MiniWinrar` tự đọc `Compression : 3` trong Header.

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

## 2. Lỗi thường gặp khi mã hóa

| Tình huống | Output | Mã thoát |
| --- | --- | :---: |
| Quên `--key` | `Error: Usage: MiniWinrar encrypt <file\|folder> --key <keyid> ...` | `1` |
| Key ID sai dạng | `Error: Invalid key ID (expected 32 hex characters): 1234` | `1` |
| Kiểu nén không hỗ trợ | `Error: Unknown compression: zstd` | `1` |
| Key không có trong keystore | `Error: Key 0123…cdef not found in key store …` | `3` |
| File/thư mục nguồn không tồn tại | `Error: Cannot open '…\missing.txt' (Win32 error 2: …)` | `3` |
| Thư mục của `--out` chưa tồn tại | `Error: Cannot create 'backup\du-an.mwr.tmp' (Win32 error 3: …)` | `5` |

> ⚠️ Nếu file `.mwr` đích đã tồn tại, `encrypt` **ghi đè mà không hỏi**. Đừng đặt `--out` trùng với file nguồn, vì làm vậy sẽ mất file gốc. Hai lỗi này được ghi trong [EVALUATION_REPORT.md](EVALUATION_REPORT.md) (F-01, F-02).

## 3. Ví dụ output của `MiniWinrar info`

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

Phần `[Entries]` chỉ hiện khi keystore có Private Key của archive.

## 4. Cấu trúc keystore

Mặc định `%APPDATA%\MiniWinrar\keystore\`. Đổi bằng `--keystore <dir>` hoặc biến môi trường `MWR_KEYSTORE` (`--keystore` được ưu tiên).

```text
keystore\
└── <keyid>\
    ├── public.pem     -----BEGIN PUBLIC KEY-----   (luôn có)
    ├── private.pem    -----BEGIN PRIVATE KEY-----  (PKCS#8; chỉ có với cặp key của mình)
    └── key.info       id, name, algorithm, created, kind
```
