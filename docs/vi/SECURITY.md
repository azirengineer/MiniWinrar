# Bảo mật

[English](../en/SECURITY.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

| Cơ chế | Mục đích |
| --- | --- |
| Session Key 64 byte ngẫu nhiên cho mỗi file, IV ngẫu nhiên cho mỗi chunk | Không dùng lại khóa hay IV |
| RSA-3072 OAEP-SHA256, Session Key đã mã hóa nằm trong Header | Chỉ người giữ Private Key mở được Session Key |
| HMAC-SHA256 gồm Header, số thứ tự chunk và cờ chunk cuối | Phát hiện sửa, đổi thứ tự, cắt bớt, bỏ chunk cuối |
| Kiểm MAC **trước** khi giải mã, so sánh constant-time | Chống padding oracle và timing attack |
| Kiểm tra đường dẫn entry (`..`, `:`, `\`, tên thiết bị, đi ra ngoài thư mục gốc) | Chống path traversal |
| Ghi vào staging rồi mới move; `SecretBytes` xóa key khỏi bộ nhớ sau khi dùng | Không để lại file dở hay khóa trong RAM |

Độ an toàn tổng thể khoảng 128 bit, bị giới hạn bởi RSA-3072. Lý do chọn từng thuật toán và tham số: [DESIGN_RATIONALE.md](DESIGN_RATIONALE.md). Quy tắc kiểm tra khi giải mã: [FORMAT_SPEC.md §7](FORMAT_SPEC.md#7-quy-tắc-khi-giải-mã).

## Những gì chưa được bảo vệ

- **Private Key lưu không có mật khẩu** (PKCS#8 không mã hóa). Ai đọc được thư mục keystore là giải mã được mọi archive gửi cho key đó; hãy bảo vệ thư mục này.
- **Header không mã hóa:** thuật toán, Key ID người nhận, tổng kích thước và số entry đọc được mà không cần khóa. Tên file, nội dung và metadata đều được mã hóa.
- **Không có chữ ký người gửi:** người nhận biết file không bị sửa, nhưng không biết ai đã tạo ra nó.

Các điểm này và các phát hiện khác (F-01…F-09) được ghi trong [EVALUATION_REPORT.md](EVALUATION_REPORT.md#4-danh-sách-phát-hiện).

## Archive không có MAC (`--no-mac`)

`MiniWinrar encrypt --no-mac` ghi `SymAlgo 3`: chỉ AES-256-CBC, **không có HMAC**. Nội dung vẫn được giữ bí mật (không có Private Key thì không đọc được), nhưng **không có gì chống việc sửa file**. Cả `encrypt` và `decrypt` đều in cảnh báo, và `MiniWinrar info` hiển thị `SymAlgo 3`. Mặc định (không ghi tùy chọn) vẫn là AES-256-CBC + HMAC-SHA256.

| Rủi ro | Ý nghĩa |
| --- | --- |
| Hỏng dữ liệu mà không báo | Một byte bị sửa sẽ giải mã ra dữ liệu sai, `decrypt` vẫn báo thành công |
| CBC malleability (sửa được có chủ đích) | Lật một bit ciphertext thì bit tương ứng ở block plaintext kế tiếp bị lật theo: kẻ tấn công sửa được nội dung theo ý mà không cần key |
| Padding oracle | `decrypt` báo lỗi padding riêng (`Invalid padding in chunk N`); ai gửi được file đã sửa và xem kết quả thì có thể khôi phục plaintext mà không cần key |
| Header, thứ tự, cắt bớt | Header, thứ tự chunk và chunk cuối không được xác thực |

Đo trên `x64 Release`, file text 2,9 MB (lật 1 bit hoặc cắt byte, rồi `decrypt`):

| Hư hỏng | `--compression none` | `--compression deflate` |
| --- | --- | --- |
| Lật 1 bit ciphertext | **exit 0, ghi ra dữ liệu sai** | exit 2 (vỡ luồng nén) |
| Lật 1 bit IV | exit 2 (vỡ entry record) | exit 2 |
| Lật byte cuối | exit 2 (padding) | exit 2 (padding) |
| Lật Session Key | exit 4 (RSA-OAEP) | exit 4 |
| Lật trường File Size | exit 2 (kiểm tra kích thước) | exit 2 |
| Cắt byte cuối / cắt hết sau Header | exit 2 | exit 2 |

Với `deflate`, phần lớn hư hỏng tình cờ làm vỡ luồng nén. Đó là may mắn, không phải bảo đảm: thay đổi ở vùng dữ liệu không nén được, hoặc thay đổi được tính toán kỹ, vẫn có thể lọt qua. Dòng đầu tiên của bảng đã được cố ý kiểm tra khi xác minh (xem `VERIFICATION_LOG.md`, mục 26).

Chỉ dùng `--no-mac` khi tính toàn vẹn đã được bảo đảm bằng cách khác (ví dụ gửi kèm checksum có chữ ký của file `.mwr`).
