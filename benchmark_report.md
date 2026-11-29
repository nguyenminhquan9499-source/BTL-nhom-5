# Báo cáo kiểm thử và benchmark CPU scheduling

## 1. Kết quả chính

Benchmark dùng đúng file CSV 500.000 tiến trình của nhóm: `testdata/processes_500000.csv`.
Mỗi phép đo chạy 5 lần; bảng ghi **trung vị** của 5 lần đó.

| Phần được đo | Kết quả trung vị |
|---|---:|
| Đọc và kiểm tra CSV | 756,726 ms |
| Tính lịch FCFS | 80,9465 ms |
| Tính lịch SJF | 468,803 ms |

Với file và môi trường đo này, FCFS tính lịch nhanh hơn. SJF mất khoảng **5,79 lần**
thời gian tính của FCFS. Đây chỉ là kết quả của bộ dữ liệu này, không có nghĩa FCFS
luôn nhanh hơn với mọi dữ liệu.

## 2. Thời gian cập nhật bảng và vẽ Gantt

Ứng dụng chỉ đưa **100 dòng mỗi trang** vào bảng. Gantt chỉ vẽ tối đa **300 đoạn**;
với 500.000 tiến trình, các phép đo dưới đây tương ứng đúng với giới hạn đó.

| Thao tác giao diện | Số dòng/đoạn hiển thị | Trung vị |
|---|---:|---:|
| Cập nhật bảng đầu vào | 100 dòng | 33,5985 ms |
| Vẽ nội dung bảng đầu vào | 100 dòng | 0,6805 ms |
| Cập nhật bảng kết quả FCFS | 100 dòng | 36,9945 ms |
| Vẽ nội dung bảng kết quả FCFS | 100 dòng | 11,928 ms |
| Vẽ Gantt FCFS | 300 đoạn đầu | 5,6046 ms |
| Cập nhật bảng kết quả SJF | 100 dòng | 36,416 ms |
| Vẽ nội dung bảng kết quả SJF | 100 dòng | 11,7006 ms |
| Vẽ Gantt SJF | 300 đoạn đầu | 5,7104 ms |

Các số này đo thời gian chương trình cập nhật ListView và vẽ bằng GDI lên bitmap trong
bộ nhớ. Chúng **không tính thời gian màn hình/compositor đưa hình ảnh ra màn hình**.
Vì vậy đây là thời gian xử lý phần giao diện trong code, không phải thời gian người
dùng nhìn thấy hình ảnh xuất hiện trên màn hình.

## 3. Cách đo

- Dữ liệu được đọc từ `testdata/processes_500000.csv` trên repo nhóm, commit `8266b27`;
  benchmark xác nhận có đúng 500.000 tiến trình.
- Đo riêng hàm đọc/xác thực CSV, hai hàm tính FCFS/SJF, hàm cập nhật bảng theo trang,
  phần ListView vẽ nội dung và hàm vẽ Gantt.
- Bảng đầu vào và bảng kết quả được đo trên trang đầu, mỗi trang 100 dòng.
- Gantt đo hàm vẽ thật của ứng dụng; hàm này xét kết quả 500.000 tiến trình và vẽ tối
  đa 300 đoạn đầu theo giới hạn GUI.
- Thời gian cập nhật bảng và vẽ được ghi bằng bộ đo tạm trong bản sao của
  `tongket.cpp`; 
## 4. Cấu hình máy và compiler
- Máy: Acer Nitro 5 mã AN515-54
- Hệ điều hành: Windows 10 
- CPU: Intel Core i5-9300H / i7-9750H 
- RAM :8 GB.
- Compiler đã dùng để đo: g++ 16.1.0 (MSYS2), 64-bit.
- Cờ build: `-std=c++17 -O2`.
## 5. Chạy lại benchmark thuật toán
```powershell
g++ -std=c++17 -O2 test/benchmark.cpp -o test/benchmark.exe -lcomctl32 -lcomdlg32 -lgdi32 -luser32
if ($LASTEXITCODE -eq 0) { .\test\benchmark.exe testdata/processes_500000.csv 500000 }
```

Lệnh dùng cùng file 500.000 tiến trình của nhóm cho cả FCFS và SJF.
