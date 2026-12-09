# TASK LIFECYCLE ANALYSIS

**Task ID:** TASK-001
**Task Name:** MiniWinrar — Công cụ nén, giải nén, mã hóa và giải mã file (C/C++)
**Version:** 2.3
**Created Date:** 2026-12-01
**Last Updated:** 2026-12-08
**Task Owner:** Chưa có thông tin
**Task Status:** In Progress
**Overall Completion:** 100%
**Remaining Percentage:** 0%
**Output File:** `TASK_ANALYSIS.md`

---

## 1. Task Overview

### 1.1. Task Information

| Field | Value |
| --- | --- |
| Task ID | TASK-001 |
| Task Name | MiniWinrar — Công cụ nén và mã hóa file |
| Task Type | Software Development (Cryptography + Compression, C++) |
| Task Description | Xây dựng **một** công cụ C/C++ nén, giải nén, mã hóa và giải mã file hoặc thư mục: quản lý nhiều cặp Public/Private Key có ID, mỗi file một Session Key được mã hóa bằng Public Key; file mã hóa gồm Header và Content theo định dạng nhị phân tự định nghĩa. |
| Business Domain | Bảo mật dữ liệu / Lưu trữ file |
| Task Owner | Chưa có thông tin |
| Priority | Chưa xác định |
| Current Status | In Progress |
| Created Date | 2026-12-01 |
| Last Updated | 2026-12-05 |
| Target Completion Date | Chưa có thông tin |

### 1.2. Task Objectives

| Objective ID | Objective | Expected Outcome | Success Criteria | Status |
| --- | --- | --- | --- | --- |
| OBJT-01 | Định nghĩa định dạng file mã hóa và bộ thuật toán | `docs/vi/FORMAT_SPEC.md` | Mọi trường trong đề bài được mô tả đến mức byte | Completed |
| OBJT-02 | Nén và mã hóa | `MiniWinrar encrypt` tạo file `.mwr` | Đúng đặc tả; chỉ cần Public Key | Completed |
| OBJT-03 | Giải mã và giải nén trong cùng công cụ | `MiniWinrar decrypt` khôi phục file / thư mục | Nội dung giống hệt; metadata khôi phục đúng | Completed |
| OBJT-04 | Quản lý nhiều cặp key có ID riêng | Keystore trong `MiniWinrar` | Tạo, liệt kê, xuất, nhập, xóa; mỗi cặp một Key ID | Completed |

### 1.3. Task Deliverables

| Deliverable ID | Deliverable | Expected Format | Acceptance Criteria | Status | Evidence |
| --- | --- | --- | --- | --- | --- |
| DEL-01 | Đặc tả định dạng file và thuật toán | `docs/vi/FORMAT_SPEC.md` | Đủ bảng Header, Chunk, Entry record; CP-01 | Completed | `docs/vi/FORMAT_SPEC.md`; CP-01 |
| DEL-02 | Công cụ `MiniWinrar`: quản lý key, nén và mã hóa | `Bin\x64\Release\MiniWinrar.exe` | CP-02, CP-03, CP-04, CP-08 Passed | Completed | `docs/vi/VERIFICATION_LOG.md` §17 |
| DEL-03 | Công cụ `MiniWinrar`: giải mã và giải nén | Cùng file `MiniWinrar.exe` | CP-05, CP-06, CP-07 Passed | Completed | `docs/vi/VERIFICATION_LOG.md` §17 |
| DEL-04 | Hướng dẫn build và sử dụng | `README.md` | Build và chạy lại được (CP-09) | Completed | `README.md`; CP-09 |
| DEL-05 | Nhật ký xác minh thủ công | `docs/vi/VERIFICATION_LOG.md` | Có kết quả cho từng Checkpoint | Completed | `docs/vi/VERIFICATION_LOG.md` §17 |

### 1.4. Task Status Assessment

- **Current Status:** In Progress
- **Status Reason:** 27/27 Checklist Item Completed có Evidence, 9/9 Checkpoint Passed trên `MiniWinrar`; Deliverable chưa được người dùng nghiệm thu (CLO-04).
- **Completion Conditions:** CHK-01 → CHK-27 Completed; CP-01 → CP-09 Passed; DEL-01 → DEL-05 được chấp nhận; không còn Critical Blocker.
- **Outstanding Conditions:** Người dùng nghiệm thu DEL-01 → DEL-05.
- **Status Evidence:** `docs/vi/VERIFICATION_LOG.md` §17, `docs/vi/FORMAT_SPEC.md`, `README.md`.

---

## 2. Task Context

### 2.1. Background

Đề bài yêu cầu một công cụ "tương tự WinRAR": nén, giải nén, mã hóa và giải mã trong cùng một chương trình. Mô hình mật mã là **hybrid encryption**:

1. Mỗi file `.mwr` có một `Session Key` ngẫu nhiên.
2. Nội dung được nén rồi mã hóa đối xứng bằng `Session Key`.
3. `Session Key` được mã hóa bằng `Public Key` và lưu trong Header.
4. Khi giải mã, `Key ID` chọn `Private Key`, khôi phục `Session Key`, giải mã và giải nén.

### 2.2. Business Context

- Một chương trình duy nhất, dễ phân phối và sử dụng.
- Máy chỉ cần mã hóa thì keystore chỉ chứa Public Key; lộ máy đó không làm lộ dữ liệu.
- Lưu metadata giúp khôi phục file giống bản gốc.

### 2.3. Objectives

**Kiến trúc hiện hành:**

| Thành phần | Lựa chọn | Lý do |
| --- | --- | --- |
| Công cụ | Một chương trình dòng lệnh `MiniWinrar` (C++14, MSVC v143) | Đề bài: một công cụ cho mọi chức năng |
| Kiến trúc | core (interface) + bricks + app lắp ráp | Thay thành phần không sửa lõi |
| Mã hóa đối xứng | AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC), Windows CNG | Có xác thực |
| Mã hóa Session Key | RSA-3072 OAEP-SHA256 | Khoảng 128 bit an toàn |
| Nén | raw DEFLATE (zlib), hoặc không nén | Nén trước, mã hóa sau |
| Key ID | 16 byte đầu SHA-256(DER SubjectPublicKeyInfo) | Tính lại được từ Public Key |
| Xử lý lỗi | `ErrorCode` + `core/Error`, không exception / assert | Đơn giản, thống nhất |

**Cấu trúc thư mục:**

```text
MiniWinrar/
├── MiniWinrar.sln          # zlib (static lib) + MiniWinrar
├── external/zlib-1.3.1/
├── zlib/                   # project zlib
├── MiniWinrar/                    # công cụ duy nhất (C++14)
│   ├── core/               # interface + pipeline, chỉ C++ chuẩn
│   ├── platform/windows/   # handle RAII, dịch lỗi Windows
│   ├── bricks/             # win32fs, cng, zlib, store, folderkeystore
│   └── app/main.cpp        # lắp ráp + dòng lệnh
├── docs/en/  docs/vi/      # tài liệu tiếng Anh / tiếng Việt
├── samples/  tools/
└── README.md  STEPS.md  TASK_ANALYSIS.md
```

### 2.4. Constraints

| Constraint ID | Constraint Description | Impact | Related Components | Resolution Strategy | Status |
| --- | --- | --- | --- | --- | --- |
| CNS-01 | Công cụ viết bằng C/C++ | Dùng Windows CNG và zlib | OBJ-02, OBJ-03, OBJ-04 | C++14, MSVC | Resolved |
| CNS-02 | Nén, giải nén, mã hóa và giải mã nằm trong cùng một công cụ | Một project, một exe | OBJ-02, OBJ-03, OBJ-04 | `MiniWinrar` | Resolved |
| CNS-03 | Mã hóa chỉ cần Public Key | Không yêu cầu Private Key khi mã hóa | OBJ-02, OBJ-03 | Kho chỉ có Public Key dùng được để mã hóa | Resolved |
| CNS-04 | Mỗi file một Session Key riêng | Sinh mới bằng CSPRNG | ACT-07 | CP-08 | Resolved |
| CNS-05 | Thời gian là Unix Timestamp millisecond, 8 byte | Quy đổi từ FILETIME | ACT-06, ACT-10 | `int64` little-endian | Resolved |
| CNS-06 | Không tạo chương trình kiểm thử | Xác minh thủ công | OBJ-05 | Ghi `VERIFICATION_LOG.md` | Resolved |
| CNS-07 | Chạy trên Windows x64 và x86; chuẩn C++14 | Không dùng tính năng C++17/20 | OBJ-02, OBJ-03, OBJ-04 | 4 cấu hình build | Resolved |
| CNS-08 | Không exception, `assert`, `abort`; không GSL | Hàm trả `ErrorCode` | OBJ-02, OBJ-03, OBJ-04 | `core/Error` | Resolved |
| CNS-09 | Code chỉ dùng tiếng Anh | Comment, thông báo, help | OBJ-02, OBJ-03, OBJ-04 | Rà soát code | Resolved |

### 2.5. Dependencies

| Dependency ID | Dependency Description | Dependency Type | Related Component IDs | Blocking Status | Resolution Criteria | Status |
| --- | --- | --- | --- | --- | --- | --- |
| DEP-01 | Windows CNG (`bcrypt`, `crypt32`) | External | OBJ-02, OBJ-03, OBJ-04 | Blocking | `MiniWinrar` link thành công | Resolved |
| DEP-02 | zlib 1.3.1 | External | OBJ-03, OBJ-04 | Blocking | `zlib.lib` build được | Resolved |
| DEP-03 | (Đã loại theo CHG-30) | External | OBJ-05 | Non-blocking | Không áp dụng | Resolved |
| DEP-04 | Visual Studio 2022, workload "Desktop development with C++" | Technical | OBJ-02, OBJ-03, OBJ-04 | Blocking | Build Solution thành công | Resolved |
| DEP-05 | Đặc tả định dạng trước khi code serializer / parser | Internal | ACT-08, ACT-09, ACT-10 | Blocking | CP-01 Passed | Resolved |
| DEP-06 | Có cặp key trong keystore trước khi mã hóa | Internal | ACT-05, ACT-12 | Blocking | `keygen` hoặc `keys import` | Resolved |

### 2.6. Assumptions

| Assumption ID | Assumption | Validation Method | Impact if Incorrect | Status | Evidence |
| --- | --- | --- | --- | --- | --- |
| ASM-01 | Mỗi file `.mwr` chỉ chứa 1 file nguồn | Xác nhận với người ra đề | Bổ sung danh sách entry | Rejected | Người dùng yêu cầu mã hóa cả folder (CHG-14) |
| ASM-02 | Giao diện là CLI | Xác nhận với người ra đề | Bổ sung GUI | Unverified | Chưa có thông tin |
| ASM-03 | Nền tảng là Windows | Xác nhận với người ra đề | Bổ sung brick POSIX | Unverified | Môi trường làm việc là Windows |
| ASM-04 | Được tự chọn thuật toán | Đề bài cho phép tự chọn thuật toán | Thay brick tương ứng | Unverified | Đề bài |
| ASM-05 | Cặp key được sinh ngay trong `MiniWinrar` | Đề bài: một công cụ duy nhất | Thêm công cụ sinh key | Verified | `MiniWinrar keygen` |
| ASM-06 | "File Size" là kích thước gốc (trước nén) | Xác nhận với người ra đề | Thêm trường riêng | Unverified | Chưa có thông tin |

### 2.7. Unresolved Context

| Item ID | Missing Information | Impact on Task | Required Clarification | Status |
| --- | --- | --- | --- | --- |
| UNC-01 | Hạn hoàn thành và người phụ trách | Không lập được lịch | Cung cấp deadline và owner | Pending |
| UNC-02 | Hình thức nộp bài / tiêu chí chấm | Không biết cần demo hay GUI | Cung cấp yêu cầu nộp bài | Pending |
| UNC-03 | Private Key có cần mật khẩu không | Ảnh hưởng keystore | Xác nhận yêu cầu bảo mật | Pending |

---

## 3. Requirement Analysis

### 3.1. Functional Requirements

| Requirement ID | Requirement Description | Expected Behavior | Acceptance Criteria | Related Object IDs | Priority | Status |
| --- | --- | --- | --- | --- | --- | --- |
| FR-01 | Nén và mã hóa file | `MiniWinrar encrypt <input> --key <id>` | Tạo `.mwr` đúng đặc tả | OBJ-03 | High | Completed |
| FR-02 | Giải mã và giải nén trong cùng công cụ | `MiniWinrar decrypt <file.mwr>` | Nội dung giống hệt | OBJ-04 | High | Completed |
| FR-03 | Quản lý nhiều cặp Public/Private Key | `keygen`, `keys list/export/import/delete` | Nhiều cặp key, liệt kê đúng | OBJ-02 | High | Completed |
| FR-04 | Mỗi cặp key một ID riêng | Key ID lấy từ SHA-256 của Public Key | Tính lại được từ Public Key | OBJ-02 | High | Completed |
| FR-05 | Mã hóa chỉ cần Public Key | `keys import` file `.pub.pem` | Kho chỉ có Public Key mã hóa được, không giải mã được | OBJ-02, OBJ-03 | High | Completed |
| FR-06 | Mỗi file một Session Key, mã hóa bằng Public Key | 64 byte ngẫu nhiên, RSA-OAEP | Mã hóa 2 lần ra EncSessionKey khác nhau | OBJ-03 | High | Completed |
| FR-07 | File mã hóa gồm Header và Content | Header rồi Content | Khớp `FORMAT_SPEC.md` | OBJ-01, OBJ-03, OBJ-04 | High | Completed |
| FR-08 | Header có Signature, File Size, Key ID, thông tin khôi phục Session Key | Theo bảng Header | `MiniWinrar info` hiển thị đúng | OBJ-01, OBJ-03 | High | Completed |
| FR-09 | Content có dữ liệu mã hóa và Metadata | Entry record nằm trong phần được mã hóa | Metadata khớp file gốc | OBJ-01, OBJ-03, OBJ-04 | High | Completed |
| FR-10 | Thời gian Unix millisecond, 8 byte | `int64` little-endian | Sai số ≤ 1 ms | OBJ-03, OBJ-04 | High | Completed |
| FR-11 | Mã hóa / giải mã cả folder | Cây thư mục, thư mục rỗng | Khôi phục nguyên cây | OBJ-01, OBJ-03, OBJ-04 | High | Completed |

### 3.2. Non-Functional Requirements

| Requirement ID | Requirement Description | Quality Attribute | Measurement Criteria | Target Value | Status |
| --- | --- | --- | --- | --- | --- |
| NFR-01 | Mã hóa đối xứng có xác thực | Security | Thuật toán, độ dài khóa | AES-256-CBC + HMAC-SHA256 | Completed |
| NFR-02 | Khóa và IV sinh bằng CSPRNG | Security | API | `BCryptGenRandom` | Completed |
| NFR-03 | Phát hiện file bị sửa, cắt cụt, sai key | Reliability | Hành vi | Báo lỗi, không ghi file dở | Completed |
| NFR-04 | Xử lý file lớn với bộ nhớ giới hạn | Performance | Cách đọc | Streaming theo chunk 1 MiB | Completed |
| NFR-05 | Tương thích với file và keystore đã tạo trước đó, và giữa x86 / x64 | Other (Interoperability) | Giải mã chéo | 100% file mẫu | Completed |
| NFR-06 | CLI dễ dùng | Usability | Help, thông báo | Mã thoát theo loại lỗi | Completed |
| NFR-07 | Xóa khóa khỏi bộ nhớ sau khi dùng | Security | Code review | Xóa an toàn sau khi dùng | Completed |
| NFR-08 | Chạy trên x64 và x86 | Other (Compatibility) | Số cấu hình đạt | 4 cấu hình | Completed |

### 3.3. Acceptance Criteria

| Acceptance ID | Acceptance Condition | Verification Method | Expected Result | Evidence Required | Status |
| --- | --- | --- | --- | --- | --- |
| ACC-01 | Round-trip giữ nguyên nội dung | Mã hóa rồi giải mã bằng `MiniWinrar` | Giống hệt | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| ACC-02 | Header đủ trường bắt buộc | Đọc byte và `MiniWinrar info` | Đúng offset | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| ACC-03 | Metadata đúng | So với hệ điều hành | Khớp | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| ACC-04 | Sai key / file bị sửa bị từ chối | Ma trận tamper | Báo lỗi, không có file ra | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| ACC-05 | Session Key khác nhau mỗi file | Mã hóa 2 lần | Khác nhau | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| ACC-06 | Quản lý nhiều cặp key | `keygen` 2 lần, `keys list` | 2 ID khác nhau | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |

### 3.4. Unresolved Requirements

| Requirement ID | Unresolved Requirement | Reason | Impact | Required Decision | Status |
| --- | --- | --- | --- | --- | --- |
| UR-01 | Nén cả thư mục như WinRAR | Đề bài ban đầu chỉ nói "file" | Entry record | Đã làm (CHG-14); đề bài hiện hành gồm cả thư mục | Resolved |
| UR-02 | GUI hay CLI | Không được nêu | Thêm Object mới | Tạm áp dụng ASM-02 | Pending |
| UR-03 | Bảo vệ Private Key bằng mật khẩu | Không được nêu | Sửa brick `folderkeystore` / `cng` | Xác nhận (UNC-03) | Pending |
| UR-04 | Ý nghĩa "File Size" | Có thể là size gốc hoặc sau mã hóa | Trường Header | Tạm áp dụng ASM-06 | Pending |

---

## 4. Object Registry

### 4.1. Object Inventory

| Object ID | Object Name | Description | Current State | Desired State | Related Action IDs | Priority | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |
| OBJ-01 | File Format & Crypto Specification | Đặc tả thuật toán và định dạng nhị phân `.mwr` | Đã implement trong `MiniWinrar` | `docs/vi/FORMAT_SPEC.md` mô tả đến mức byte | ACT-01, ACT-02 | Critical | Completed |
| OBJ-02 | Key Management | Sinh, lưu, liệt kê, xuất, nhập, xóa cặp RSA key có Key ID (trong `MiniWinrar`) | Đã implement trong `MiniWinrar` | `MiniWinrar keygen` và `MiniWinrar keys list/export/import/delete` hoạt động | ACT-03, ACT-04 | High | Completed |
| OBJ-03 | Nén và mã hóa | Phần của `MiniWinrar`: lấy metadata, nén, mã hóa, ghi `.mwr` | Đã implement trong `MiniWinrar` | `MiniWinrar encrypt` tạo file `.mwr` đúng đặc tả từ file hoặc thư mục | ACT-05, ACT-06, ACT-07, ACT-08 | Critical | Completed |
| OBJ-04 | Giải mã và giải nén | Phần của `MiniWinrar`: đọc Header, khôi phục Session Key, giải mã, giải nén, khôi phục metadata | Đã implement trong `MiniWinrar` | `MiniWinrar info` / `MiniWinrar decrypt` khôi phục đúng từng byte và từ chối file sai | ACT-09, ACT-10, ACT-11 | Critical | Completed |
| OBJ-05 | Integration & Documentation | Xác minh thủ công đầu cuối và tài liệu | Đã implement trong `MiniWinrar` | `VERIFICATION_LOG.md`, `README.md` và tài liệu khớp code | ACT-12, ACT-13 | High | Completed |

### 4.2. Object Details

#### OBJ-01 — File Format & Crypto Specification

- **Description:** Đặc tả thuật toán và định dạng nhị phân `.mwr`.
- **Current State:** Đã implement trong `MiniWinrar`.
- **Desired State:** `docs/vi/FORMAT_SPEC.md` mô tả đến mức byte.
- **Gap Analysis:** Không còn khoảng cách đã biết.
- **Expected Outcome:** `docs/vi/FORMAT_SPEC.md` mô tả đến mức byte.
- **Related Requirements:** FR-07, FR-08, FR-09, FR-10, NFR-01, NFR-05
- **Related Actions:** ACT-01, ACT-02
- **Dependencies:** Không có
- **Risks:** RSK-01, RSK-02, RSK-08
- **Object Weight:** 14%
- **Object Progress:** 100%
- **Status:** Completed

#### OBJ-02 — Key Management

- **Description:** Sinh, lưu, liệt kê, xuất, nhập, xóa cặp RSA key có Key ID (trong `MiniWinrar`).
- **Current State:** Đã implement trong `MiniWinrar`.
- **Desired State:** `MiniWinrar keygen` và `MiniWinrar keys list/export/import/delete` hoạt động.
- **Gap Analysis:** Không còn khoảng cách đã biết.
- **Expected Outcome:** `MiniWinrar keygen` và `MiniWinrar keys list/export/import/delete` hoạt động.
- **Related Requirements:** FR-03, FR-04, FR-05
- **Related Actions:** ACT-03, ACT-04
- **Dependencies:** DEP-04
- **Risks:** RSK-06
- **Object Weight:** 12%
- **Object Progress:** 100%
- **Status:** Completed

#### OBJ-03 — Nén và mã hóa

- **Description:** Phần của `MiniWinrar`: lấy metadata, nén, mã hóa, ghi `.mwr`.
- **Current State:** Đã implement trong `MiniWinrar`.
- **Desired State:** `MiniWinrar encrypt` tạo file `.mwr` đúng đặc tả từ file hoặc thư mục.
- **Gap Analysis:** Không còn khoảng cách đã biết.
- **Expected Outcome:** `MiniWinrar encrypt` tạo file `.mwr` đúng đặc tả từ file hoặc thư mục.
- **Related Requirements:** FR-01, FR-05, FR-06, FR-07, FR-08, FR-09, FR-10, FR-11, NFR-01, NFR-02, NFR-04, NFR-07
- **Related Actions:** ACT-05, ACT-06, ACT-07, ACT-08
- **Dependencies:** DEP-01, DEP-02, DEP-04, DEP-05, DEP-06
- **Risks:** RSK-01, RSK-02, RSK-04, RSK-05, RSK-08, RSK-11
- **Object Weight:** 39%
- **Object Progress:** 100%
- **Status:** Completed

#### OBJ-04 — Giải mã và giải nén

- **Description:** Phần của `MiniWinrar`: đọc Header, khôi phục Session Key, giải mã, giải nén, khôi phục metadata.
- **Current State:** Đã implement trong `MiniWinrar`.
- **Desired State:** `MiniWinrar info` / `MiniWinrar decrypt` khôi phục đúng từng byte và từ chối file sai.
- **Gap Analysis:** Không còn khoảng cách đã biết.
- **Expected Outcome:** `MiniWinrar info` / `MiniWinrar decrypt` khôi phục đúng từng byte và từ chối file sai.
- **Related Requirements:** FR-02, FR-09, FR-10, FR-11, NFR-03, NFR-04, NFR-05
- **Related Actions:** ACT-09, ACT-10, ACT-11
- **Dependencies:** DEP-05
- **Risks:** RSK-02, RSK-03, RSK-07, RSK-08
- **Object Weight:** 25%
- **Object Progress:** 100%
- **Status:** Completed

#### OBJ-05 — Integration & Documentation

- **Description:** Xác minh thủ công đầu cuối và tài liệu.
- **Current State:** Đã implement trong `MiniWinrar`.
- **Desired State:** `VERIFICATION_LOG.md`, `README.md` và tài liệu khớp code.
- **Gap Analysis:** Không còn khoảng cách đã biết.
- **Expected Outcome:** `VERIFICATION_LOG.md`, `README.md` và tài liệu khớp code.
- **Related Requirements:** NFR-06, NFR-08
- **Related Actions:** ACT-12, ACT-13
- **Dependencies:** DEP-06
- **Risks:** RSK-02
- **Object Weight:** 10%
- **Object Progress:** 100%
- **Status:** Completed

### 4.3. Object Relationship Mapping

| Relationship ID | Source Object ID | Target Object ID | Relationship Type | Description | Status |
| --- | --- | --- | --- | --- | --- |
| REL-01 | OBJ-03 | OBJ-01 | Dependency | Ghi file theo đặc tả | Active |
| REL-02 | OBJ-04 | OBJ-01 | Dependency | Đọc file theo đặc tả | Active |
| REL-03 | OBJ-03 | OBJ-02 | Dependency | Mã hóa dùng Public Key trong keystore | Active |
| REL-04 | OBJ-04 | OBJ-02 | Dependency | Giải mã dùng Private Key trong keystore | Active |
| REL-05 | OBJ-05 | OBJ-03 | Dependency | Xác minh phần mã hóa | Active |
| REL-06 | OBJ-05 | OBJ-04 | Dependency | Xác minh phần giải mã | Active |

---

## 5. Action Registry

### 5.1. Action Inventory

| Action ID | Object ID | Action Name | Objective | Expected Result | Priority | Action Weight | Dependencies | Status |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| ACT-01 | OBJ-01 | Chọn thuật toán và thư viện | Chốt bộ mật mã, nén, toolchain | Bảng lựa chọn có lý do | Critical | 29% | None | Completed |
| ACT-02 | OBJ-01 | Viết đặc tả định dạng `.mwr` | Đặc tả byte-level Header / Content / Key | `docs/vi/FORMAT_SPEC.md` | Critical | 71% | ACT-01 | Completed |
| ACT-03 | OBJ-02 | Sinh cặp key có Key ID | Có lệnh `MiniWinrar keygen` | Cặp key PEM + Key ID trong keystore | High | 58% | ACT-02 | Completed |
| ACT-04 | OBJ-02 | Quản lý keystore, export / import Public Key | Quản lý nhiều cặp key | Lệnh `keys list/export/import/delete` | High | 42% | ACT-03 | Completed |
| ACT-05 | OBJ-03 | Tạo Solution, project và tra cứu Public Key | Build được `MiniWinrar.exe`; dùng Public Key theo Key ID | `MiniWinrar.sln` (`zlib`, `MiniWinrar`) | High | 15% | ACT-04 | Completed |
| ACT-06 | OBJ-03 | Thu thập metadata file | Lấy atime / ctime / mtime (ms), path, type, size | Metadata đầy đủ cho mỗi entry | High | 18% | ACT-05 | Completed |
| ACT-07 | OBJ-03 | Pipeline nén + Session Key + mã hóa chunk | Nén, sinh Session Key, wrap RSA-OAEP, mã hóa chunk | Content mã hóa đúng đặc tả | Critical | 49% | ACT-05, ACT-02 | Completed |
| ACT-08 | OBJ-03 | Serialize Header / Entry record và lệnh `encrypt` | Ghi file `.mwr` hoàn chỉnh | Lệnh `MiniWinrar encrypt` chạy đầu cuối | High | 18% | ACT-06, ACT-07 | Completed |
| ACT-09 | OBJ-04 | Đọc Header và khôi phục Session Key | Parse Header, chọn Private Key theo Key ID, RSA-OAEP decrypt | Session Key 64 byte | Critical | 32% | ACT-02, ACT-04 | Completed |
| ACT-10 | OBJ-04 | Giải mã Content, giải nén, khôi phục file | Kiểm MAC, giải mã, giải nén, ghi an toàn, đặt lại metadata | File / thư mục gốc được khôi phục | Critical | 56% | ACT-09 | Completed |
| ACT-11 | OBJ-04 | Lệnh `info` / `decrypt` và xử lý lỗi | Giao diện dòng lệnh hoàn chỉnh | Thông báo lỗi rõ, mã thoát đúng | Medium | 12% | ACT-10 | Completed |
| ACT-12 | OBJ-05 | Xác minh thủ công đầu cuối | Chạy kịch bản thật mã hóa → giải mã | `VERIFICATION_LOG.md` có kết quả | High | 70% | ACT-08, ACT-11 | Completed |
| ACT-13 | OBJ-05 | Viết README và tài liệu | Hướng dẫn build và sử dụng | `README.md` và `docs/` | Medium | 30% | ACT-08, ACT-11 | Completed |

### 5.2. Action Details

#### ACT-01 — Chọn thuật toán và thư viện

- **Related Object:** OBJ-01
- **Objective:** Chốt bộ mật mã, nén, toolchain.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Chọn mã hóa đối xứng có xác thực, cách mã hóa Session Key, thuật toán nén, toolchain.
- **Implementation Approach:** AES-256-CBC + HMAC-SHA256, RSA-3072 OAEP-SHA256 (Windows CNG), raw DEFLATE (zlib). Lý do: `docs/vi/DESIGN_RATIONALE.md`.
- **Expected Result:** Bảng lựa chọn có lý do.
- **Completion Criteria:** Mọi tham số có giá trị cụ thể.
- **Priority:** Critical
- **Action Weight:** 29%
- **Dependencies:** None
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-01, CHK-02
- **Related Checkpoints:** CP-01
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-02 — Viết đặc tả định dạng `.mwr`

- **Related Object:** OBJ-01
- **Objective:** Đặc tả byte-level Header / Content / Key.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Mô tả Header, chunk, Entry record, key file, Key ID.
- **Implementation Approach:** Nguồn chuẩn: `docs/vi/FORMAT_SPEC.md` (FormatVersion 2).
- **Expected Result:** `docs/vi/FORMAT_SPEC.md`.
- **Completion Criteria:** Mọi trường có offset, size, kiểu, byte order.
- **Priority:** Critical
- **Action Weight:** 71%
- **Dependencies:** ACT-01
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-03, CHK-04, CHK-05
- **Related Checkpoints:** CP-01
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-03 — Sinh cặp key có Key ID

- **Related Object:** OBJ-02
- **Objective:** Có lệnh `MiniWinrar keygen`.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Sinh RSA-3072, tính Key ID, lưu `public.pem`, `private.pem`, `key.info`.
- **Implementation Approach:** `CngRsaKeyFactory`, `FolderKeyStore`.
- **Expected Result:** Cặp key PEM + Key ID trong keystore.
- **Completion Criteria:** 2 lần `keygen` cho 2 ID khác nhau.
- **Priority:** High
- **Action Weight:** 58%
- **Dependencies:** ACT-02
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-06, CHK-07
- **Related Checkpoints:** CP-02
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-04 — Quản lý keystore, export / import Public Key

- **Related Object:** OBJ-02
- **Objective:** Quản lý nhiều cặp key.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Liệt kê, xuất, nhập (chỉ Public Key), xóa; tra key theo Key ID.
- **Implementation Approach:** `MiniWinrar/bricks/folderkeystore`.
- **Expected Result:** Lệnh `keys list/export/import/delete`.
- **Completion Criteria:** File export không chứa private key; ID giữ nguyên sau import.
- **Priority:** High
- **Action Weight:** 42%
- **Dependencies:** ACT-03
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-08, CHK-09
- **Related Checkpoints:** CP-02
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-05 — Tạo Solution, project và tra cứu Public Key

- **Related Object:** OBJ-03
- **Objective:** Build được `MiniWinrar.exe`; dùng Public Key theo Key ID.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Cấu hình project C++14, link zlib, bcrypt, crypt32.
- **Implementation Approach:** `MiniWinrar/MiniWinrar.vcxproj`, `zlib/zlib.vcxproj`.
- **Expected Result:** `MiniWinrar.sln` (`zlib`, `MiniWinrar`).
- **Completion Criteria:** Build 4 cấu hình thành công.
- **Priority:** High
- **Action Weight:** 15%
- **Dependencies:** ACT-04
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-10, CHK-11
- **Related Checkpoints:** CP-02
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-06 — Thu thập metadata file

- **Related Object:** OBJ-03
- **Objective:** Lấy atime / ctime / mtime (ms), path, type, size.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Đọc metadata trước khi mở file; bỏ qua link.
- **Implementation Approach:** `MiniWinrar/bricks/win32fs`.
- **Expected Result:** Metadata đầy đủ cho mỗi entry.
- **Completion Criteria:** Thời gian khớp đến ms.
- **Priority:** High
- **Action Weight:** 18%
- **Dependencies:** ACT-05
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-12, CHK-13
- **Related Checkpoints:** CP-03
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-07 — Pipeline nén + Session Key + mã hóa chunk

- **Related Object:** OBJ-03
- **Objective:** Nén, sinh Session Key, wrap RSA-OAEP, mã hóa chunk.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Session Key 64 byte mới cho mỗi file; nén "solid"; chunk 1 MiB Encrypt-then-MAC.
- **Implementation Approach:** `MiniWinrar/core` (Encryptor), `MiniWinrar/bricks/zlib`, `MiniWinrar/bricks/cng`.
- **Expected Result:** Content mã hóa đúng đặc tả.
- **Completion Criteria:** Round-trip đúng với file 0 byte và nhiều chunk.
- **Priority:** Critical
- **Action Weight:** 49%
- **Dependencies:** ACT-05, ACT-02
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-14, CHK-15, CHK-16
- **Related Checkpoints:** CP-08
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-08 — Serialize Header / Entry record và lệnh `encrypt`

- **Related Object:** OBJ-03
- **Objective:** Ghi file `.mwr` hoàn chỉnh.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Ghi little-endian; ghi `.tmp` rồi đổi tên.
- **Implementation Approach:** `MiniWinrar/core` (FileFormat), `MiniWinrar/app/main.cpp`.
- **Expected Result:** Lệnh `MiniWinrar encrypt` chạy đầu cuối.
- **Completion Criteria:** Header khớp đặc tả; lỗi không để lại file dở.
- **Priority:** High
- **Action Weight:** 18%
- **Dependencies:** ACT-06, ACT-07
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-17, CHK-18
- **Related Checkpoints:** CP-04
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-09 — Đọc Header và khôi phục Session Key

- **Related Object:** OBJ-04
- **Objective:** Parse Header, chọn Private Key theo Key ID, RSA-OAEP decrypt.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Kiểm signature, version, thuật toán; tra key.
- **Implementation Approach:** `MiniWinrar/core` (FileFormat, Decryptor).
- **Expected Result:** Session Key 64 byte.
- **Completion Criteria:** Sai key / sai header báo lỗi rõ.
- **Priority:** Critical
- **Action Weight:** 32%
- **Dependencies:** ACT-02, ACT-04
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-19, CHK-20
- **Related Checkpoints:** CP-06
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-10 — Giải mã Content, giải nén, khôi phục file

- **Related Object:** OBJ-04
- **Objective:** Kiểm MAC, giải mã, giải nén, ghi an toàn, đặt lại metadata.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Kiểm MAC trước khi giải mã; ghi vào staging; chống path traversal.
- **Implementation Approach:** `MiniWinrar/core` (Decryptor).
- **Expected Result:** File / thư mục gốc được khôi phục.
- **Completion Criteria:** Round-trip đúng; file sửa / cắt cụt bị từ chối.
- **Priority:** Critical
- **Action Weight:** 56%
- **Dependencies:** ACT-09
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-21, CHK-22, CHK-23
- **Related Checkpoints:** CP-05, CP-06, CP-07
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-11 — Lệnh `info` / `decrypt` và xử lý lỗi

- **Related Object:** OBJ-04
- **Objective:** Giao diện dòng lệnh hoàn chỉnh.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Help, mã thoát theo loại lỗi.
- **Implementation Approach:** `MiniWinrar/app/main.cpp`, `MiniWinrar/core/Error`.
- **Expected Result:** Thông báo lỗi rõ, mã thoát đúng.
- **Completion Criteria:** Mỗi loại lỗi có thông báo và mã thoát.
- **Priority:** Medium
- **Action Weight:** 12%
- **Dependencies:** ACT-10
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-24
- **Related Checkpoints:** CP-06
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-12 — Xác minh thủ công đầu cuối

- **Related Object:** OBJ-05
- **Objective:** Chạy kịch bản thật mã hóa → giải mã.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** Round-trip, file bị sửa, đường dẫn độc hại, nhiều bản build.
- **Implementation Approach:** Ma trận 57 kiểm tra × 4 cấu hình.
- **Expected Result:** `VERIFICATION_LOG.md` có kết quả.
- **Completion Criteria:** Mọi kiểm tra đạt, log có output thật.
- **Priority:** High
- **Action Weight:** 70%
- **Dependencies:** ACT-08, ACT-11
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-25, CHK-26
- **Related Checkpoints:** CP-05, CP-06
- **Action Progress:** 100%
- **Status:** Completed

#### ACT-13 — Viết README và tài liệu

- **Related Object:** OBJ-05
- **Objective:** Hướng dẫn build và sử dụng.
- **Current Situation:** Đã hoàn thành trong `MiniWinrar`.
- **Required Work:** README, đặc tả, lý do thiết kế, UML, thuật ngữ.
- **Implementation Approach:** `README.md`, `docs/`, `STEPS.md`.
- **Expected Result:** `README.md` và `docs/`.
- **Completion Criteria:** Bản copy sạch build và chạy được.
- **Priority:** Medium
- **Action Weight:** 30%
- **Dependencies:** ACT-08, ACT-11
- **Blocking Conditions:** Không áp dụng
- **Related Checklist:** CHK-27
- **Related Checkpoints:** CP-09
- **Action Progress:** 100%
- **Status:** Completed

### 5.3. Action Dependency Mapping

| Action ID | Depends On Action ID | Dependency Description | Blocking Condition | Resolution Criteria | Status |
| --- | --- | --- | --- | --- | --- |
| ACT-02 | ACT-01 | Đặc tả cần thuật toán đã chốt | ACT-01 chưa Completed | ACT-01 Completed | Resolved |
| ACT-03 | ACT-02 | Định nghĩa Key ID và định dạng key nằm trong đặc tả | ACT-02 chưa Completed | CP-01 Passed | Resolved |
| ACT-04 | ACT-03 | Cần keystore đã tạo key | ACT-03 chưa Completed | ACT-03 Completed | Resolved |
| ACT-05 | ACT-04 | Cần Public Key export để import (DEP-06) | Chưa có file `.pub.pem` | ACT-04 Completed | Resolved |
| ACT-06 | ACT-05 | Cần project C++ build được | ACT-05 chưa Completed | ACT-05 Completed | Resolved |
| ACT-07 | ACT-05 | Cần zlib và Windows CNG đã link | ACT-05 chưa Completed | ACT-05 Completed | Resolved |
| ACT-07 | ACT-02 | Cần quy tắc chunk / IV / MAC | ACT-02 chưa Completed | CP-01 Passed | Resolved |
| ACT-08 | ACT-06 | Cần Metadata để build Metadata block | ACT-06 chưa Completed | ACT-06 Completed | Resolved |
| ACT-08 | ACT-07 | Cần pipeline mã hóa | ACT-07 chưa Completed | ACT-07 Completed | Resolved |
| ACT-09 | ACT-02 | Parser theo đặc tả | ACT-02 chưa Completed | CP-01 Passed | Resolved |
| ACT-09 | ACT-04 | Cần tra Private Key theo Key ID | ACT-04 chưa Completed | ACT-04 Completed | Resolved |
| ACT-10 | ACT-09 | Cần Header và Session Key | ACT-09 chưa Completed | ACT-09 Completed | Resolved |
| ACT-11 | ACT-10 | CLI bọc pipeline decrypt | ACT-10 chưa Completed | ACT-10 Completed | Resolved |
| ACT-12 | ACT-08 | Cần `MiniWinrar encrypt` | ACT-08 chưa Completed | ACT-08 Completed | Resolved |
| ACT-12 | ACT-11 | Cần `MiniWinrar decrypt` | ACT-11 chưa Completed | ACT-11 Completed | Resolved |
| ACT-13 | ACT-08 | README mô tả lệnh encrypt | ACT-08 chưa Completed | ACT-08 Completed | Resolved |
| ACT-13 | ACT-11 | README mô tả lệnh decrypt | ACT-11 chưa Completed | ACT-11 Completed | Resolved |

**Thứ tự thực hiện khuyến nghị:** ACT-01 → ACT-02 → ACT-03 → ACT-04 → ACT-05 → (ACT-06 ∥ ACT-07) → ACT-08 → ACT-09 → ACT-10 → ACT-11 → ACT-12 → ACT-13.

---

## 6. Execution Checklist

### 6.1. Checklist Inventory

| Checklist ID | Action ID | Task Description | Completion Criteria | Weight | Status | Evidence |
| --- | --- | --- | --- | --- | --- | --- |
| CHK-01 | ACT-01 | Chốt bộ thuật toán và tham số | Có giá trị cụ thể cho key, IV, MAC, hash, chunk size | 2% | Completed | `docs/vi/FORMAT_SPEC.md`; `docs/vi/DESIGN_RATIONALE.md` |
| CHK-02 | ACT-01 | Chốt toolchain và thư viện | Visual Studio 2022 (v143), C++14, zlib 1.3.1, Windows CNG | 2% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-09) |
| CHK-03 | ACT-02 | Đặc tả Header byte-level | Đủ trường với offset / size / kiểu | 4% | Completed | `docs/vi/FORMAT_SPEC.md` §3 |
| CHK-04 | ACT-02 | Đặc tả Content: chunk, Entry record, isFinal | Có bảng Chunk, Entry record, công thức MAC | 4% | Completed | `docs/vi/FORMAT_SPEC.md` §4 |
| CHK-05 | ACT-02 | Đặc tả key file và Key ID | Có định dạng PEM và công thức Key ID | 2% | Completed | `docs/vi/FORMAT_SPEC.md` §5 |
| CHK-06 | ACT-03 | Cặp key RSA-3072 lưu dạng PEM | Có `public.pem`, `private.pem`, `key.info` | 2% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-02) |
| CHK-07 | ACT-03 | Lệnh `keygen` sinh Key ID | 2 lần `keygen` cho 2 ID khác nhau | 5% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-02) |
| CHK-08 | ACT-04 | Lệnh `keys list` / `keys delete` / tra Private Key theo ID | list đúng; delete đúng thư mục | 3% | Completed | `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §15 |
| CHK-09 | ACT-04 | Lệnh `keys export` / `keys import` (chỉ Public Key) | File export không chứa private key | 2% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-02) |
| CHK-10 | ACT-05 | `MiniWinrar.sln` với project `zlib`, `MiniWinrar` | Build x64 / x86 Release thành công | 3% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-09) |
| CHK-11 | ACT-05 | Tra Public Key theo Key ID khi mã hóa | Mã hóa được bằng kho chỉ có Public Key | 3% | Completed | `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §16 |
| CHK-12 | ACT-06 | Lấy atime / ctime / mtime dạng Unix ms | Khớp thời gian của file (≤ 1 ms) | 5% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-03), §19 |
| CHK-13 | ACT-06 | Lấy path, type, extension, size | Khớp thông tin file gốc | 2% | Completed | `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §15 |
| CHK-14 | ACT-07 | Nén raw DEFLATE streaming | File 0 byte và lớn hơn 1 MiB round-trip đúng | 5% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-05) |
| CHK-15 | ACT-07 | Sinh Session Key 64 byte (CSPRNG) và wrap RSA-OAEP-SHA256 | EncSessionKey 384 byte, mỗi lần khác nhau | 5% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-08) |
| CHK-16 | ACT-07 | Mã hóa chunk AES-256-CBC + HMAC-SHA256, isFinal, xóa key | File lớn sinh nhiều chunk; sửa chunk bị phát hiện | 9% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-06, CP-07) |
| CHK-17 | ACT-08 | Serialize little-endian Header và Entry record | Byte Header khớp đặc tả | 4% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-04) |
| CHK-18 | ACT-08 | Lệnh `encrypt`, ghi `.tmp` rồi đổi tên | Tạo `.mwr`; lỗi không để lại file dở | 3% | Completed | `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §16 |
| CHK-19 | ACT-09 | Parse và kiểm tra Header | `info` in đúng; sai signature / version bị từ chối | 4% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-04, CP-06) |
| CHK-20 | ACT-09 | Tìm Private Key theo Key ID, giải mã Session Key | Đúng key giải mã được; thiếu key báo lỗi | 4% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-06) |
| CHK-21 | ACT-10 | Kiểm MAC và giải mã từng chunk, kiểm thứ tự / final | File sửa / cắt cụt bị từ chối | 7% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-05, CP-06) |
| CHK-22 | ACT-10 | Đọc Entry record và giải nén | Nội dung đủ và đúng | 4% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-05) |
| CHK-23 | ACT-10 | Ghi file an toàn và khôi phục thời gian (mtime, atime) | Không ghi ra ngoài thư mục đích; thời gian khớp | 3% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-06, CP-07) |
| CHK-24 | ACT-11 | Lệnh `info` / `decrypt`, help, mã thoát | Mỗi loại lỗi có thông báo và mã thoát | 3% | Completed | `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §16 |
| CHK-25 | ACT-12 | Xác minh round-trip với file mẫu | Nội dung giống hệt | 4% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-05) |
| CHK-26 | ACT-12 | Xác minh kịch bản lỗi | Mọi kịch bản bị từ chối, không có file ra | 3% | Completed | `docs/vi/VERIFICATION_LOG.md` §17 (CP-06) |
| CHK-27 | ACT-13 | README và tài liệu | Đủ build, sử dụng, giới hạn; tên khớp code | 3% | Completed | `README.md`; `docs/vi/VERIFICATION_LOG.md` §17 (CP-09) |

### 6.2. Checklist Details

#### CHK-01 — Chốt bộ thuật toán và tham số

- **Related Action:** ACT-01
- **Related Object:** OBJ-01
- **Work Description:** Chốt bộ thuật toán và tham số.
- **Completion Criteria:** Có giá trị cụ thể cho key, IV, MAC, hash, chunk size.
- **Expected Result:** Có giá trị cụ thể cho key, IV, MAC, hash, chunk size.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 2%
- **Status:** Completed
- **Evidence:** `docs/vi/FORMAT_SPEC.md`; `docs/vi/DESIGN_RATIONALE.md`
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-02 — Chốt toolchain và thư viện

- **Related Action:** ACT-01
- **Related Object:** OBJ-01
- **Work Description:** Chốt toolchain và thư viện.
- **Completion Criteria:** Visual Studio 2022 (v143), C++14, zlib 1.3.1, Windows CNG.
- **Expected Result:** Visual Studio 2022 (v143), C++14, zlib 1.3.1, Windows CNG.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 2%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-09)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-03 — Đặc tả Header byte-level

- **Related Action:** ACT-02
- **Related Object:** OBJ-01
- **Work Description:** Đặc tả Header byte-level.
- **Completion Criteria:** Đủ trường với offset / size / kiểu.
- **Expected Result:** Đủ trường với offset / size / kiểu.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 4%
- **Status:** Completed
- **Evidence:** `docs/vi/FORMAT_SPEC.md` §3
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-04 — Đặc tả Content: chunk, Entry record, isFinal

- **Related Action:** ACT-02
- **Related Object:** OBJ-01
- **Work Description:** Đặc tả Content: chunk, Entry record, isFinal.
- **Completion Criteria:** Có bảng Chunk, Entry record, công thức MAC.
- **Expected Result:** Có bảng Chunk, Entry record, công thức MAC.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 4%
- **Status:** Completed
- **Evidence:** `docs/vi/FORMAT_SPEC.md` §4
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-05 — Đặc tả key file và Key ID

- **Related Action:** ACT-02
- **Related Object:** OBJ-01
- **Work Description:** Đặc tả key file và Key ID.
- **Completion Criteria:** Có định dạng PEM và công thức Key ID.
- **Expected Result:** Có định dạng PEM và công thức Key ID.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 2%
- **Status:** Completed
- **Evidence:** `docs/vi/FORMAT_SPEC.md` §5
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-06 — Cặp key RSA-3072 lưu dạng PEM

- **Related Action:** ACT-03
- **Related Object:** OBJ-02
- **Work Description:** Cặp key RSA-3072 lưu dạng PEM.
- **Completion Criteria:** Có `public.pem`, `private.pem`, `key.info`.
- **Expected Result:** Có `public.pem`, `private.pem`, `key.info`.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 2%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-02)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-07 — Lệnh `keygen` sinh Key ID

- **Related Action:** ACT-03
- **Related Object:** OBJ-02
- **Work Description:** Lệnh `keygen` sinh Key ID.
- **Completion Criteria:** 2 lần `keygen` cho 2 ID khác nhau.
- **Expected Result:** 2 lần `keygen` cho 2 ID khác nhau.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 5%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-02)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-08 — Lệnh `keys list` / `keys delete` / tra Private Key theo ID

- **Related Action:** ACT-04
- **Related Object:** OBJ-02
- **Work Description:** Lệnh `keys list` / `keys delete` / tra Private Key theo ID.
- **Completion Criteria:** list đúng; delete đúng thư mục.
- **Expected Result:** list đúng; delete đúng thư mục.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §15
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-09 — Lệnh `keys export` / `keys import` (chỉ Public Key)

- **Related Action:** ACT-04
- **Related Object:** OBJ-02
- **Work Description:** Lệnh `keys export` / `keys import` (chỉ Public Key).
- **Completion Criteria:** File export không chứa private key.
- **Expected Result:** File export không chứa private key.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 2%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-02)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-10 — `MiniWinrar.sln` với project `zlib`, `MiniWinrar`

- **Related Action:** ACT-05
- **Related Object:** OBJ-03
- **Work Description:** `MiniWinrar.sln` với project `zlib`, `MiniWinrar`.
- **Completion Criteria:** Build x64 / x86 Release thành công.
- **Expected Result:** Build x64 / x86 Release thành công.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-09)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-11 — Tra Public Key theo Key ID khi mã hóa

- **Related Action:** ACT-05
- **Related Object:** OBJ-03
- **Work Description:** Tra Public Key theo Key ID khi mã hóa.
- **Completion Criteria:** Mã hóa được bằng kho chỉ có Public Key.
- **Expected Result:** Mã hóa được bằng kho chỉ có Public Key.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §16
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-12 — Lấy atime / ctime / mtime dạng Unix ms

- **Related Action:** ACT-06
- **Related Object:** OBJ-03
- **Work Description:** Lấy atime / ctime / mtime dạng Unix ms.
- **Completion Criteria:** Khớp thời gian của file (≤ 1 ms).
- **Expected Result:** Khớp thời gian của file (≤ 1 ms).
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 5%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-03), §19
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-13 — Lấy path, type, extension, size

- **Related Action:** ACT-06
- **Related Object:** OBJ-03
- **Work Description:** Lấy path, type, extension, size.
- **Completion Criteria:** Khớp thông tin file gốc.
- **Expected Result:** Khớp thông tin file gốc.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 2%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §15
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-14 — Nén raw DEFLATE streaming

- **Related Action:** ACT-07
- **Related Object:** OBJ-03
- **Work Description:** Nén raw DEFLATE streaming.
- **Completion Criteria:** File 0 byte và lớn hơn 1 MiB round-trip đúng.
- **Expected Result:** File 0 byte và lớn hơn 1 MiB round-trip đúng.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 5%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-05)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-15 — Sinh Session Key 64 byte (CSPRNG) và wrap RSA-OAEP-SHA256

- **Related Action:** ACT-07
- **Related Object:** OBJ-03
- **Work Description:** Sinh Session Key 64 byte (CSPRNG) và wrap RSA-OAEP-SHA256.
- **Completion Criteria:** EncSessionKey 384 byte, mỗi lần khác nhau.
- **Expected Result:** EncSessionKey 384 byte, mỗi lần khác nhau.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 5%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-08)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-16 — Mã hóa chunk AES-256-CBC + HMAC-SHA256, isFinal, xóa key

- **Related Action:** ACT-07
- **Related Object:** OBJ-03
- **Work Description:** Mã hóa chunk AES-256-CBC + HMAC-SHA256, isFinal, xóa key.
- **Completion Criteria:** File lớn sinh nhiều chunk; sửa chunk bị phát hiện.
- **Expected Result:** File lớn sinh nhiều chunk; sửa chunk bị phát hiện.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 9%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-06, CP-07)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-17 — Serialize little-endian Header và Entry record

- **Related Action:** ACT-08
- **Related Object:** OBJ-03
- **Work Description:** Serialize little-endian Header và Entry record.
- **Completion Criteria:** Byte Header khớp đặc tả.
- **Expected Result:** Byte Header khớp đặc tả.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 4%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-04)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-18 — Lệnh `encrypt`, ghi `.tmp` rồi đổi tên

- **Related Action:** ACT-08
- **Related Object:** OBJ-03
- **Work Description:** Lệnh `encrypt`, ghi `.tmp` rồi đổi tên.
- **Completion Criteria:** Tạo `.mwr`; lỗi không để lại file dở.
- **Expected Result:** Tạo `.mwr`; lỗi không để lại file dở.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §16
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-19 — Parse và kiểm tra Header

- **Related Action:** ACT-09
- **Related Object:** OBJ-04
- **Work Description:** Parse và kiểm tra Header.
- **Completion Criteria:** `info` in đúng; sai signature / version bị từ chối.
- **Expected Result:** `info` in đúng; sai signature / version bị từ chối.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 4%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-04, CP-06)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-20 — Tìm Private Key theo Key ID, giải mã Session Key

- **Related Action:** ACT-09
- **Related Object:** OBJ-04
- **Work Description:** Tìm Private Key theo Key ID, giải mã Session Key.
- **Completion Criteria:** Đúng key giải mã được; thiếu key báo lỗi.
- **Expected Result:** Đúng key giải mã được; thiếu key báo lỗi.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 4%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-06)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-21 — Kiểm MAC và giải mã từng chunk, kiểm thứ tự / final

- **Related Action:** ACT-10
- **Related Object:** OBJ-04
- **Work Description:** Kiểm MAC và giải mã từng chunk, kiểm thứ tự / final.
- **Completion Criteria:** File sửa / cắt cụt bị từ chối.
- **Expected Result:** File sửa / cắt cụt bị từ chối.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 7%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-05, CP-06)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-22 — Đọc Entry record và giải nén

- **Related Action:** ACT-10
- **Related Object:** OBJ-04
- **Work Description:** Đọc Entry record và giải nén.
- **Completion Criteria:** Nội dung đủ và đúng.
- **Expected Result:** Nội dung đủ và đúng.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 4%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-05)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-23 — Ghi file an toàn và khôi phục thời gian (mtime, atime)

- **Related Action:** ACT-10
- **Related Object:** OBJ-04
- **Work Description:** Ghi file an toàn và khôi phục thời gian (mtime, atime).
- **Completion Criteria:** Không ghi ra ngoài thư mục đích; thời gian khớp.
- **Expected Result:** Không ghi ra ngoài thư mục đích; thời gian khớp.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-06, CP-07)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-24 — Lệnh `info` / `decrypt`, help, mã thoát

- **Related Action:** ACT-11
- **Related Object:** OBJ-04
- **Work Description:** Lệnh `info` / `decrypt`, help, mã thoát.
- **Completion Criteria:** Mỗi loại lỗi có thông báo và mã thoát.
- **Expected Result:** Mỗi loại lỗi có thông báo và mã thoát.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17; `docs/vi/VERIFICATION_LOG.md` §16
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-25 — Xác minh round-trip với file mẫu

- **Related Action:** ACT-12
- **Related Object:** OBJ-05
- **Work Description:** Xác minh round-trip với file mẫu.
- **Completion Criteria:** Nội dung giống hệt.
- **Expected Result:** Nội dung giống hệt.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 4%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-05)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-26 — Xác minh kịch bản lỗi

- **Related Action:** ACT-12
- **Related Object:** OBJ-05
- **Work Description:** Xác minh kịch bản lỗi.
- **Completion Criteria:** Mọi kịch bản bị từ chối, không có file ra.
- **Expected Result:** Mọi kịch bản bị từ chối, không có file ra.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17 (CP-06)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

#### CHK-27 — README và tài liệu

- **Related Action:** ACT-13
- **Related Object:** OBJ-05
- **Work Description:** README và tài liệu.
- **Completion Criteria:** Đủ build, sử dụng, giới hạn; tên khớp code.
- **Expected Result:** Đủ build, sử dụng, giới hạn; tên khớp code.
- **Actual Result:** Đạt Completion Criteria (xem Evidence)
- **Weight:** 3%
- **Status:** Completed
- **Evidence:** `README.md`; `docs/vi/VERIFICATION_LOG.md` §17 (CP-09)
- **Completion Date:** 2026-12-05
- **Blocker:** Không áp dụng

### 6.3. Checklist Weight Distribution

| Checklist ID | Action ID | Weight | Completion Contribution | Status |
| --- | --- | --- | --- | --- |
| CHK-01 | ACT-01 | 2% | 2% | Completed |
| CHK-02 | ACT-01 | 2% | 2% | Completed |
| CHK-03 | ACT-02 | 4% | 4% | Completed |
| CHK-04 | ACT-02 | 4% | 4% | Completed |
| CHK-05 | ACT-02 | 2% | 2% | Completed |
| CHK-06 | ACT-03 | 2% | 2% | Completed |
| CHK-07 | ACT-03 | 5% | 5% | Completed |
| CHK-08 | ACT-04 | 3% | 3% | Completed |
| CHK-09 | ACT-04 | 2% | 2% | Completed |
| CHK-10 | ACT-05 | 3% | 3% | Completed |
| CHK-11 | ACT-05 | 3% | 3% | Completed |
| CHK-12 | ACT-06 | 5% | 5% | Completed |
| CHK-13 | ACT-06 | 2% | 2% | Completed |
| CHK-14 | ACT-07 | 5% | 5% | Completed |
| CHK-15 | ACT-07 | 5% | 5% | Completed |
| CHK-16 | ACT-07 | 9% | 9% | Completed |
| CHK-17 | ACT-08 | 4% | 4% | Completed |
| CHK-18 | ACT-08 | 3% | 3% | Completed |
| CHK-19 | ACT-09 | 4% | 4% | Completed |
| CHK-20 | ACT-09 | 4% | 4% | Completed |
| CHK-21 | ACT-10 | 7% | 7% | Completed |
| CHK-22 | ACT-10 | 4% | 4% | Completed |
| CHK-23 | ACT-10 | 3% | 3% | Completed |
| CHK-24 | ACT-11 | 3% | 3% | Completed |
| CHK-25 | ACT-12 | 4% | 4% | Completed |
| CHK-26 | ACT-12 | 3% | 3% | Completed |
| CHK-27 | ACT-13 | 3% | 3% | Completed |
| **TOTAL** |  | **100%** | **100%** |  |

---

## 7. Validation Checkpoints

### 7.1. Checkpoint Inventory

| Checkpoint ID | Object ID | Action ID | Validation Criteria | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |
| CP-01 | OBJ-01 | ACT-02 | Đặc tả đủ mọi trường đề bài yêu cầu | Không thiếu trường | Mọi trường có trong FORMAT_SPEC và `MiniWinrar info` | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| CP-02 | OBJ-02 | ACT-04 | Mỗi cặp key một ID; ID tính lại được từ Public Key | ID khác nhau giữa các cặp, giữ nguyên sau export / import | SHA-256(SPKI) 16 byte đầu khớp; import giữ nguyên ID | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| CP-03 | OBJ-03 | ACT-06 | Unix ms, sai số ≤ 1 ms | Khớp hệ điều hành | atime, mtime khớp đúng ms | `docs/vi/VERIFICATION_LOG.md` §17, §19 | Passed |
| CP-04 | OBJ-03 | ACT-08 | `MINIWRAR`, version 2, đúng Key ID | Header khớp FORMAT_SPEC | Version 2, HeaderSize 434, EncSessionKeyLen 384 | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| CP-05 | OBJ-04 | ACT-10 | Giải mã ra giống hệt bản gốc | Mọi file mẫu và thư mục giống hệt | 57/57 trên 4 bản build | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| CP-06 | OBJ-04 | ACT-10 | Sai key, bị sửa, cắt cụt, đường dẫn độc hại đều bị từ chối | Báo lỗi, không có file ra | Bị từ chối đúng mã thoát | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| CP-07 | OBJ-04 | ACT-10 | mtime, atime bằng metadata | Khớp | Khớp đúng ms với file 3 chunk; thời gian tạo và thuộc tính không còn được khôi phục (CHG-33) | `docs/vi/VERIFICATION_LOG.md` §17, §19 | Passed |
| CP-08 | OBJ-03 | ACT-07 | Mã hóa 2 lần cho EncSessionKey khác nhau | Khác nhau | Khác nhau | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |
| CP-09 | OBJ-05 | ACT-13 | Copy sạch build và round-trip được | Thành công | Build x64 / x86; thư mục mẫu giống hệt | `docs/vi/VERIFICATION_LOG.md` §17 | Passed |

### 7.2. Checkpoint Details

#### CP-01 — Đặc tả định dạng đầy đủ

- **Related Object:** OBJ-01
- **Related Action:** ACT-02
- **Validation Objective:** Đặc tả định dạng đầy đủ.
- **Validation Criteria:** Đặc tả đủ mọi trường đề bài yêu cầu.
- **Expected Result:** Không thiếu trường.
- **Actual Result:** Mọi trường có trong FORMAT_SPEC và `MiniWinrar info`.
- **Validation Method:** Đối chiếu đề bài với `docs/vi/FORMAT_SPEC.md`.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-02 — Key ID ổn định và duy nhất

- **Related Object:** OBJ-02
- **Related Action:** ACT-04
- **Validation Objective:** Key ID ổn định và duy nhất.
- **Validation Criteria:** Mỗi cặp key một ID; ID tính lại được từ Public Key.
- **Expected Result:** ID khác nhau giữa các cặp, giữ nguyên sau export / import.
- **Actual Result:** SHA-256(SPKI) 16 byte đầu khớp; import giữ nguyên ID.
- **Validation Method:** Chạy `keygen`, `keys export/import`, tính lại bằng Python.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-03 — Thời gian metadata đúng

- **Related Object:** OBJ-03
- **Related Action:** ACT-06
- **Validation Objective:** Thời gian metadata đúng.
- **Validation Criteria:** Unix ms, sai số ≤ 1 ms.
- **Expected Result:** Khớp hệ điều hành.
- **Actual Result:** atime, mtime khớp đúng ms (birthtime không còn được lưu, CHG-33).
- **Validation Method:** So `os.stat` với `MiniWinrar info --verbose`.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-04 — Cấu trúc nhị phân đúng đặc tả

- **Related Object:** OBJ-03
- **Related Action:** ACT-08
- **Validation Objective:** Cấu trúc nhị phân đúng đặc tả.
- **Validation Criteria:** `MINIWRAR`, version 2, đúng Key ID.
- **Expected Result:** Header khớp FORMAT_SPEC.
- **Actual Result:** Version 2, HeaderSize 434, EncSessionKeyLen 384.
- **Validation Method:** Đọc byte Header.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-05 — Round-trip giữ nguyên nội dung

- **Related Object:** OBJ-04
- **Related Action:** ACT-10
- **Validation Objective:** Round-trip giữ nguyên nội dung.
- **Validation Criteria:** Giải mã ra giống hệt bản gốc.
- **Expected Result:** Mọi file mẫu và thư mục giống hệt.
- **Actual Result:** 57/57 trên 4 bản build.
- **Validation Method:** Ma trận mã hóa → giải mã.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-06 — Từ chối dữ liệu sai

- **Related Object:** OBJ-04
- **Related Action:** ACT-10
- **Validation Objective:** Từ chối dữ liệu sai.
- **Validation Criteria:** Sai key, bị sửa, cắt cụt, đường dẫn độc hại đều bị từ chối.
- **Expected Result:** Báo lỗi, không có file ra.
- **Actual Result:** Bị từ chối đúng mã thoát.
- **Validation Method:** Ma trận tamper và path.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-07 — Metadata được khôi phục

- **Related Object:** OBJ-04
- **Related Action:** ACT-10
- **Validation Objective:** Metadata được khôi phục.
- **Validation Criteria:** mtime, atime bằng metadata.
- **Expected Result:** Khớp.
- **Actual Result:** Khớp đúng ms với file 3 chunk.
- **Validation Method:** `os.stat` file khôi phục.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-08 — Mỗi file một Session Key

- **Related Object:** OBJ-03
- **Related Action:** ACT-07
- **Validation Objective:** Mỗi file một Session Key.
- **Validation Criteria:** Mã hóa 2 lần cho EncSessionKey khác nhau.
- **Expected Result:** Khác nhau.
- **Actual Result:** Khác nhau.
- **Validation Method:** So byte hai file `.mwr`.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

#### CP-09 — Build và chạy lại từ bản sạch

- **Related Object:** OBJ-05
- **Related Action:** ACT-13
- **Validation Objective:** Build và chạy lại từ bản sạch.
- **Validation Criteria:** Copy sạch build và round-trip được.
- **Expected Result:** Thành công.
- **Actual Result:** Build x64 / x86; thư mục mẫu giống hệt.
- **Validation Method:** Copy, MSBuild, encrypt, decrypt.
- **Evidence Required:** Output thật ghi trong `VERIFICATION_LOG.md`.
- **Evidence Obtained:** `docs/vi/VERIFICATION_LOG.md` §17
- **Validation Date:** 2026-12-05
- **Status:** Passed
- **Failure Description:** Không áp dụng
- **Corrective Action:** Không áp dụng

### 7.3. Checkpoint Summary

| Checkpoint Status | Count |
| --- | --- |
| Pending | 0 |
| Passed | 9 |
| Failed | 0 |
| Blocked | 0 |
| Total | 9 |

Tất cả 9 Checkpoint đều là **Mandatory Checkpoint**.

### 7.4. Failed and Blocked Checkpoints

| Checkpoint ID | Status | Issue Description | Impact | Corrective Action ID | Resolution Criteria |
| --- | --- | --- | --- | --- | --- |
| Không áp dụng | Không áp dụng | Chưa có Checkpoint Failed hoặc Blocked | Không áp dụng | Không áp dụng | Không áp dụng |

---

## 8. Dependency Management

### 8.1. Dependency Registry

| Dependency ID | Description | Dependency Type | Source Component | Target Component | Blocking Status | Owner | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |
| DEP-01 | Windows CNG | External | OBJ-02, OBJ-03, OBJ-04 | Windows SDK | Blocking | Chưa có thông tin | Resolved |
| DEP-02 | zlib 1.3.1 | External | OBJ-03, OBJ-04 | project `zlib` | Blocking | Chưa có thông tin | Resolved |
| DEP-03 | (Đã loại theo CHG-30) | External | OBJ-05 | Không áp dụng | Non-blocking | Chưa có thông tin | Resolved |
| DEP-04 | Visual Studio 2022 (workload C++) | Technical | OBJ-02, OBJ-03, OBJ-04 | Toolchain | Blocking | Chưa có thông tin | Resolved |
| DEP-05 | Đặc tả định dạng | Internal | ACT-07, ACT-08, ACT-09, ACT-10 | OBJ-01 | Blocking | Chưa có thông tin | Resolved |
| DEP-06 | Cặp key trong keystore | Internal | ACT-05, ACT-12 | ACT-04 | Blocking | Chưa có thông tin | Resolved |

### 8.2. Dependency Impact Analysis

| Dependency ID | Impact if Unresolved | Affected Objects | Affected Actions | Schedule Impact | Resolution Plan |
| --- | --- | --- | --- | --- | --- |
| DEP-01 | Không build được phần mật mã | OBJ-02, OBJ-03, OBJ-04 | ACT-03, ACT-07, ACT-10 | Chưa có thông tin | Dùng Windows SDK đi kèm Visual Studio |
| DEP-02 | Không nén / giải nén được | OBJ-03, OBJ-04 | ACT-07, ACT-10 | Chưa có thông tin | Build project `zlib` |
| DEP-03 | Không còn | OBJ-05 | ACT-13 | Chưa có thông tin | Không áp dụng |
| DEP-04 | Không build được | OBJ-02, OBJ-03, OBJ-04 | ACT-05 | Chưa có thông tin | Cài workload "Desktop development with C++" |
| DEP-05 | Mã hóa và giải mã lệch định dạng | OBJ-03, OBJ-04 | ACT-07, ACT-10 | Chưa có thông tin | Hoàn thành ACT-02 trước |
| DEP-06 | Không có key để mã hóa | OBJ-03, OBJ-05 | ACT-05, ACT-12 | Chưa có thông tin | Hoàn thành ACT-03, ACT-04 |

### 8.3. Dependency Resolution Tracking

| Dependency ID | Required Resolution | Resolution Criteria | Actual Resolution | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| DEP-01 | Dùng Windows SDK đi kèm Visual Studio | Build / chạy được | Đã đáp ứng | `docs/vi/VERIFICATION_LOG.md` §17 | Resolved |
| DEP-02 | Build project `zlib` | Build / chạy được | Đã đáp ứng | `docs/vi/VERIFICATION_LOG.md` §17 | Resolved |
| DEP-03 | Không áp dụng | Build / chạy được | Đã loại khỏi task | `docs/vi/VERIFICATION_LOG.md` §17 | Resolved |
| DEP-04 | Cài workload "Desktop development with C++" | Build / chạy được | Đã đáp ứng | `docs/vi/VERIFICATION_LOG.md` §17 | Resolved |
| DEP-05 | Hoàn thành ACT-02 trước | Build / chạy được | Đã đáp ứng | `docs/vi/VERIFICATION_LOG.md` §17 | Resolved |
| DEP-06 | Hoàn thành ACT-03, ACT-04 | Build / chạy được | Đã đáp ứng | `docs/vi/VERIFICATION_LOG.md` §17 | Resolved |

---

## 9. Risk and Issue Management

### 9.1. Risk Registry

| Risk ID | Risk Description | Probability | Impact | Severity | Related Components | Mitigation Plan | Status |
| --- | --- | --- | --- | --- | --- | --- | --- |
| RSK-01 | Sai tham số RSA-OAEP làm không giải mã được file đã tạo | Unknown | High | High | ACT-07, ACT-09, CP-05 | Cố định OAEP-SHA256; giải mã chéo file cũ | Mitigated |
| RSK-02 | Sai byte order / offset do ghi struct trực tiếp | Unknown | High | High | ACT-08, ACT-09, CP-04 | Đọc / ghi từng trường little-endian | Mitigated |
| RSK-03 | ctime không khôi phục được | Unknown | Medium | Medium | ACT-06, ACT-10 | Lưu và hiển thị ctime; ghi trong README | Accepted |
| RSK-04 | Lặp IV hoặc dùng lại Session Key | Unknown | High | High | ACT-07 | Session Key mới mỗi file, IV ngẫu nhiên mỗi chunk | Mitigated |
| RSK-05 | Hết bộ nhớ với file lớn | Unknown | Medium | Medium | ACT-07, ACT-10 | Streaming chunk 1 MiB | Mitigated |
| RSK-06 | Private Key lưu không mã hóa trên đĩa | Unknown | High | Medium | ACT-03, ACT-04 | Keystore trong hồ sơ người dùng; chờ UR-03 | Open |
| RSK-07 | Path traversal khi khôi phục | Unknown | High | High | ACT-10 | Kiểm tra đường dẫn entry, ghi qua staging | Mitigated |
| RSK-08 | Lệch định dạng nén giữa ghi và đọc | Unknown | High | Medium | ACT-07, ACT-10 | Một codec cho cả hai chiều, ID trong Header | Mitigated |
| RSK-09 | Mất độ chính xác thời gian (100 ns → ms) | Unknown | Low | Low | ACT-06, CP-03 | Chấp nhận theo đề bài | Accepted |
| RSK-10 | (Đã loại) Rủi ro của thư viện mật mã bên thứ ba, đã thay bằng Windows CNG (CHG-19) | Unknown | Low | Low | DEP-01 | Không áp dụng | Closed |
| RSK-11 | Lỗi link khi tự cấu hình `.vcxproj` | Unknown | Medium | Medium | ACT-05, CHK-10 | Build đủ 4 cấu hình | Mitigated |
| RSK-12 | (Đã loại theo CHG-30) | Unknown | Low | Low | OBJ-05 | Không áp dụng | Closed |

### 9.2. Risk Assessment

#### RSK-01 — Sai tham số RSA-OAEP làm không giải mã được file đã tạo

- **Description:** Sai tham số RSA-OAEP làm không giải mã được file đã tạo.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** High
- **Severity:** High
- **Affected Objects:** OBJ-03, OBJ-04
- **Affected Actions:** ACT-07, ACT-09, CP-05
- **Preventive Measures:** Cố định OAEP-SHA256; giải mã chéo file cũ.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Mitigated
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17

#### RSK-02 — Sai byte order / offset do ghi struct trực tiếp

- **Description:** Sai byte order / offset do ghi struct trực tiếp.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** High
- **Severity:** High
- **Affected Objects:** OBJ-03, OBJ-04
- **Affected Actions:** ACT-08, ACT-09, CP-04
- **Preventive Measures:** Đọc / ghi từng trường little-endian.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Mitigated
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17

#### RSK-03 — ctime không khôi phục được

- **Description:** ctime không khôi phục được.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** Medium
- **Severity:** Medium
- **Affected Objects:** OBJ-04
- **Affected Actions:** ACT-06, ACT-10
- **Preventive Measures:** Lưu và hiển thị ctime; ghi trong README.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Accepted
- **Evidence:** Không áp dụng

#### RSK-04 — Lặp IV hoặc dùng lại Session Key

- **Description:** Lặp IV hoặc dùng lại Session Key.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** High
- **Severity:** High
- **Affected Objects:** OBJ-03
- **Affected Actions:** ACT-07
- **Preventive Measures:** Session Key mới mỗi file, IV ngẫu nhiên mỗi chunk.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Mitigated
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17

#### RSK-05 — Hết bộ nhớ với file lớn

- **Description:** Hết bộ nhớ với file lớn.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** Medium
- **Severity:** Medium
- **Affected Objects:** OBJ-03, OBJ-04
- **Affected Actions:** ACT-07, ACT-10
- **Preventive Measures:** Streaming chunk 1 MiB.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Mitigated
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17

#### RSK-06 — Private Key lưu không mã hóa trên đĩa

- **Description:** Private Key lưu không mã hóa trên đĩa.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** High
- **Severity:** Medium
- **Affected Objects:** OBJ-02
- **Affected Actions:** ACT-03, ACT-04
- **Preventive Measures:** Keystore trong hồ sơ người dùng; chờ UR-03.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Open
- **Evidence:** Chưa xác minh

#### RSK-07 — Path traversal khi khôi phục

- **Description:** Path traversal khi khôi phục.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** High
- **Severity:** High
- **Affected Objects:** OBJ-04
- **Affected Actions:** ACT-10
- **Preventive Measures:** Kiểm tra đường dẫn entry, ghi qua staging.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Mitigated
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17

#### RSK-08 — Lệch định dạng nén giữa ghi và đọc

- **Description:** Lệch định dạng nén giữa ghi và đọc.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** High
- **Severity:** Medium
- **Affected Objects:** OBJ-03, OBJ-04
- **Affected Actions:** ACT-07, ACT-10
- **Preventive Measures:** Một codec cho cả hai chiều, ID trong Header.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Mitigated
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17

#### RSK-09 — Mất độ chính xác thời gian (100 ns → ms)

- **Description:** Mất độ chính xác thời gian (100 ns → ms).
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** Low
- **Severity:** Low
- **Affected Objects:** OBJ-03
- **Affected Actions:** ACT-06, CP-03
- **Preventive Measures:** Chấp nhận theo đề bài.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Accepted
- **Evidence:** Không áp dụng

#### RSK-10 — (Đã loại) Rủi ro của thư viện mật mã bên thứ ba, đã thay bằng Windows CNG (CHG-19)

- **Description:** (Đã loại) Rủi ro của thư viện mật mã bên thứ ba, đã thay bằng Windows CNG (CHG-19).
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** Low
- **Severity:** Low
- **Affected Objects:** OBJ-03
- **Affected Actions:** DEP-01
- **Preventive Measures:** Không áp dụng.
- **Contingency Plan:** Không áp dụng
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Closed
- **Evidence:** Không áp dụng

#### RSK-11 — Lỗi link khi tự cấu hình `.vcxproj`

- **Description:** Lỗi link khi tự cấu hình `.vcxproj`.
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** Medium
- **Severity:** Medium
- **Affected Objects:** OBJ-03
- **Affected Actions:** ACT-05, CHK-10
- **Preventive Measures:** Build đủ 4 cấu hình.
- **Contingency Plan:** Chạy lại ma trận kiểm tra và sửa theo lỗi.
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Mitigated
- **Evidence:** `docs/vi/VERIFICATION_LOG.md` §17

#### RSK-12 — (Đã loại theo CHG-30)

- **Description:** (Đã loại theo CHG-30).
- **Cause:** Xem Description
- **Probability:** Chưa đủ dữ liệu để xác định
- **Impact:** Low
- **Severity:** Low
- **Affected Objects:** OBJ-05
- **Affected Actions:** OBJ-05
- **Preventive Measures:** Không áp dụng.
- **Contingency Plan:** Không áp dụng
- **Mitigation Owner:** Chưa có thông tin
- **Status:** Closed
- **Evidence:** Không áp dụng

### 9.3. Issue Registry

| Issue ID | Issue Description | Root Cause | Impact | Related Components | Resolution Action ID | Status |
| --- | --- | --- | --- | --- | --- | --- |
| ISS-01 | Lỗi link `LNK2019 mwr::EncryptFileW` | Macro `EncryptFile` của `windows.h` | Chặn build | OBJ-03, ACT-08 | ACT-08 (đổi tên hàm) | Resolved |
| ISS-02 | Giải mã `--overwrite` lỗi khi bản cũ có file ReadOnly (phát hiện ở phiên bản trước) | Xóa trực tiếp bản cũ | Không ghi đè được, nguy cơ mất bản cũ | OBJ-04, ACT-10 | ACT-10 (backup, move, xóa; có rollback) | Resolved |
| ISS-03 | Báo "Compressed data is truncated" với archive hợp lệ | Ngừng gọi `inflate` khi hết input dù zlib còn giữ dấu kết thúc | Archive hợp lệ bị từ chối | OBJ-04, ACT-10 | ACT-10 (CHG-23) | Resolved |

### 9.4. Blocker Registry

| Blocker ID | Blocker Description | Blocking Component | Affected Actions | Required Resolution | Owner | Status |
| --- | --- | --- | --- | --- | --- | --- |
| Không áp dụng | Chưa có Blocker thực tế; các phụ thuộc chặn tiềm năng được theo dõi tại DEP-01 → DEP-06 | Không áp dụng | Không áp dụng | Không áp dụng | Không áp dụng | Không áp dụng |

---

## 10. Progress Tracking

### 10.1. Overall Task Progress

| Metric | Value |
| --- | --- |
| Total Checklist Weight | 100% |
| Completed Checklist Weight | 100% |
| Completion Percentage | 100% |
| Remaining Percentage | 0% |
| Total Checklist Items | 27 |
| Completed Checklist Items | 27 |
| In Progress Checklist Items | 0 |
| Blocked Checklist Items | 0 |
| Failed Checklist Items | 0 |
| Task Status | In Progress |

**Formula:**

Completion Percentage = (Completed Checklist Weight / Total Checklist Weight) × 100

Remaining Percentage = 100% - Completion Percentage

### 10.2. Object Progress

| Object ID | Object Name | Total Action Weight | Completed Action Weight | Object Progress | Status |
| --- | --- | --- | --- | --- | --- |
| OBJ-01 | File Format & Crypto Specification | 100% | 100% | 100% | Completed |
| OBJ-02 | Key Management | 100% | 100% | 100% | Completed |
| OBJ-03 | Nén và mã hóa | 100% | 100% | 100% | Completed |
| OBJ-04 | Giải mã và giải nén | 100% | 100% | 100% | Completed |
| OBJ-05 | Integration & Documentation | 100% | 100% | 100% | Completed |

**Formula:**

Object Progress = (Sum of Action Weights of Completed Actions / Total Action Weight) × 100

### 10.3. Action Progress

| Action ID | Action Name | Total Checklist Weight | Completed Checklist Weight | Action Progress | Status |
| --- | --- | --- | --- | --- | --- |
| ACT-01 | Chọn thuật toán và thư viện | 100% | 100% | 100% | Completed |
| ACT-02 | Viết đặc tả định dạng `.mwr` | 100% | 100% | 100% | Completed |
| ACT-03 | Sinh cặp key có Key ID | 100% | 100% | 100% | Completed |
| ACT-04 | Quản lý keystore, export / import Public Key | 100% | 100% | 100% | Completed |
| ACT-05 | Tạo Solution, project và tra cứu Public Key | 100% | 100% | 100% | Completed |
| ACT-06 | Thu thập metadata file | 100% | 100% | 100% | Completed |
| ACT-07 | Pipeline nén + Session Key + mã hóa chunk | 100% | 100% | 100% | Completed |
| ACT-08 | Serialize Header / Entry record và lệnh `encrypt` | 100% | 100% | 100% | Completed |
| ACT-09 | Đọc Header và khôi phục Session Key | 100% | 100% | 100% | Completed |
| ACT-10 | Giải mã Content, giải nén, khôi phục file | 100% | 100% | 100% | Completed |
| ACT-11 | Lệnh `info` / `decrypt` và xử lý lỗi | 100% | 100% | 100% | Completed |
| ACT-12 | Xác minh thủ công đầu cuối | 100% | 100% | 100% | Completed |
| ACT-13 | Viết README và tài liệu | 100% | 100% | 100% | Completed |

**Formula:**

Action Progress = (Completed Checklist Weight within Action / Total Checklist Weight within Action) × 100

### 10.4. Checklist Progress

| Status | Count | Weight Contribution |
| --- | --- | --- |
| Not Started | 0 | 0% |
| In Progress | 0 | 0% |
| Blocked | 0 | 0% |
| Completed | 27 | 100% |
| Failed | 0 | 0% |
| Total | 27 | 100% |

### 10.5. Checkpoint Progress

| Status | Count | Percentage |
| --- | --- | --- |
| Pending | 0 | 0% |
| Passed | 9 | 100% |
| Failed | 0 | 0% |
| Blocked | 0 | 0% |
| Total | 9 | 100% |

### 10.6. Remaining Work

| Remaining ID | Related Object | Related Action | Outstanding Work | Reason | Priority | Required Completion Criteria |
| --- | --- | --- | --- | --- | --- | --- |
| REM-01 | OBJ-01 | ACT-01 | CHK-01, CHK-02 | Đã hoàn thành 2026-12-05 — không còn việc | Critical | Completion Criteria của ACT-01 |
| REM-02 | OBJ-01 | ACT-02 | CHK-03, CHK-04, CHK-05 | Đã hoàn thành 2026-12-05 — không còn việc | Critical | CP-01 Passed |
| REM-03 | OBJ-02 | ACT-03 | CHK-06, CHK-07 | Đã hoàn thành 2026-12-05 — không còn việc | High | Completion Criteria của ACT-03 |
| REM-04 | OBJ-02 | ACT-04 | CHK-08, CHK-09 | Đã hoàn thành 2026-12-05 — không còn việc | High | Completion Criteria của ACT-04 |
| REM-05 | OBJ-03 | ACT-05 | CHK-10, CHK-11 | Đã hoàn thành 2026-12-05 — không còn việc | High | CP-02 Passed |
| REM-06 | OBJ-03 | ACT-06 | CHK-12, CHK-13 | Đã hoàn thành 2026-12-05 — không còn việc | High | CP-03 Passed |
| REM-07 | OBJ-03 | ACT-07 | CHK-14, CHK-15, CHK-16 | Đã hoàn thành 2026-12-05 — không còn việc | Critical | CP-08 Passed |
| REM-08 | OBJ-03 | ACT-08 | CHK-17, CHK-18 | Đã hoàn thành 2026-12-05 — không còn việc | High | CP-04 Passed |
| REM-09 | OBJ-04 | ACT-09 | CHK-19, CHK-20 | Đã hoàn thành 2026-12-05 — không còn việc | Critical | Completion Criteria của ACT-09 |
| REM-10 | OBJ-04 | ACT-10 | CHK-21, CHK-22, CHK-23 | Đã hoàn thành 2026-12-05 — không còn việc | Critical | CP-05, CP-06, CP-07 Passed |
| REM-11 | OBJ-04 | ACT-11 | CHK-24 | Đã hoàn thành 2026-12-05 — không còn việc | Medium | Completion Criteria của ACT-11 |
| REM-12 | OBJ-05 | ACT-12 | CHK-25, CHK-26 | Đã hoàn thành 2026-12-05 — không còn việc | High | `VERIFICATION_LOG.md` đủ output thật |
| REM-13 | OBJ-05 | ACT-13 | CHK-27 | Đã hoàn thành 2026-12-05 — không còn việc | Medium | CP-09 Passed |

### 10.7. Progress Calculation Notes

- **Calculation Method:** Global Completion = tổng Weight của Checklist Completed có Evidence / 100%. Object Weight (OBJ-01 14%, OBJ-02 12%, OBJ-03 39%, OBJ-04 25%, OBJ-05 10%) bằng tổng Checklist Weight thuộc Object. Action Weight trong mỗi Object = tỉ lệ Checklist Weight của Action trong Object, làm tròn đến số nguyên sao cho tổng = 100%.
- **Weight Validation:** Validated — tổng Checklist Weight = 100%; tổng Action Weight mỗi Object = 100%; tổng Object Weight = 100%.
- **Calculation Date:** 2026-12-05
- **Calculation Evidence:** 27/27 Checklist Item Completed, mỗi item có Evidence (bảng 6.1) → Completed Weight = 100% → Completion = 100%, Remaining = 0%.
- **Unquantifiable Items:** Weight là ước lượng khối lượng công việc tương đối tại thời điểm lập kế hoạch (code mật mã/pipeline nặng hơn cấu hình/tài liệu); cần điều chỉnh qua Change Log nếu khối lượng thực tế khác.
- **Progress Limitations:** Không áp dụng

---

## 11. Change Management

### 11.1. Change Log

| Change ID | Date | Component ID | Change Type | Previous Value | New Value | Reason | Evidence |
| --- | --- | --- | --- | --- | --- | --- | --- |
| CHG-01 | 2026-12-01 | TASK-001 | Add | Không có | Tạo báo cáo v1.0: OBJ-01 → OBJ-05, ACT-01 → ACT-13, CHK-01 → CHK-27, CP-01 → CP-09 | Lập kế hoạch ban đầu từ đề bài | `TASK_ANALYSIS.md` v1.0 |
| CHG-02 | 2026-12-01 | CNS-06 | Add | Không có | Không tạo chương trình kiểm thử; xác minh thủ công | Yêu cầu của người dùng | Yêu cầu khi lập báo cáo |
| CHG-03 | 2026-12-01 | DEP-01 | Update | OpenSSL 3.x qua vcpkg | mbedTLS 3.5.x (tag `v3.5.2`, target `mbedcrypto`) qua CMake FetchContent | Người dùng yêu cầu thư viện nhẹ, dễ build; chốt phiên bản 3.5.x | Yêu cầu người dùng (v1.1) |
| CHG-04 | 2026-12-01 | DEP-02, DEP-04 | Update | zlib qua vcpkg; toolchain MSVC + CMake | zlib 1.3.1 qua FetchContent; toolchain thêm Git; bỏ `vcpkg.json` | Hệ quả của CHG-03: bỏ hẳn vcpkg để build bằng một lệnh `cmake` | `TASK_ANALYSIS.md` v1.1 |
| CHG-05 | 2026-12-01 | §2.3, CNS-01, CNS-04, NFR-02, NFR-07, DEL-02, ACT-01, ACT-05, ACT-07, ACT-13, CHK-02, CHK-10, CHK-15, CHK-16, RSK-01, OBJ-03 | Update | Hướng dẫn và code mẫu theo OpenSSL (`EVP_*`, `RAND_bytes`, `OPENSSL_cleanse`) | Hướng dẫn và code mẫu theo mbedTLS 3.5 (`mbedtls_pk_*`, `mbedtls_rsa_rsaes_oaep_encrypt`, `mbedtls_gcm_crypt_and_tag`, `mbedtls_ctr_drbg_random`, `mbedtls_platform_zeroize`) | Hệ quả của CHG-03 | `TASK_ANALYSIS.md` v1.1 |
| CHG-06 | 2026-12-01 | RSK-10 | Add | Không có | Rủi ro mbedTLS 3.5.x không phải LTS và cách build từ tag | Hệ quả của CHG-03 | `TASK_ANALYSIS.md` v1.1 |
| CHG-07 | 2026-12-01 | §2.3, DEL-02, DEL-03, CNS-01, DEP-01, DEP-02, DEP-04, ACT-01, ACT-03, ACT-05, ACT-07, ACT-13, CHK-02, CHK-10, RSK-10, OBJ-03 | Update | Cấu trúc `encryptor-cpp/` + `decryptor-cs/`; build C++ bằng CMake + FetchContent | Cấu trúc Solution Visual Studio: `MiniWinrar.sln` gồm `zlib`, `mbedcrypto` (.vcxproj static lib), `mwenc` (.vcxproj), `mwdec` (.csproj); source thư viện trong `external\` | Người dùng yêu cầu cấu trúc thư mục giống Visual Studio (chọn phương án .sln + .vcxproj) | Lựa chọn của người dùng (v1.2) |
| CHG-08 | 2026-12-01 | RSK-11 | Add | Không có | Rủi ro lỗi link khi tự cấu hình `.vcxproj` | Hệ quả của CHG-07 | `TASK_ANALYSIS.md` v1.2 |
| CHG-09 | 2026-12-01 | §2.3 | Update | `mwenc` không có module pipeline riêng | Thêm `Encryptor.h/.cpp` (ChunkWriter + EncryptFile) | Tách pipeline khỏi `main.cpp`, khớp với `STEPS.md` (chia theo module/function) | `STEPS.md`, `TASK_ANALYSIS.md` v1.3 |
| CHG-10 | 2026-12-02 | §2.3, ACT-08, OBJ-03, OBJ-04 | Update | Thiết kế module theo v1.3 | Khi implement: thêm `mwenc/Utf8.h/.cpp` (chuyển UTF-16 ↔ UTF-8 cho đường dẫn Unicode); đổi `EncryptFile` thành `EncryptToMwr` (ISS-01); thêm lệnh `mwenc version`; biến môi trường `MWENC_PUBKEYS`/`MWDEC_KEYSTORE`; `FilePath` lưu đường dẫn tuyệt đối | Phát sinh khi implement | Source `mwenc/`, `mwdec/` |
| CHG-11 | 2026-12-02 | OBJ-03, OBJ-04 | Update | Comment và thông báo tiếng Việt | Toàn bộ code (comment, help, thông báo lỗi) bằng tiếng Anh | Yêu cầu của người dùng | Source `mwenc/`, `mwdec/` |
| CHG-12 | 2026-12-02 | OBJ-02, OBJ-04, ACT-03, ACT-04, ACT-09 → ACT-11 | Update | C# dùng exception (như code mẫu ACT-09/ACT-10) | C# không `throw`: mọi hàm trả `Result<T>`/`Status` (`mwdec/Common/Result.cs`), exception của framework được bắt tại chỗ; namespace `MwDec.KeyStore` đổi thành `MwDec.Keys` | Yêu cầu của người dùng | `mwdec/` |
| CHG-13 | 2026-12-02 | CHK-01 → CHK-27, CP-01 → CP-09, DEP-01 → DEP-06, RSK-01 → RSK-12, TASK-001 | Status Change | Not Started / Pending / Open | 27 CHK Completed, 9 CP Passed, DEP Resolved, RSK cập nhật, Task In Progress (chờ nghiệm thu) | Hoàn thành implement và xác minh thủ công | `docs/vi/VERIFICATION_LOG.md` |
| CHG-14 | 2026-12-02 | UR-01, ASM-01, FR-11, OBJ-01, OBJ-03, OBJ-04 | Add | Chỉ mã hóa 1 file (ASM-01) | Mã hóa được file **hoặc cả folder**: archive nhiều entry (pre-order, thư mục rỗng có entry, bỏ qua symlink/junction), giải nén qua staging, kiểm tra path traversal | Yêu cầu của người dùng | `mwenc/Encryptor.cpp` (ScanInput), `mwdec/Restore/ArchiveExtractor.cs` |
| CHG-15 | 2026-12-02 | §2.3, NFR-01, ACT-02, ACT-07, ACT-10, RSK-08 | Update | AES-256-GCM, Session Key 32 byte, zlib, FormatVersion 1 | AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC, IV/chunk), Session Key 64 byte, raw DEFLATE, FormatVersion 2 (thêm ArchiveType, EntryCount; bỏ NoncePrefix) | .NET Framework không có `AesGcm`/`ZLibStream`; ưu tiên tương thích (CNS-07) | `docs/vi/FORMAT_SPEC.md` |
| CHG-16 | 2026-12-02 | OBJ-02, OBJ-04, ACT-03, ACT-04, ACT-09 → ACT-11, DEL-03 | Update | `mwdec` chỉ target .NET 8, dùng `ImportFromPem`, System.Text.Json, record | Multi-target `net8.0;net48;net462`, C# 7.3, không NuGet; `RsaPem.cs` (DER/PEM tự viết), `RsaFactory` (RSACng trên .NET Framework), `key.info` thay `key.json`; `FileRestorer`/`MetadataReader` thay bằng `ArchiveExtractor`/`EntryReader` | Yêu cầu tương thích .NET 8 + .NET Framework | `mwdec/` |
| CHG-17 | 2026-12-02 | CNS-07 → CNS-09, NFR-08, RSK-12, ISS-02 | Add | Không có | Ràng buộc tương thích / không throw / code tiếng Anh; NFR tương thích; rủi ro khác biệt API; issue ghi đè file ReadOnly | Phát sinh từ yêu cầu mới và khi xác minh | `docs/vi/VERIFICATION_LOG.md` §9 |
| CHG-18 | 2026-12-02 | DEP-04, OBJ-03, OBJ-04, NFR-08 | Update | Chỉ hỗ trợ x64 | Thêm Windows x86: cấu hình Win32 cho zlib/mbedcrypto/mwenc, platform x86 cho mwdec; round-trip chéo x86↔x64 40/40, tamper x86 30/30 | Yêu cầu của người dùng | `docs/vi/VERIFICATION_LOG.md` §12 |
| CHG-19 | 2026-12-02 | DEP-01, OBJ-03, CNS-08, RSK-10, RSK-11 | Update | mwenc dùng mbedTLS 3.5.2 và exception C++ | mwenc dùng Windows CNG (bcrypt/crypt32) + zlib; code C++ không throw (Status/Result<T>, RAII, Span, Finally) theo C++ Core Guidelines / Google style; gỡ mbedcrypto và external/mbedtls-3.5.2; mwenc.exe 464 KB → 162 KB (x64); round-trip 40/40 | Yêu cầu của người dùng | `docs/vi/VERIFICATION_LOG.md` §13 |
| CHG-20 | 2026-12-05 | UR-01, OBJ-03, OBJ-04, DEL-03, §2.3 | Update | Hai công cụ: `mwenc` (C++, mã hóa, chỉ giữ Public Key) và `mwdec` (C#, quản lý cặp key + giải mã) | Một chương trình C++20 `MiniWinrar`: quản lý key (keygen, list, export, import Public Key, delete), encrypt, decrypt, info; gỡ `mwdec/` khỏi repo và Solution; FormatVersion 2 giữ nguyên; keystore cũ và file `.mwr` cũ vẫn dùng được | Yêu cầu của người dùng ("bỏ chương trình mwdec C#; cả encrypt và decrypt đều chung 1 app") | `docs/vi/VERIFICATION_LOG.md` §14 |
| CHG-21 | 2026-12-05 | CNS-08, OBJ-03 | Update | Code C++ theo C++ Core Guidelines / Google style / GSL (`Span`, `Expects`, `Finally`, `CheckedNarrow`) | Bỏ chuẩn GSL: C++20 `std::span`, `assert`, RAII riêng (`TempFileGuard`, `StagingGuard`, `SecretBytes`); vẫn không throw (Status/Result<T>) | Yêu cầu của người dùng ("bỏ chuẩn gsl") | `MiniWinrar/`; build 4 cấu hình 0 warning (`docs/vi/VERIFICATION_LOG.md` §14) |
| CHG-22 | 2026-12-05 | FR-06, FR-08, DEL-02 | Update | Session Key đã được mã hóa RSA-OAEP và lưu ở trường `EncSessionKey` của Header (FormatVersion 2) | Giữ nguyên; tài liệu (README, FORMAT_SPEC, `MiniWinrar info`) ghi rõ Session Key đã mã hóa nằm trong Header | Yêu cầu của người dùng ("sessionkey được encrypt vào header"); thiết kế hiện tại đã đáp ứng | `docs/vi/FORMAT_SPEC.md` §3; `docs/vi/VERIFICATION_LOG.md` §14 (sửa EncSessionKey → exit 4) |
| CHG-23 | 2026-12-05 | ISS-03 | Add | Không có | Issue giải nén khi buffer output đầy vừa khít; đã sửa và xác minh lại | Phát hiện khi xác minh | `docs/vi/VERIFICATION_LOG.md` §14 |
| CHG-24 | 2026-12-05 | OBJ-03, §2.3, DEL-03 | Update | `MiniWinrar/` phẳng: các module phụ thuộc trực tiếp vào nhau (Encryptor/Decryptor gọi thẳng CNG, zlib, Win32 file API, KeyStore) | Kiến trúc "lego": `core/` (interface `IFileSystem`, `ICompressionCodec`, `ICipherSuite`, `IKeyFactory`, `IRandom`, `IKeyStore` + pipeline, chỉ C++ chuẩn), `platform/windows/`, `bricks/` (`win32fs`, `cng`, `zlib`, `store`, `folderkeystore`), `app/main.cpp` lắp ráp; thuật toán chọn qua `AlgorithmRegistry` theo ID trong Header; thêm `--compression deflate\|none`; `tools/check_dependencies.py` kiểm tra ranh giới; định dạng `.mwr` không đổi | Yêu cầu của người dùng ("viết chương trình như lắp ráp lego"; chọn "Interface + ghép ở main") | `docs/vi/VERIFICATION_LOG.md` §15 |
| CHG-25 | 2026-12-05 | CNS-08 | Update | C++20 `std::span`, `assert`, RAII riêng (CHG-21) | Không dùng `assert`, không xử lý lỗi bằng `abort`/`terminate`: điều kiện sai trả `Status` (`kInvalidArgument`, `kInternalError` → mã thoát 6) | Yêu cầu của người dùng ("Không dùng assert; không xử lý lỗi bằng terminate hay abort") | `MiniWinrar/` (không còn `assert`/`abort`); `docs/vi/VERIFICATION_LOG.md` §15 |
| CHG-26 | 2026-12-05 | CNS-09, OBJ-03 | Update | Định dạng code tự do | `.clang-format` (Google base, 4 space, 120 cột): một lệnh một dòng, ngoặc nhọn kiểu Allman khi khối có nội dung, `{}` rỗng cùng dòng | Yêu cầu của người dùng ("không gộp nhiều lệnh 1 line"; quy tắc ngoặc nhọn) | `.clang-format`; `clang-format --dry-run --Werror` đạt |
| CHG-27 | 2026-12-05 | CNS-08, OBJ-03 | Update | Code C++ trả `Status` / `Result<T>` | Hàm trả `ErrorCode` (`kOk` = thành công), kết quả qua tham số out; module `core/Error.h/.cpp` ghi lời nhắn lỗi (mặc định theo mã, hoặc tùy chỉnh) theo `thread_local`; lỗi Win32 / NTSTATUS / zlib được dịch ở `platform/windows/WinError` và `bricks/zlib`; API của thư viện ngoài không đổi; lời nhắn và mã thoát giữ nguyên | Yêu cầu của người dùng ("Status và Result khó hiểu"; "string lỗi có mặc định, cho phép custom"; xác nhận "đúng rồi, làm đi") | `docs/vi/VERIFICATION_LOG.md` §16 |
| CHG-28 | 2026-12-05 | CNS-08, OBJ-03, DEL-03 | Update | C++20 (`std::span`, `string_view`, lịch `<chrono>`) | C++14 (`LanguageStandard = stdcpp14`): `BasicByteView` tự viết, `const std::string&`, thuật toán civil-from-days, không `[[nodiscard]]` / `if constexpr` / structured binding / nested namespace | Yêu cầu của người dùng ("sử dụng C++ 14") | `docs/vi/VERIFICATION_LOG.md` §16 (4 build 0 warning, 57/57 × 4) |
| CHG-29 | 2026-12-05 | DEL-03, CHK-27 | Update | `STEPS.md` mô tả `mwenc`/`mwdec`; GLOSSARY còn tên hàm cũ (`ChunkCipher`, `EncryptOaepSha256`, `Crypto.cpp`…); chưa có sơ đồ UML; thư mục build và `verify/` còn sản phẩm của project đã gỡ và các lần chạy cũ | `STEPS.md` viết lại theo `core/` / `platform/` / `bricks/` / `app/` (chữ ký hàm thật, CHK/CP); GLOSSARY và DESIGN_RATIONALE trỏ tới tên hiện tại; thêm `docs/vi/UML.md`; xóa `mbedcrypto`/`mwenc` khỏi `x64`, `Win32` và các đầu ra cũ trong `verify/` (giữ đầu vào kiểm tra và kết quả `verify/v3/cpp14`) | Yêu cầu của người dùng ("dùng UML sơ đồ hóa lại code"; "cập nhật lại tài liệu và xóa các file thừa") | Ma trận chạy lại sau khi dọn: 57/57 trên x64 Release và Win32 Release |
| CHG-30 | 2026-12-05 | Đề bài, FR-02, CNS-02, OBJ-02, OBJ-04, DEL-03 | Update | Mã hóa/nén bằng C/C++, giải mã bằng C# | Nén, giải nén, mã hóa, giải mã trong cùng một công cụ C/C++ (`MiniWinrar`); yêu cầu C# bị loại | Yêu cầu của người dùng | `docs/vi/VERIFICATION_LOG.md` §17 |
| CHG-31 | 2026-12-05 | Mục 1 → 10, 12, 13 | Update | Nội dung còn mô tả đề bài và thiết kế cũ, kèm ghi chú của CHG-30 | Viết lại theo đề mới và code `MiniWinrar`; ID, Weight, trạng thái giữ nguyên; phần thiết kế cũ được gỡ khỏi báo cáo; CHK / CP xác minh lại | Hoàn tất CHG-30 | `docs/vi/VERIFICATION_LOG.md` §17 |
| CHG-32 | 2026-12-05 | DEL-04, CHK-27 | Update | README, STEPS, FORMAT_SPEC, DESIGN_RATIONALE, GLOSSARY, UML, THINKING còn trình bày theo đề cũ | Tài liệu cập nhật theo đề một công cụ; `VERIFICATION_LOG.md` giữ nguyên vì là bằng chứng lịch sử | Yêu cầu của người dùng ("cập nhật lại tài liệu") | `docs/` |
| CHG-33 | 2026-12-08 | ACT-06, CHK-12, CHK-13, CHK-23, CP-03, CP-07, DEL-01 | Update | Entry record (EntryVersion 1) lưu birthtime và Attributes; giải nén khôi phục thời gian tạo và thuộc tính ReadOnly/Hidden/System/Archive | EntryVersion 2 không lưu birthtime và Attributes (record `4 + 39 + P + E` byte); bên đọc vẫn mở EntryVersion 1 và bỏ qua hai trường này; FormatVersion giữ 2; `MiniWinrar info` không in hai trường này | Yêu cầu của người dùng ("bỏ birthtime trong metadata", "bỏ Attributes trong metadata") | `docs/vi/VERIFICATION_LOG.md` §19; `docs/vi/FORMAT_SPEC.md` §5 |
| CHG-34 | 2026-12-08 | DEL-04, CHK-27 | Update | README tiếng Việt dài (569 dòng, gồm kiến trúc, kiểm thử, định dạng file, bảo mật, ví dụ); `docs/` chỉ có tiếng Việt | README tiếng Anh, chỉ còn Giới thiệu, Tính năng, Bắt đầu nhanh, Build, Hướng dẫn sử dụng, Cấu trúc thư mục, Xác minh, Giới hạn, Giấy phép; phần còn lại chuyển vào `docs/{en,vi}/ARCHITECTURE, USAGE, TESTING, SECURITY`; README tiếng Việt ở `docs/vi/README.md`; tài liệu cũ chuyển vào `docs/vi/` và có bản tiếng Anh trong `docs/en/`, trừ THINKING và VERIFICATION_LOG (chỉ tiếng Việt); mục lục `docs/README.md` | Yêu cầu của người dùng ("README dài quá… docs có 2 phiên bản tiếng Anh và tiếng Việt"; dịch toàn bộ trừ THINKING và VERIFICATION_LOG) | `docs/README.md`; kiểm link tương đối và anchor: 0 lỗi |

### 11.2. Scope Changes

| Change ID | Scope Component | Original Scope | New Scope | Impact | Approval Status |
| --- | --- | --- | --- | --- | --- |
| CHG-02 | Kiểm thử | Không xác định | Không có chương trình kiểm thử tự động; chỉ xác minh thủ công (ACT-12) | Không có test project; Checkpoint dùng lệnh PowerShell | Approved |
| CHG-03 | Thư viện mật mã C++ | OpenSSL 3.x (vcpkg) | mbedTLS 3.5.x (FetchContent, tag `v3.5.2`) | Đổi code mẫu ACT-05, ACT-07; định dạng file `.mwr`, phía C#, Weight và ID không đổi | Approved |
| CHG-07 | Hệ thống build và cấu trúc thư mục | CMake + FetchContent; thư mục `encryptor-cpp/`, `decryptor-cs/` | Visual Studio Solution `.sln` + `.vcxproj`/`.csproj`; thư viện build thành project static lib từ `external\` | Đổi hướng dẫn ACT-03, ACT-05; code mẫu, định dạng `.mwr`, Weight và ID không đổi | Approved |
| CHG-14 | Phạm vi đầu vào | Một file | File hoặc cả folder | Định dạng thêm Entry record, ArchiveType, EntryCount | Approved |
| CHG-16 | Nền tảng `mwdec` | .NET 8 | .NET 8 + .NET Framework 4.8 / 4.6.2 | Đổi thuật toán (CHG-15) và API C# | Approved |
| CHG-12 | Kiểu xử lý lỗi C# | Exception | `Result<T>`/`Status`, không throw | Đổi thiết kế API của `mwdec`; hành vi CLI và mã thoát không đổi | Approved |
| CHG-20 | Kiến trúc công cụ | `mwenc` (C++) + `mwdec` (C#); đề bài gốc: giải mã bằng C# | Một chương trình C++ `MiniWinrar` cho quản lý key, mã hóa và giải mã | Gỡ toàn bộ `mwdec`; thêm `KeyStore`, `Decryptor`, `InflateDecompressor`, `RsaPrivateKey`; định dạng `.mwr`, Key ID và keystore không đổi; ID cũ giữ làm lịch sử | Approved |
| CHG-21 | Chuẩn code C++ | C++17 + tiện ích kiểu GSL | C++20 `std::span` + `assert` + RAII riêng, không GSL | Đổi `Span.h`, `Expects`, `Finally`, `CheckedNarrow`; hành vi không đổi | Approved |
| CHG-24 | Kiến trúc `MiniWinrar` | Module phẳng, phụ thuộc trực tiếp | Interface trong `core/`, implementation trong `bricks/`, lắp ráp ở `app/main.cpp`; vẫn một project, một exe | Đổi cấu trúc thư mục và API nội bộ; thêm tùy chọn `--compression`, lệnh `version` liệt kê viên gạch; định dạng, keystore, mã thoát không đổi | Approved |
| CHG-25 | Xử lý lỗi C++ | `assert` cho điều kiện tiên quyết | Không `assert`/`abort`/`terminate`; trả `Status` | Thêm `kInternalError` (mã thoát 6) | Approved |
| CHG-27 | Xử lý lỗi C++ | `Status` / `Result<T>` | `ErrorCode` + tham số out + module `core/Error` (lời nhắn mặc định / tùy chỉnh); dịch lỗi Win32, NTSTATUS, zlib | Đổi prototype mọi hàm của `MiniWinrar`; API Windows/CNG/zlib không đổi; lời nhắn và mã thoát không đổi | Approved |
| CHG-28 | Chuẩn ngôn ngữ C++ | C++20 | C++14 | `ByteView` tự viết, `const std::string&`, lịch tự tính; hành vi không đổi | Approved |
| CHG-30 | Phạm vi task | Hai công cụ, hai ngôn ngữ | Một công cụ C/C++ | Bỏ yêu cầu C# | Approved |
| CHG-33 | Metadata của entry | atime, ctime, mtime, birthtime, Attributes, path, type, size | atime, ctime, mtime, path, type, size (đề bài chỉ bắt buộc atime, ctime, mtime, File Path, File Type) | Đổi bố cục Entry record (EntryVersion 2); file `.mwr` cũ vẫn mở được; file giải nén mang thời gian tạo là lúc giải nén và thuộc tính mặc định | Approved |

### 11.3. Weight Changes

| Change ID | Checklist ID | Previous Weight | New Weight | Reason | Recalculated Progress | Status |
| --- | --- | --- | --- | --- | --- | --- |
| Không áp dụng | Không áp dụng | Không áp dụng | Không áp dụng | Chưa có thay đổi Weight sau phân bổ ban đầu | Không áp dụng | Không áp dụng |

### 11.4. ID Registry Changes

| Change ID | Component Type | Component ID | Change Description | Reason | Status |
| --- | --- | --- | --- | --- | --- |
| CHG-01 | Object | OBJ-01 → OBJ-05 | Tạo mới | Lập kế hoạch ban đầu | Applied |
| CHG-01 | Action | ACT-01 → ACT-13 | Tạo mới | Lập kế hoạch ban đầu | Applied |
| CHG-01 | Checklist | CHK-01 → CHK-27 | Tạo mới | Lập kế hoạch ban đầu | Applied |
| CHG-01 | Checkpoint | CP-01 → CP-09 | Tạo mới | Lập kế hoạch ban đầu | Applied |
| CHG-06 | Other (Risk) | RSK-10 | Tạo mới, tiếp nối RSK-09 | Rủi ro phát sinh từ việc chọn mbedTLS 3.5.x | Applied |
| CHG-08 | Other (Risk) | RSK-11 | Tạo mới, tiếp nối RSK-10 | Rủi ro phát sinh từ việc dùng `.vcxproj` tự cấu hình | Applied |
| CHG-10 | Other (Issue) | ISS-01 | Tạo mới | Lỗi build phát sinh khi implement | Applied |
| CHG-17 | Other (Constraint) | CNS-07, CNS-08, CNS-09 | Tạo mới, tiếp nối CNS-06 | Yêu cầu mới của người dùng | Applied |
| CHG-14 | Other (Requirement) | FR-11 | Tạo mới, tiếp nối FR-10 | Hỗ trợ folder | Applied |
| CHG-17 | Other (Requirement) | NFR-08 | Tạo mới, tiếp nối NFR-07 | Tương thích .NET 8 + .NET Framework | Applied |
| CHG-17 | Other (Risk) | RSK-12 | Tạo mới, tiếp nối RSK-11 | Khác biệt API giữa các runtime | Applied |
| CHG-17 | Other (Issue) | ISS-02 | Tạo mới, tiếp nối ISS-01 | Lỗi ghi đè phát hiện khi xác minh | Applied |
| CHG-23 | Other (Issue) | ISS-03 | Tạo mới, tiếp nối ISS-02 | Lỗi giải nén phát hiện khi xác minh `MiniWinrar` | Applied |
| CHG-24 | Other (Module) | `MiniWinrar/core`, `MiniWinrar/platform/windows`, `MiniWinrar/bricks/*`, `MiniWinrar/app`, `tools/check_dependencies.py` | Tạo mới (thay các file phẳng `MiniWinrar/*.h/.cpp`); không thêm hay đổi OBJ/ACT/CHK/CP | Kiến trúc lắp ráp | Applied |

### 11.5. Data Preservation

- **Previous Version:** 2.2
- **Current Version:** 2.3
- **Preserved IDs:** All existing IDs (OBJ-01 → OBJ-05, ACT-01 → ACT-13, CHK-01 → CHK-27, CP-01 → CP-09, DEP-01 → DEP-06, RSK-01 → RSK-12, ISS-01 → ISS-03, CNS-01 → CNS-09, FR-01 → FR-11, NFR-01 → NFR-08)
- **Modified Components:** v1.1 (CHG-03 → CHG-06): DEP-01, DEP-02, DEP-04, CNS-01, CNS-04, NFR-02, NFR-07, DEL-02, ACT-01, ACT-05, ACT-07, ACT-13, CHK-02, CHK-10, CHK-15, CHK-16, RSK-01, OBJ-03. v1.2 (CHG-07, CHG-08): §2.3, DEL-02, DEL-03, CNS-01, DEP-01, DEP-02, DEP-04, ACT-01, ACT-03, ACT-05, ACT-07, ACT-13, CHK-02, CHK-10, RSK-10, OBJ-03; thêm RSK-11. v1.3 (CHG-09): §2.3 thêm module `Encryptor`. v1.4 (CHG-10 → CHG-17): implement, hỗ trợ folder, định dạng v2, tương thích .NET Framework, trạng thái CHK/CP/DEP/RSK. Weight và trạng thái không đổi. v1.7 (CHG-20 → CHG-23): gộp thành một chương trình C++ `MiniWinrar`, bỏ `mwdec` (C#), bỏ GSL, ghi rõ Session Key đã mã hóa nằm trong Header, thêm ISS-03. Weight và trạng thái CHK/CP không đổi. v1.8 (CHG-24 → CHG-26): kiến trúc lắp ráp (core/platform/bricks/app), bỏ `assert`/`abort`, `.clang-format`; CNS-08, CNS-09, OBJ-03, §2.3, DEL-03 được cập nhật qua Change Log. Weight và trạng thái CHK/CP không đổi. v1.9 (CHG-27, CHG-28): bỏ `Status`/`Result<T>`, thêm module `core/Error` (ErrorCode + tham số out); chuẩn C++14; CNS-08, OBJ-03 cập nhật qua Change Log. Weight và trạng thái CHK/CP không đổi. v1.10 (CHG-29): làm mới tài liệu (STEPS, GLOSSARY, UML), dọn file build và thư mục xác minh cũ. Weight và trạng thái CHK/CP không đổi. v2.2 (CHG-33): bỏ birthtime và Attributes khỏi metadata (EntryVersion 2); ACT-06, CHK-12, CHK-13, CHK-23, CP-03, CP-07 cập nhật mô tả và Evidence. Weight và trạng thái CHK/CP không đổi. v2.3 (CHG-34): tài liệu chia thành `docs/en/` và `docs/vi/`; đường dẫn Evidence `docs/X.md` đổi thành `docs/vi/X.md`, nội dung Evidence không đổi. Weight và trạng thái CHK/CP không đổi.
- **Removed Components:** Không có ID nào bị xóa; v2.0 (CHG-31) gỡ phần thiết kế và code mẫu cũ khỏi nội dung mô tả
- **Unverified Changes:** Không có
- **Data Integrity Status:** Verified

---

## 12. Quality Assurance

### 12.1. Structural Validation

| Validation ID | Validation Criteria | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| VAL-01 | All mandatory sections exist | All 13 sections present | 13 section `##` đúng tên và thứ tự template | Đối chiếu heading với MASTER OUTPUT TEMPLATE | Passed |

### 12.2. ID Validation

| Validation ID | Validation Criteria | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| VAL-02 | Object, Action, Checklist and Checkpoint IDs are unique | No duplicated IDs | 5 OBJ, 13 ACT, 27 CHK, 9 CP, 12 RSK, 3 ISS, 9 CNS, không trùng | Rà soát bảng 4.1, 5.1, 6.1, 7.1 | Passed |

### 12.3. Relationship Validation

| Validation ID | Validation Criteria | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| VAL-03 | Every Action is linked to at least one Object | All Actions have valid Object references | 13/13 Action có Object hợp lệ; 27/27 Checklist có Action hợp lệ; 9/9 Checkpoint có Object và Action hợp lệ | Bảng 5.1, 6.1, 7.1 | Passed |

### 12.4. Progress Calculation Validation

| Validation ID | Validation Criteria | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| VAL-04 | Checklist weights total 100% | Exactly 100% | 100%; Action Weight mỗi Object = 100%; Object Weight = 100% | Bảng 6.3, 5.1, mục 10.7 | Passed |

### 12.5. Evidence Validation

| Validation ID | Validation Criteria | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| VAL-05 | Completed Checklist Items have supporting evidence | Every Completed item has valid evidence | 27/27 Checklist Item Completed đều có Evidence trỏ tới `docs/vi/VERIFICATION_LOG.md` / FORMAT_SPEC / README | Bảng 6.1 | Passed |

### 12.6. Final Acceptance Validation

| Validation ID | Validation Criteria | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| VAL-06 | All mandatory Checkpoints have Passed status | All mandatory Checkpoints Passed | 9/9 Passed | Bảng 7.3 | Passed |

### 12.7. Quality Validation Summary

| Validation Category | Total | Passed | Failed | Pending | Blocked |
| --- | --- | --- | --- | --- | --- |
| Structural | 1 | 1 | 0 | 0 | 0 |
| ID | 1 | 1 | 0 | 0 | 0 |
| Relationship | 1 | 1 | 0 | 0 | 0 |
| Progress | 1 | 1 | 0 | 0 | 0 |
| Evidence | 1 | 1 | 0 | 0 | 0 |
| Acceptance | 1 | 1 | 0 | 0 | 0 |

---

## 13. Task Closure

### 13.1. Final Task Status

| Field | Value |
| --- | --- |
| Final Task Status | In Progress (chờ nghiệm thu) |
| Completion Percentage | 100% |
| Remaining Percentage | 0% |
| Closure Date | Chưa có thông tin |
| Closure Evidence | `docs/vi/VERIFICATION_LOG.md` |
| Final Validation Result | Passed |

### 13.2. Completed Deliverables

| Deliverable ID | Deliverable Name | Acceptance Criteria | Evidence | Status |
| --- | --- | --- | --- | --- |
| DEL-01 | Đặc tả định dạng file và thuật toán | Đủ bảng Header, Chunk, Entry record; CP-01 | `docs/vi/FORMAT_SPEC.md`; CP-01 | Completed |
| DEL-02 | Công cụ `MiniWinrar`: quản lý key, nén và mã hóa | CP-02, CP-03, CP-04, CP-08 Passed | `docs/vi/VERIFICATION_LOG.md` §17 | Completed |
| DEL-03 | Công cụ `MiniWinrar`: giải mã và giải nén | CP-05, CP-06, CP-07 Passed | `docs/vi/VERIFICATION_LOG.md` §17 | Completed |
| DEL-04 | Hướng dẫn build và sử dụng | Build và chạy lại được (CP-09) | `README.md`; CP-09 | Completed |
| DEL-05 | Nhật ký xác minh thủ công | Có kết quả cho từng Checkpoint | `docs/vi/VERIFICATION_LOG.md` §17 | Completed |

### 13.3. Outstanding Items

| Item ID | Description | Related Components | Impact | Next Action | Status |
| --- | --- | --- | --- | --- | --- |
| REM-01 → REM-13 | Đã hoàn thành toàn bộ công việc ở mục 10.6 | OBJ-01 → OBJ-05 | Không còn | Người dùng nghiệm thu DEL-01 → DEL-05 | Closed |

### 13.4. Unresolved Issues

| Issue ID | Description | Impact | Owner | Resolution Plan | Status |
| --- | --- | --- | --- | --- | --- |
| Không áp dụng | Chưa có Issue | Không áp dụng | Không áp dụng | Không áp dụng | Không áp dụng |

### 13.5. Closure Criteria

| Closure ID | Closure Condition | Expected Result | Actual Result | Evidence | Status |
| --- | --- | --- | --- | --- | --- |
| CLO-01 | All mandatory Checklist Items completed | 100% Checklist completion | 100% | Bảng 10.1 | Passed |
| CLO-02 | All mandatory Checkpoints passed | All mandatory validations passed | 9/9 Passed | Bảng 7.3 | Passed |
| CLO-03 | No unresolved critical blockers | No critical blockers | Không có Blocker; 6/6 Dependency Resolved | Bảng 8.1, 9.4 | Passed |
| CLO-04 | All required deliverables accepted | All required deliverables accepted | 5/5 Completed, chờ người dùng nghiệm thu | Bảng 13.2 | Pending |
| CLO-05 | Data integrity verified | All IDs and relationships preserved | IDs và quan hệ hợp lệ tại v2.0 | VAL-02, VAL-03 | Passed |

### 13.6. Final Closure Assessment

- **Closure Decision:** Pending
- **Closure Reason:** Mọi Checklist và Mandatory Checkpoint đã đạt; chỉ còn chờ người dùng nghiệm thu Deliverable (CLO-04).
- **Outstanding Conditions:** CLO-04
- **Final Evidence:** `docs/vi/VERIFICATION_LOG.md`
- **Final Approval:** Chưa có thông tin
- **Final Status Confirmation:** Unverified

---

**END OF TASK LIFECYCLE ANALYSIS**
