# Kiến trúc của `MiniWinrar`

[English](../en/ARCHITECTURE.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

Sơ đồ UML chi tiết (lớp, tuần tự, trạng thái) nằm ở [UML.md](UML.md). Tài liệu này là phần tổng quan.

## 1. Luồng mã hóa và giải mã

```mermaid
flowchart LR
    subgraph ENC["MiniWinrar encrypt"]
        A["File / Folder"] --> B["Thu metadata<br/>+ entry records"]
        B --> C["raw DEFLATE"]
        C --> D["Chia chunk 1 MiB"]
        D --> E["AES-256-CBC<br/>+ HMAC-SHA256"]
        K1["Public Key"] --> W["RSA-OAEP-SHA256:<br/>Session Key → Header"]
    end

    E --> F[("file .mwr")]
    W --> F

    subgraph DEC["MiniWinrar decrypt"]
        F --> H["Đọc Header<br/>chọn key theo Key ID"]
        K2["Private Key"] --> H
        H --> I["Kiểm HMAC rồi<br/>giải mã từng chunk"]
        I --> J["Inflate + đọc entry"]
        J --> L["Ghi vào staging<br/>rồi move vào đích"]
        L --> M["File / Folder<br/>+ thời gian"]
    end
```

Trao đổi key giữa hai người, cả hai đều dùng `MiniWinrar`:

```mermaid
sequenceDiagram
    participant R as Người nhận
    participant S as Người gửi
    R->>R: MiniWinrar keygen → cặp RSA-3072 + Key ID
    R->>S: MiniWinrar keys export → keyid.pub.pem (chỉ Public Key)
    S->>S: MiniWinrar keys import → MiniWinrar encrypt file/folder → .mwr
    S->>R: gửi file .mwr
    R->>R: MiniWinrar decrypt (Private Key chọn theo Key ID)
```

## 2. Kiến trúc lắp ráp (lego)

Chương trình chia thành 3 tầng. Mỗi viên gạch chỉ "gắn" vào lõi qua interface, không viên nào biết viên nào khác:

```mermaid
flowchart TB
    subgraph APP["app/ — nơi lắp ráp (composition root)"]
        MAIN["main.cpp<br/>struct Bricks + Assemble()"]
    end
    subgraph CORE["core/ — chỉ C++ chuẩn, không Windows, không zlib"]
        IF["Interface<br/>IFileSystem · ICompressionCodec<br/>ICipherSuite · IKeyFactory · IRandom · IKeyStore"]
        PIPE["Pipeline<br/>Encryptor · Decryptor · FileFormat<br/>AlgorithmRegistry"]
        PIPE --> IF
    end
    subgraph BRICKS["bricks/ — các viên gạch, mỗi viên một thư mục"]
        FS["win32fs<br/>Win32FileSystem"]
        CNG["cng<br/>AES-CBC+HMAC · RSA-OAEP · Random"]
        ZL["zlib<br/>DeflateCodec"]
        LZ["lzma<br/>LzmaCodec"]
        ST["store<br/>StoreCodec (không nén)"]
        KS["folderkeystore<br/>FolderKeyStore"]
    end
    FS -.implements.-> IF
    CNG -.implements.-> IF
    ZL -.implements.-> IF
    LZ -.implements.-> IF
    ST -.implements.-> IF
    KS -.implements.-> IF
    MAIN --> PIPE
    MAIN --> BRICKS
```

| Tầng | Được phép `#include` | Nội dung |
| --- | --- | --- |
| `core/` | Chỉ thư viện chuẩn C++ và `core/` | `Error`, `Bytes`, `Utf8`, `Time`, `KeyId`, `Metadata`; các interface (`FileSystem.h`, `Compression.h`, `Crypto.h`, `KeyStore.h`); `Components.h` (bảng đăng ký thuật toán); pipeline `Encryptor`, `Decryptor`, `FileFormat` |
| `platform/windows/` | `core/` + Windows SDK | `WinHandles.h` (RAII cho handle), `WinError` (lỗi Windows `GetLastError()`/`NTSTATUS` → `ErrorCode` + lời nhắn); dùng chung cho các viên gạch Windows |
| `bricks/win32fs/` | `core/`, `platform/windows/` | `Win32FileSystem`: file, thư mục, thời gian, quy tắc đặt tên Windows |
| `bricks/cng/` | `core/`, `platform/windows/` | `CngAesCbcHmacSuite` (SymAlgo 2), `CngRsaKeyFactory` (KeyWrapAlgo 1), `CngRandom` |
| `bricks/zlib/` | `core/`, `zlib.h` | `DeflateCodec` (CompressionAlgo 2) |
| `bricks/lzma/` | `core/`, header của LZMA SDK (`Lzma2Enc.h`, `Lzma2Dec.h`, `Alloc.h`, `Threads.h`) | `LzmaCodec` (CompressionAlgo 3). Bộ nén của SDK tự kéo dữ liệu vào, nên nó chạy trên một luồng phụ, nhận dữ liệu từ `Feed()` qua một hàng đợi có giới hạn |
| `bricks/store/` | chỉ `core/` | `StoreCodec` (CompressionAlgo 0, không nén) |
| `bricks/folderkeystore/` | chỉ `core/` | `FolderKeyStore`: mỗi key một thư mục; đọc/ghi file qua `IFileSystem`, đọc/tạo key qua `IKeyFactory` |
| `app/` | tất cả | `main.cpp`: tạo các viên gạch, đăng ký thuật toán, dòng lệnh, mã thoát |

Hãy kiểm tra quy tắc này khi review một thay đổi: mọi `#include` phải nằm trong danh sách được phép của tầng đó (bảng trên). Ngoài ra `core/` (cùng `store`, `folderkeystore`) biên dịch được khi bỏ hẳn header Windows và zlib khỏi đường dẫn include.

## 3. Cách báo lỗi (module `core/Error`)

Hàm có thể lỗi trả về `ErrorCode` (`kOk` = thành công); kết quả ghi vào tham số out. Khi lỗi, hàm gọi `SetError(code)` (dùng lời nhắn mặc định của mã) hoặc `SetError(code, "lời nhắn riêng")` rồi trả mã đó. `main` in `LastErrorMessage()` và đổi mã thành mã thoát. Lỗi của thư viện khác được dịch ngay cạnh chỗ gọi, không đổi API của chúng: Windows ở `platform/windows/WinError`, zlib ở `bricks/zlib/DeflateCodec.cpp`, LZMA SDK ở `bricks/lzma/LzmaCodec.cpp`.

```cpp
std::vector<KeyInfo> keys;
ErrorCode rc = store.List(keys);
if (rc != ErrorCode::kOk)
{
    return rc;  // lời nhắn vẫn được giữ cho main in ra
}
```

## 4. Chọn thuật toán khi đọc file

Header lưu 3 byte ID (`SymAlgo`, `KeyWrapAlgo`, `CompressionAlgo`). `AlgorithmRegistry` tra ID → viên gạch tương ứng. ID chưa có viên gạch nào đăng ký sẽ bị từ chối với lỗi `Unsupported ...` (mã thoát 2).

## 5. Thêm hoặc thay một viên gạch

Ví dụ nén bằng một thư viện khác:

1. Tạo thư mục `MiniWinrar/bricks/<tên>/`, viết lớp kế thừa `ICompressionCodec` với một ID mới.
2. Thêm file vào `MiniWinrar.vcxproj` (và `MiniWinrar.vcxproj.filters`); thêm thư mục include và project reference của thư viện nếu cần.
3. Trong `app/main.cpp`: thêm biến vào `struct Bricks` và một dòng `Add(...)` trong `Assemble()`.

Không cần sửa `core/` hay các viên gạch khác. `MiniWinrar version` liệt kê các viên gạch đang được lắp.
