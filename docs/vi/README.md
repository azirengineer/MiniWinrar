<div align="center">

# 🗜️🔐 MiniWinrar

**Nén và mã hóa file hoặc cả thư mục, tương tự WinRAR**
Một chương trình **C++** duy nhất (`MiniWinrar`) cho cả mã hóa lẫn giải mã · Mã hóa lai **RSA-OAEP + AES-256**

![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20x86-0078D6?logo=windows&logoColor=white)
![C++](https://img.shields.io/badge/C%2B%2B-14-00599C?logo=cplusplus&logoColor=white)
![Windows CNG](https://img.shields.io/badge/crypto-Windows%20CNG-0078D6?logo=windows&logoColor=white)
![zlib](https://img.shields.io/badge/zlib-1.3.1-6D4C41)
![LZMA SDK](https://img.shields.io/badge/LZMA%20SDK-25.01-2E7D32)
![Visual Studio](https://img.shields.io/badge/Visual%20Studio-2022-5C2D91?logo=visualstudio&logoColor=white)

[English](../../README.md) · **Tiếng Việt** · [Tài liệu](../README.md)

</div>

---

## 📑 Mục lục

- [Giới thiệu](#-giới-thiệu)
- [Tính năng](#-tính-năng)
- [Bắt đầu nhanh](#-bắt-đầu-nhanh)
- [Build](#-build)
- [Hướng dẫn sử dụng](#-hướng-dẫn-sử-dụng)
- [Cấu trúc thư mục](#-cấu-trúc-thư-mục)
- [Xác minh](#-xác-minh)
- [Benchmark](#-benchmark)
- [deflate, lzma và WinRAR](#-deflate-lzma-và-winrar)
- [Giới hạn](#-giới-hạn)
- [Giấy phép bên thứ ba](#-giấy-phép-bên-thứ-ba)

---

## 📖 Giới thiệu

MiniWinrar là **một** công cụ dòng lệnh `MiniWinrar` (C++14, Windows CNG, zlib, LZMA SDK) gồm cả ba phần:

| Phần | Vai trò |
| --- | --- |
| **Quản lý key** | Sinh nhiều cặp RSA-3072 (mỗi cặp có **Key ID** riêng); nhập Public Key của người khác (chỉ dùng để mã hóa); xuất Public Key để chia sẻ |
| **Encrypt** | Nén + mã hóa file hoặc cả thư mục, chỉ cần **Public Key** của người nhận |
| **Decrypt** | Tìm **Private Key** theo Key ID trong Header, giải mã, giải nén, khôi phục metadata |

Mỗi file `.mwr` dùng một **Session Key** ngẫu nhiên riêng. Session Key được mã hóa bằng **Public Key** của người nhận và **lưu ngay trong Header**, nên chỉ ai giữ **Private Key** tương ứng mới mở được file.

| Tài liệu | Nội dung |
| --- | --- |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Luồng xử lý, kiến trúc lắp ráp (lego), cách báo lỗi, thêm viên gạch |
| [USAGE.md](USAGE.md) | Ví dụ đầy đủ, lỗi thường gặp, output của `MiniWinrar info` |
| [FORMAT_SPEC.md](FORMAT_SPEC.md) | Định dạng file `.mwr` đến từng byte |
| [SECURITY.md](SECURITY.md) · [DESIGN_RATIONALE.md](DESIGN_RATIONALE.md) | Cơ chế bảo mật; lý do chọn thuật toán và tham số |
| [TESTING.md](TESTING.md) | `bench_mwr.bat`: script một file để kiểm thử và đo hiệu năng (round-trip + bảng kết quả) |
| [Mọi tài liệu](../README.md) | UML, thuật ngữ, nhật ký xác minh, báo cáo đánh giá… |

## ✨ Tính năng

- 📁 **Nén cả thư mục**: giữ nguyên cây thư mục, kể cả thư mục rỗng; bỏ qua symlink/junction.
- 🗜️ **Nén "solid"** trước khi mã hóa: raw DEFLATE (mặc định, nhanh), LZMA2 (`--compression lzma`, với dữ liệu thật thì archive nhỏ hơn WinRAR, xem [deflate, lzma và WinRAR](#-deflate-lzma-và-winrar)), hoặc không nén (`--compression none`).
- 🔐 **Mã hóa có xác thực**: AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC) theo từng chunk 1 MiB, nên file lớn không cần nạp hết vào RAM. Tùy chọn `--no-mac` chỉ dùng AES-256-CBC (không khuyên dùng: file bị sửa sẽ không bị phát hiện, xem [SECURITY.md](SECURITY.md)).
- 🔑 **Mã hóa lai**: Session Key 64 byte được mã hóa bằng RSA-3072 OAEP-SHA256 và lưu trong Header.
- 🗂️ **Quản lý nhiều key**, mỗi key có Key ID = SHA-256(Public Key); khi giải mã, key được chọn tự động theo Key ID.
- 🕒 **Khôi phục metadata**: atime, mtime (đến millisecond); ctime được lưu và hiển thị.
- 🛡️ **An toàn khi giải mã**: phát hiện file bị sửa hoặc cắt cụt, chống path traversal, ghi qua thư mục staging nên lỗi không để lại file dở.
- 🧱 **Không exception, không thư viện mã hóa ngoài**: hàm trả về `ErrorCode`; mã hóa dùng Windows CNG có sẵn trong hệ điều hành.
- 🧩 **Lắp ráp như lego**: hệ thống file, nén, mã hóa và kho key là các "viên gạch" thay được mà không sửa lõi ([ARCHITECTURE.md](ARCHITECTURE.md)).

## 🚀 Bắt đầu nhanh

```powershell
git clone https://github.com/azirengineer/MiniWinrar.git
cd MiniWinrar
msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x64 /m

$mwr = ".\Bin\x64\Release\MiniWinrar.exe"
& $mwr keygen --name demo                       # in ra Key ID
& $mwr encrypt .\docs --key <keyid> --out .\docs.mwr
& $mwr decrypt .\docs.mwr --out .\restored
```

## 🔧 Build

| Thành phần | Phiên bản |
| --- | --- |
| Visual Studio 2022 | Workload **Desktop development with C++** (toolset v143, C++14) |
| Windows | 8 trở lên (dùng `CNG_RSA_PRIVATE_KEY_BLOB` để đọc/ghi Private Key) |

Mã hóa dùng Windows CNG (`bcrypt.dll`, `crypt32.dll`); source zlib và LZMA SDK có sẵn trong `external/`; không cần CMake, vcpkg hay NuGet. Mọi project link C/C++ runtime tĩnh (Runtime Library `/MT` cho Release, `/MTd` cho Debug), nên `MiniWinrar.exe` chạy được trên máy không cài Visual C++ Redistributable.

- **Visual Studio:** mở `MiniWinrar.sln`, chọn `Release | x64` hoặc `Release | x86`, rồi **Build Solution** (Ctrl+Shift+B).
- **Developer PowerShell for VS 2022:**

  ```powershell
  msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x64 /m   # 64-bit → Bin\x64\Release\MiniWinrar.exe
  msbuild MiniWinrar.sln /t:MiniWinrar /p:Configuration=Release /p:Platform=x86 /m   # 32-bit → Bin\Win32\Release\MiniWinrar.exe
  ```

### Chọn thư viện nén (`MwrCompression`)

`MiniWinrar` có thể build với deflate (zlib), lzma (LZMA SDK) hoặc cả hai. Thuộc tính MSBuild `MwrCompression` (mặc định `both`, đặt trong [`MwrCompression.props`](../../MwrCompression.props)) được chuyển thành macro tiền xử lý `MWR_WITH_ZLIB` / `MWR_WITH_LZMA` (`1` hoặc `0`); chỉ thư viện được chọn mới được biên dịch và link.

| `MwrCompression` | Macro | `--compression` | Mặc định | Thư mục output |
| --- | --- | --- | --- | --- |
| `both` | `MWR_WITH_ZLIB=1;MWR_WITH_LZMA=1` | `deflate`, `lzma`, `none` | deflate | `Bin\x64\Release\` |
| `zlib` | `MWR_WITH_ZLIB=1;MWR_WITH_LZMA=0` | `deflate`, `none` | deflate | `Bin\x64\Release-zlib\` |
| `lzma` | `MWR_WITH_ZLIB=0;MWR_WITH_LZMA=1` | `lzma`, `none` | lzma | `Bin\x64\Release-lzma\` |

```powershell
msbuild MiniWinrar.sln /t:"MiniWinrar;TestTask" /p:Configuration=Release /p:Platform=x64 /p:MwrCompression=zlib /m
```

Trong Visual Studio, sửa dòng `MwrCompression` trong `MwrCompression.props`. Bản build thiếu một thư viện sẽ không đọc được file nén bằng thư viện đó (`Unsupported CompressionAlgo 2` hoặc `3`, exit 2); định dạng file không đổi. `TestTask` bỏ qua (SKIP) các dòng test của chế độ không có, còn `bench_mwr.bat` chỉ đo các chế độ mà `MiniWinrar version` liệt kê.

## 📘 Hướng dẫn sử dụng

**Quản lý key**

| Lệnh | Mô tả |
| --- | --- |
| `MiniWinrar keygen [--name <tên>]` | Sinh cặp key RSA-3072 mới (Public + Private Key) |
| `MiniWinrar keys list` | Liệt kê key: `pair` = giải mã được, `public` = chỉ mã hóa được |
| `MiniWinrar keys export <keyid> --out <dir>` | Xuất `<keyid>.pub.pem` (chỉ Public Key) để gửi người khác |
| `MiniWinrar keys import <file.pub.pem> [--name <tên>]` | Thêm Public Key của người khác (từ chối file chứa Private Key) |
| `MiniWinrar keys delete <keyid> [--yes]` | Xóa một key (hỏi xác nhận nếu không có `--yes`) |

**Mã hóa và giải mã**

| Lệnh | Mô tả |
| --- | --- |
| `MiniWinrar encrypt <file or folder> --key <keyid> [--out <file.mwr>] [--compression deflate\|lzma\|none] [--no-mac]` | Nén và mã hóa; mặc định ghi ra `<input>.mwr` và nén bằng `deflate` (`lzma`: nhỏ hơn, chậm hơn, tốn khoảng 400 MB bộ nhớ). `--no-mac`: AES-256-CBC không có HMAC (có in cảnh báo; file bị sửa sẽ không bị phát hiện) |
| `MiniWinrar decrypt <file.mwr> [--out <dir>] [--overwrite]` | Giải mã, giải nén, khôi phục metadata; mặc định giải nén cạnh file `.mwr` |
| `MiniWinrar info <file.mwr> [--verbose]` | Xem Header; nếu có Private Key thì xem thêm danh sách entry |
| `MiniWinrar version` | Liệt kê các viên gạch đã lắp |

Tùy chọn chung: `--keystore <dir>` (hoặc biến môi trường `MWR_KEYSTORE`) để chỉ định thư mục chứa key; mặc định `%APPDATA%\MiniWinrar\keystore\`.

**Mã thoát**

| Mã | Ý nghĩa |
| :---: | --- |
| `0` | Thành công |
| `1` | Sai cú pháp (lệnh, tùy chọn, Key ID) |
| `2` | Sai định dạng file (signature, version, đường dẫn entry không an toàn, dữ liệu nén hỏng…) |
| `3` | Không tìm thấy key hoặc file |
| `4` | Sai key, hoặc file bị sửa/cắt cụt (MAC không khớp) |
| `5` | Lỗi I/O (kể cả khi đích đã tồn tại mà không có `--overwrite`) |
| `6` | Lỗi nội bộ (bug của `MiniWinrar`) |

> ⚠️ `encrypt` ghi đè file `.mwr` đích mà không hỏi. Đừng đặt `--out` trùng với file nguồn (F-01, F-02 trong [EVALUATION_REPORT.md](EVALUATION_REPORT.md)).

Ví dụ từng bước (gửi file cho người khác, không nén, keystore riêng…) và lỗi thường gặp: **[USAGE.md](USAGE.md)**.

## 📂 Cấu trúc thư mục

```text
MiniWinrar/
├── MiniWinrar.sln
├── MiniWinrar/            # chương trình MiniWinrar (C++14)
│   ├── core/       #   lõi: interface + pipeline, chỉ C++ chuẩn
│   ├── platform/   #   tiện ích Windows dùng chung (handle RAII, mã lỗi)
│   ├── bricks/     #   các viên gạch: win32fs, cng, zlib, lzma, store, folderkeystore
│   └── app/        #   main.cpp: lắp ráp + dòng lệnh
├── zlib/           # zlib.vcxproj        → zlib.lib (static)
├── lzma/           # lzma.vcxproj        → lzma.lib (static)
├── external/       # source zlib 1.3.1 và LZMA SDK 25.01 (phần C/) (không sửa)
├── docs/           # tài liệu: en/ (tiếng Anh), vi/ (tiếng Việt)
├── Bin/            # kết quả build: Bin\<Platform>\<Configuration>\ (MiniWinrar.exe, zlib.lib, lzma.lib); file trung gian nằm ở <project>\Obj\
├── TASK_ANALYSIS.md, STEPS.md   # phân tích task và kế hoạch theo module/function
└── bench_mwr.bat   # kiểm thử + benchmark: tự tạo key và dữ liệu, ghi bảng Markdown (TESTING.md)
```

## ✅ Xác minh

| Hạng mục | Kết quả |
| --- | --- |
| `bench_mwr.bat` trên cả 4 bản build (x64/x86 × Release/Debug), `none`/`deflate`/`lzma` | ✅ mọi file khôi phục giống hệt bản gốc, mọi mã thoát bằng 0 |
| Build ở mức cảnh báo `/W4` | ✅ 0 warning, 0 error |
| Round-trip (file rỗng, file lớn, tên Unicode, thư mục lồng nhau), chéo x64 ↔ x86 | ✅ giống hệt bản gốc (nội dung, atime/mtime đến ms) |
| File bị sửa / cắt cụt / sai key | ✅ bị từ chối đúng mã thoát, không để lại file nào |
| Archive độc hại (`..`, `C:/`, `CON`, `a:stream`…) | ✅ bị từ chối, không ghi gì ra đĩa |
| Tương thích ngược: file `.mwr` và keystore của phiên bản trước | ✅ giải mã đúng; Key ID tính lại khớp |

Cách chạy test: [TESTING.md](TESTING.md). Lệnh đã chạy và output thật: [VERIFICATION_LOG.md](VERIFICATION_LOG.md). Lần đánh giá bằng test tự động ngày 2026-12-08 (709 PASS, 16 WARN, 4 FAIL; cả 4 FAIL là lỗi F-01): [EVALUATION_REPORT.md](EVALUATION_REPORT.md).

## 📊 Benchmark

Chạy `bench_mwr.bat` (ở gốc repo, cmd thuần, một file). Script tự tạo key và bộ dữ liệu (hoặc dùng `--data <thư mục>`), chạy `encrypt`, `info`, `decrypt` với từng chế độ nén, kiểm tra mọi file khôi phục giống bản gốc, rồi ghi bảng Markdown vào `verify\bench-report.md` và log của lần chạy vào `verify\bench-log.txt`. Tùy chọn và chi tiết: [TESTING.md](TESTING.md).

Chạy mặc định ngày 2026-12-09: x64 Release, một máy tính để bàn. Dữ liệu sinh ra: 406 file, 202,8 MB (50 % văn bản, 30 % byte ngẫu nhiên, 20 % cây thư mục nhiều file nhỏ). `MiniWinrar version` khởi động trong 11 ms.

| Compression | Data MB | Archive MB | Saved % | Encrypt s | Encrypt MB/s | Decrypt s | Decrypt MB/s | Check |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| none | 202.8 | 202.9 | 0.0 | 0.52 | 390.1 | 0.66 | 307.3 | OK |
| deflate | 202.8 | 88.6 | 56.3 | 4.31 | 47.0 | 0.84 | 241.4 | OK |
| lzma | 202.8 | 62.0 | 69.4 | 27.59 | 7.3 | 0.65 | 312.0 | OK |

MB = 1.000.000 byte; MB/s = MB dữ liệu gốc trên mỗi giây thời gian thực, đã gồm đọc và ghi file. Phần văn bản sinh ra lặp lại sau vài trăm KB nên có lợi cho `lzma`; phần so sánh dưới đây dùng dữ liệu thật. Kết quả phụ thuộc ổ đĩa, cache file của Windows và phần mềm diệt virus: dùng `--runs 3` khi cần số liệu để so sánh.

## 📦 deflate, lzma và WinRAR

`--compression lzma` (LZMA2, định dạng của 7-Zip, từ điển 32 MiB) tạo archive nhỏ hơn `deflate`, và với dữ liệu thật thì nhỏ hơn cả mức tốt nhất của WinRAR. Đổi lại, nén chậm hơn và tốn bộ nhớ hơn. Đo ngày 2026-12-09, bản x64 Release, cùng một máy:

| Dữ liệu | `deflate` | `lzma` | WinRAR 5 `-m3` (mặc định) | WinRAR 5 `-m3 -s` (solid) | WinRAR 5 `-m5 -s` (tốt nhất) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Thư mục thật: `MSBuild` của Visual Studio, 218 MB (DLL, XML, `.targets`) | 76,8 MB | **42,1 MB** | 71,9 MB | 46,3 MB | 46,0 MB |
| Bộ dữ liệu benchmark sinh tự động, 512 MB (30 % byte ngẫu nhiên) | 246,9 MB | **228,8 MB** | — | — | — |

| Trên thư mục 218 MB | `deflate` | `lzma` | WinRAR `-m5 -s` |
| --- | ---: | ---: | ---: |
| Thời gian mã hóa (nén) | 8,7 s | 27,5 s | 7,0 s (đa luồng, không mã hóa) |
| Bộ nhớ đỉnh khi mã hóa | 11 MB | 399 MB | — |
| Bộ nhớ đỉnh khi giải mã | 9 MB | 41 MB | — |

`deflate` vẫn là mặc định vì nhanh và gần như không tốn bộ nhớ. Dùng `lzma` khi kích thước archive quan trọng hơn thời gian. Dữ liệu ngẫu nhiên hoặc đã nén sẵn (`.zip`, `.jpg`, `.mp4`) thì không thuật toán nào nén thêm được.

## ⚠️ Giới hạn

- Chỉ hỗ trợ **Windows** 8 trở lên (x64 và x86).
- `ctime` (ChangeTime) được lưu và hiển thị, nhưng không khôi phục được (do hệ điều hành quản lý). Thời gian tạo và thuộc tính file không được lưu.
- Symlink/junction trong thư mục bị bỏ qua. Đường dẫn dài hơn 260 ký tự chưa được hỗ trợ.
- Private Key trong keystore chưa được đặt mật khẩu; hãy bảo vệ thư mục keystore.

## 📜 Giấy phép bên thứ ba

| Thư viện | Giấy phép | Vị trí |
| --- | --- | --- |
| [zlib](https://github.com/madler/zlib) 1.3.1 | zlib License | `external/zlib-1.3.1/LICENSE` |
| [LZMA SDK](https://www.7-zip.org/sdk.html) 25.01 | Public domain | `external/lzma-25.01/DOC/lzma-sdk.txt` |
