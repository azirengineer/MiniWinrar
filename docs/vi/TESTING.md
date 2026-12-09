# Kiểm thử và đo hiệu năng bằng `bench_mwr.bat`

[English](../en/TESTING.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

`bench_mwr.bat` (ở gốc repo) chạy `MiniWinrar.exe` qua chính dòng lệnh của nó và ghi ra bảng benchmark. Đây là một file duy nhất, chỉ dùng lệnh có sẵn của cmd (không cần PowerShell, Python hay `wmic`), nên chạy được trong mọi `cmd.exe` và từ Windows PowerShell bản cũ.

Script tự làm hết:

1. Tạo keystore và key riêng (`MiniWinrar keygen`) trong thư mục làm việc, rồi tự đọc Key ID từ output. Key thật của bạn trong `%APPDATA%\MiniWinrar` không bị đụng tới.
2. Sinh bộ dữ liệu (khoảng `--mb` MB), hoặc dùng file/thư mục của bạn qua `--data`.
3. Với mỗi chế độ nén: `encrypt`, `info`, `decrypt`, rồi so từng file khôi phục với bản gốc (`fc /b`) và so số lượng file.
4. Ghi bảng Markdown ra màn hình và vào file báo cáo.

```bat
:: Build trước (xem README, mục Build), rồi chạy:
bench_mwr.bat
```

Từ PowerShell: `.\bench_mwr.bat` (hoặc `cmd /c ".\bench_mwr.bat --mb 500"`).

## Ví dụ output

Chạy mặc định (x64 Release, yêu cầu 200 MB, tổng thời gian 86 s):

```text
# MiniWinrar benchmark

- Date: Wed 12/09/2026 23:05:42.49
- MiniWinrar: <repo>\Bin\x64\Release\MiniWinrar.exe
- CPU: <processor name> (<N> logical processors)
- OS: Microsoft Windows [Version <...>]
- Data: <repo>\verify\bench\data (generated: 50 % text, 30 % random bytes, 20 % folder tree of small files), 406 file(s), 202.8 MB
- Startup: MiniWinrar version takes 11 ms (average of 10 runs)
- Runs per mode: 1 (the fastest is reported). MB = 1,000,000 bytes; time includes reading and writing files

| Compression | Data MB | Archive MB | Saved % | Encrypt s | Encrypt MB/s | Decrypt s | Decrypt MB/s | Check |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| none | 202.8 | 202.9 | 0.0 | 0.52 | 390.1 | 0.66 | 307.3 | OK |
| deflate | 202.8 | 88.6 | 56.3 | 4.31 | 47.0 | 0.84 | 241.4 | OK |
| lzma | 202.8 | 62.0 | 69.4 | 27.59 | 7.3 | 0.65 | 312.0 | OK |

Result: all checks passed.
```

Cột `Check` là `OK` khi `encrypt`, `info`, `decrypt` đều thoát với mã `0` và mọi file khôi phục giống hệt bản gốc từng byte. Nếu không, cột này ghi lý do, ví dụ `FAIL: decrypt exit 4` hoặc `FAIL: 1 restored file(s) differ`.

## Tùy chọn

Truyền tùy chọn trên dòng lệnh, hoặc sửa khối `SETTINGS` ở đầu file (tùy chọn dòng lệnh được ưu tiên).

| Tùy chọn | Biến | Mặc định | Ý nghĩa |
| --- | --- | --- | --- |
| `--exe PATH` | `EXE` | `Bin\x64\Release\MiniWinrar.exe`, rồi `MiniWinrar.exe` cạnh script, rồi `PATH` | `MiniWinrar.exe` cần đo |
| `--mb N` | `DATA_MB` | `200` | Kích thước bộ dữ liệu sinh ra, tính bằng MB (1 – 20000) |
| `--comp "LIST"` | `COMPRESSIONS` | `none` + các chế độ trong `MiniWinrar version` | Các chế độ nén, mỗi chế độ một dòng trong bảng |
| `--runs N` | `RUNS` | `1` | Số lần chạy mỗi chế độ; lấy lần nhanh nhất |
| `--data PATH` | `DATA` | (dữ liệu sinh ra) | Đo trên file hoặc thư mục của bạn |
| `--work DIR` | `WORK` | `verify\bench` | Thư mục làm việc; bị xóa và tạo lại mỗi lần chạy |
| `--report FILE` | `REPORT` | `verify\bench-report.md` | File báo cáo, ghi đè |
| `--log FILE` | `LOG` | `verify\bench-log.txt` | File log (văn bản); mỗi lần chạy được ghi nối thêm dưới dòng tiêu đề `# bench_mwr run: <ngày giờ>`. Log gồm mọi thứ hiện trên màn hình và, với mỗi lần gọi `MiniWinrar`, nguyên văn dòng lệnh đã chạy (`$ "...\MiniWinrar.exe" encrypt "..." --key ... --out "..." --compression lzma`, kèm `set MWR_KEYSTORE=...`), tiếp theo là dòng `->` với mã thoát, thời gian và output của `MiniWinrar` (riêng `MiniWinrar info` chỉ ghi dòng `Compression`), kết quả `fc /b` và `# exit code N` |
| `--keep` | `KEEP` | tắt | Giữ dữ liệu, archive và file khôi phục khi mọi kiểm tra đạt (khi có lỗi thì luôn giữ) |

```bat
bench_mwr.bat --mb 1000 --runs 3                              :: 1 GB, lấy lần nhanh nhất trong 3 lần
bench_mwr.bat --exe Bin\Win32\Release\MiniWinrar.exe                 :: bản x86
bench_mwr.bat --comp "deflate lzma"                           :: chỉ hai chế độ
bench_mwr.bat --data D:\Projects --comp "deflate lzma"        :: dữ liệu của bạn
bench_mwr.bat --work verify\b-x86 --report verify\x86.md --exe Bin\Win32\Release\MiniWinrar.exe
bench_mwr.bat --help                                          :: mọi tùy chọn
```

Mã thoát: `0` = mọi kiểm tra đạt, `1` = có ít nhất một chế độ lỗi, `2` = tùy chọn sai hoặc lỗi chuẩn bị (ví dụ không tìm thấy `MiniWinrar.exe`). Dùng trong script khác: `call bench_mwr.bat --mb 20` rồi `if errorlevel 1 ...`.

## Dữ liệu sinh ra

| Phần | Tỉ lệ | Nội dung |
| --- | ---: | --- |
| `text\` | 50 % | Bốn file lớn (log, CSV, JSON, code kiểu C++), mỗi file lặp lại từ 3.000 dòng ngẫu nhiên |
| `random\` | 30 % | Một file không nén được: văn bản mã hóa với `--compression none` (output của AES trông như ngẫu nhiên) |
| `tree\` | 20 % | Tối đa 400 file nhỏ trong các thư mục lồng nhau, tên có dấu cách, cứ 8 file có 1 file byte ngẫu nhiên; thêm một file rỗng và một thư mục rỗng |

Dữ liệu sinh bằng `%RANDOM%` nên mỗi lần chạy hơi khác nhau. Vì phần văn bản lặp lại sau vài trăm KB, `lzma` (từ điển 32 MiB) thấy được nhiều đoạn lặp hơn hẳn `deflate` (cửa sổ 32 KiB). Muốn so sánh thuật toán cho sát thực tế, hãy dùng `--data` với dữ liệu thật.

## Giới hạn

- Thời gian lấy từ `%TIME%`, độ phân giải 10 ms, nên các lần chạy rất ngắn không chính xác. Hãy dùng nhiều dữ liệu hơn hoặc `--runs`.
- Không đo bộ nhớ đỉnh và thời gian CPU (cmd thuần không đọc được).
- Thư mục làm việc cần khoảng 3 lần kích thước dữ liệu trống trên đĩa (dữ liệu, một archive, một bản khôi phục).
- Kích thước lấy từ `%~z` và được cộng mà không bị tràn số 32 bit; phần trăm và MB/s tính bằng số nguyên, lấy một chữ số thập phân.
- Tên file có dấu trong `--data` được so đúng trên Windows 10 trở lên (script chuyển console sang UTF-8 và trả lại code page cũ khi kết thúc).

## Unit test: `TestTask`

`TestTask.exe` (build cạnh `MiniWinrar.exe`) kiểm tra mã thoát và nội dung output: mỗi test là một dòng của bảng `kTests` trong `TestTask/TestTask.cpp`. `TestTask list` liệt kê các test, `TestTask <n>` chạy một test, `TestTask check <exit> <args...>` thử tham số của bạn.
