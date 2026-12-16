# TigrZip 0.3.0

TigrZip viết CLI, GUI và xử lý TZIP bằng Tigr. Phần native dùng libarchive, Zstandard, libzpaq và thư viện 7‑Zip 26.06. Python chỉ dùng cho kiểm thử và benchmark.

## Cài và sử dụng

Trên Windows x64, chạy [TigrZip Setup](https://github.com/conkiubebong/TigrZip/releases/download/v0.3.0/TigrZip-v0.3.0-windows-x64-Setup.exe) rồi mở **TigrZip** từ menu Start. Bộ cài dùng tài khoản hiện tại. Để gỡ, tìm **TigrZip** trong danh sách ứng dụng đã cài của Windows.

Với bản portable, giải nén toàn bộ gói và giữ các thư viện cạnh chương trình. Trên Windows, mở `tigrzip-gui.exe` hoặc chạy `tigrzip.exe` trong PowerShell. Trên Linux, dùng `./run.sh` trong thư mục vừa giải nén. [Tải TigrZip](https://github.com/conkiubebong/TigrZip/releases)

    ./run.sh add data.tzip --codec zpaq --level 5 ./folder
    ./run.sh list data.tzip
    ./run.sh test data.tzip
    ./run.sh extract data.tzip -o output

Giao diện giữ thanh thao tác gọn. Hộp thoại tạo ZIP hoặc 7z cho đặt mật khẩu, cỡ tập và số luồng. Chọn một tệp rồi bấm **Preview** để đọc hoặc sửa văn bản UTF‑8 đến 256 KiB. **Edit archive** cho thêm, thay thế và xóa mục trong ZIP hoặc 7z một tập.

    ./run.sh add backup.7z --password-file key.txt --encrypt-names --split 100M ./folder
    ./run.sh extract backup.7z.001 --password-file key.txt -o restored
    ./run.sh cat notes.zip notes.txt
    ./run.sh update notes.zip new.txt
    ./run.sh replace notes.zip notes.txt revised.txt
    ./run.sh delete notes.zip old.txt

## Định dạng

- TZIP v2 có các chế độ STORE, Zstd, ZPAQ và TC1. TC1 chọn payload nhỏ nhất từ STORE và Zstd, đồng thời thử ZPAQ ở mức từ 7 trở lên.
- ZIP, 7z, TAR và TAR.GZ/TGZ có thể tạo, xem nội dung, kiểm tra và giải nén.
- Đã kiểm tra đọc và giải nén RAR4 STORE và RAR5 nén bằng fixture. RAR có link hoặc mục đặc biệt bị từ chối.

ZIP và 7z hỗ trợ AES‑256. 7z có tùy chọn mã hóa tên tệp và hỗ trợ mật khẩu Unicode. ZIP mã hóa dùng mật khẩu ASCII in được. Khi mở archive nhiều tập, chọn tệp `.001`. Đích giải nén phải là thư mục mới. Gói Linux x64 có CLI, còn Windows x64 có CLI và GUI.

Xem [cách build](docs/BUILD.md), [định dạng TZIP](docs/FORMAT.md) và [kết quả kiểm thử và benchmark](docs/VERIFICATION.md).
