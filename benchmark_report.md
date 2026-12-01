# Báo cáo kiểm thử và benchmark CPU scheduling

## 1. Kết quả chính

Benchmark dùng file CSV 500.000 tiến trình của nhóm: `testdata/processes_500000.csv`.
Mỗi phép đo chạy 5 lần; bảng ghi trung vị của 5 lần đó.

| Phần được đo | Kết quả trung vị |
|---|---:|
| Đọc và kiểm tra CSV | 781,240 ms |
| Tính lịch FCFS | 90,955 ms |
| Tính lịch SJF | 475,390 ms |

Với file và lần đo này, FCFS tính lịch nhanh hơn SJF. SJF mất khoảng **5,23 lần**
thời gian tính của FCFS. Đây là kết quả trên bộ dữ liệu này, không có nghĩa FCFS
luôn nhanh hơn với mọi dữ liệu.

## 2. Cách đo

- Dữ liệu lấy từ `testdata/processes_500000.csv` của nhóm, gồm 500.000 tiến trình.
- Đo riêng thời gian đọc và kiểm tra CSV, tính lịch FCFS, và tính lịch SJF.
- FCFS và SJF dùng cùng danh sách tiến trình đã đọc.
- Mỗi phần chạy 5 lần; kết quả báo cáo là trung vị.
- Benchmark này không đo thời gian cập nhật bảng hoặc vẽ Gantt.

## 3. Chạy lại benchmark

Chạy PowerShell từ thư mục gốc repo:

```powershell
g++ -std=c++17 -O2 test/benchmark.cpp -o test/benchmark.exe -lcomctl32 -lcomdlg32 -lgdi32 -luser32
if ($LASTEXITCODE -eq 0) { .\test\benchmark.exe testdata/processes_500000.csv }
```

Lệnh trên đọc CSV 500.000 tiến trình và đo cả FCFS lẫn SJF.
