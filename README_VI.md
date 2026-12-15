# TigrZip 0.2.0

TigrZip viết CLI, GUI và xử lý định dạng TZIP bằng Tigr. Native bridge C++ sử dụng libarchive, Zstandard và libzpaq. Python chỉ dùng để chạy benchmark.

## Cài và sử dụng

Giải nén gói phù hợp vào một thư mục. Giữ các thư viện đi kèm cạnh chương trình. Trên Windows, mở `tigrzip-gui.exe` để dùng giao diện DaoMai đỏ–trắng hoặc chạy `tigrzip.exe` trong PowerShell. Trên Linux, dùng `./run.sh` trong thư mục vừa giải nén. [Tải TigrZip](https://github.com/conkiubebong/TigrZip/releases)

    ./run.sh add data.tzip --codec zpaq --level 5 ./folder
    ./run.sh list data.tzip
    ./run.sh test data.tzip
    ./run.sh extract data.tzip -o output

Giao diện có thanh thao tác mở, tạo, giải nén và kiểm tra archive. Hộp thoại tạo nhận nhiều file và thư mục, đồng thời cho chọn định dạng trước khi lưu.

## Định dạng

- TZIP v2 có các chế độ STORE, Zstd, ZPAQ và TC1. TC1 chọn payload nhỏ nhất từ STORE và Zstd, đồng thời thử ZPAQ ở mức từ 7 trở lên.
- ZIP, 7z, TAR và TAR.GZ/TGZ có thể tạo, xem nội dung, kiểm tra và giải nén.
- Đã kiểm tra đọc và giải nén RAR4 STORE và RAR5 nén bằng fixture. RAR có link hoặc mục đặc biệt bị từ chối.

Đích giải nén phải là thư mục mới. Phiên bản này chưa hỗ trợ mật khẩu, chia tập hoặc chỉnh sửa archive đã tạo. TZIP v2 chỉ đọc archive đúng phiên bản định dạng. Gói Linux x64 có CLI, còn Windows x64 có CLI và GUI. Bản macOS đang vướng FFI của DaoMai 0.2.13.

Xem [cách build](docs/BUILD.md), [định dạng TZIP](docs/FORMAT.md) và [kết quả kiểm thử và benchmark](docs/VERIFICATION.md).
