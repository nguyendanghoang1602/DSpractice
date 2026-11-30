# Practical Work 2 – Hướng dẫn chạy trên Windows

Bộ bài dùng **C++17** cho Client, Server và chương trình kiểm thử. Không cần mở Ubuntu.

1. Cài MSYS2 từ https://www.msys2.org/ và mở **MSYS2 UCRT64**.
2. Chạy `pacman -Syu`. Nếu Terminal yêu cầu khởi động lại, mở lại UCRT64 và tiếp tục cập nhật. Sau đó cài `pacman -S mingw-w64-ucrt-x86_64-gcc`.
3. Mở thư mục `RPC` bằng VS Code. Dùng Terminal UCRT64 để biên dịch theo các lệnh trong `README.md`.
4. Chạy `./test_rpc.exe` để kiểm tra chương trình. Bộ kiểm thử viết hoàn toàn bằng C++.
5. Mở hai Terminal: chạy Server trước, rồi dùng Client gửi `demo.txt`. So sánh tệp gửi và tệp nhận bằng SHA-256.
6. Đọc báo cáo trong `docs/02.rpc.file.transfer.pdf`. Nếu có phân công công việc của từng thành viên, bổ sung vào `02.rpc.file.transfer.tex` rồi biên dịch lại bằng XeLaTeX.
7. Kiểm tra yêu cầu nộp PDF trên Moodle và đẩy báo cáo lên repository của nhóm theo hướng dẫn giảng viên.

**Lưu ý:** Dự án sử dụng RPC tự xây dựng trên TCP, không phải gRPC hay một framework RPC tiêu chuẩn. Bản C++ đã qua tám bài kiểm thử trên Linux. Chưa có kết quả chạy trực tiếp trên Windows.
