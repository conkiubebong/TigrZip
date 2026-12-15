# TigrZip — bản native Tigr 0.2.0

Bản này không có source Python và không cần Python để chạy. Source CLI, định dạng, điều phối codec, GUI logic viết Tigr. Thư viện gốc libzpaq được tích hợp qua C ABI; cả source thư viện C++ và native bridge đều có trong repo. Libarchive và Zstd là dependency hệ thống; GUI dùng module `tigr_daomaiui`.

## Chế độ nén

- STORE, Zstd, ZPAQ thật.
- TC1 tự chọn payload nhỏ nhất; level >=7 thử cả ZPAQ level 5.
- Solid TAR stream với SHA-256 dữ liệu nguyên bản.
- Benchmark thật trên corpus mã nguồn nhỏ: ZPAQ 18.533 bytes, Zstd 22.852 bytes, 7z 22.283 bytes. Không có RAR encoder trong môi trường kiểm thử, chưa khẳng định thắng RAR5.

## Chạy Linux

    dist/linux-x64/run.sh --version
    dist/linux-x64/run.sh add data.tzip --codec zpaq --level 5 ./folder
    dist/linux-x64/run.sh extract data.tzip -o output
    dist/linux-x64/run.sh extract file.rar -o rar-output

## Build Windows

Cài compiler DaoMai 0.2.13, Visual Studio C++ Build Tools, CMake, libarchive và zstd (ví dụ vcpkg). Chạy `daomai install tigr_daomaiui`, dùng `tools/build.ps1`, xem docs/BUILD.md. GUI DaoMaiUI cần được kiểm thử trên Windows native.

## Giới hạn

- RAR5 compressed thật đã test extraction trên Linux; RAR4 STORE cũng qua test. RAR4 fixture chứa links bị từ chối chủ ý. Không khẳng định full tương thích encrypted/solid/multipart.
- GUI dùng DaoMaiUI thông qua module Tigr, chưa kiểm thử tương tác trực tiếp trên Windows.
- macOS chưa build được vì compiler Tigr v0.2.13 chưa hỗ trợ FFI custom dylib và indirect C call cần thiết.
- TZIP v2 khác TZIP v1 của bản Python trước.
- Không dùng Python cho engine, CLI, GUI hay scripts. Đây là bản phát triển, chưa phải bản phát hành hoàn chỉnh.
