#include "../gui.cpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;

double median(std::vector<double> times) {
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

template <typename Function>
double measureMilliseconds(Function function) {
    const auto start = Clock::now();
    function();
    const auto finish = Clock::now();
    return std::chrono::duration<double, std::milli>(finish - start).count();
}

void printMedian(
    const std::string& label,
    const std::vector<double>& times,
    size_t processCount
) {
    std::cout << label
              << ": n=" << processCount
              << ", trung vi=" << std::fixed << std::setprecision(3)
              << median(times) << " ms"
              << " (5 lan)\n";
}

int main(int argc, char* argv[]) {
    const int repeats = 5;
    const std::string csvPath = argc > 1
        ? argv[1]
        : "testdata/processes_500000.csv";

    try {
        std::vector<Process> processes;
        std::vector<std::string> errors;
        std::vector<double> readTimes;

        // Đo thời gian đọc và kiểm tra CSV 5 lần.
        for (int i = 0; i < repeats; ++i) {
            const double elapsed = measureMilliseconds([&] {
                if (!readCsvProcesses(csvPath, processes, errors)) {
                    std::string message = "Khong doc duoc CSV: " + csvPath;
                    for (const auto& error : errors) {
                        message += "\n- " + error;
                    }
                    throw std::runtime_error(message);
                }
            });
            readTimes.push_back(elapsed);
        }

        if (processes.empty()) {
            throw std::runtime_error("CSV khong co tien trinh nao.");
        }

        std::cout << "File: " << csvPath << "\n";
        printMedian("Doc + kiem tra CSV", readTimes, processes.size());

        // Đo thời gian tính FCFS 5 lần trên cùng dữ liệu.
        std::vector<double> fcfsTimes;
        for (int i = 0; i < repeats; ++i) {
            const double elapsed = measureMilliseconds([&] {
                const ScheduleResult result = run_fcfs(processes);
                if (result.processes.size() != processes.size()) {
                    throw std::runtime_error("FCFS tra ve sai so luong tien trinh.");
                }
            });
            fcfsTimes.push_back(elapsed);
        }
        printMedian("Tinh lich FCFS", fcfsTimes, processes.size());

        // Đo thời gian tính SJF 5 lần trên cùng dữ liệu.
        std::vector<double> sjfTimes;
        for (int i = 0; i < repeats; ++i) {
            const double elapsed = measureMilliseconds([&] {
                const ScheduleResult result = run_sjf(processes);
                if (result.processes.size() != processes.size()) {
                    throw std::runtime_error("SJF tra ve sai so luong tien trinh.");
                }
            });
            sjfTimes.push_back(elapsed);
        }
        printMedian("Tinh lich SJF", sjfTimes, processes.size());

        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << "Loi benchmark: " << error.what() << "\n";
        std::cerr << "Cach dung: benchmark.exe [duong_dan_csv]\n";
        return 1;
    }
}
