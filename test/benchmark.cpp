#include "../gui.cpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;

static double median(std::vector<double> times) {
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

template <typename Function>
static double measureMilliseconds(Function function) {
    const auto start = Clock::now();
    function();
    const auto finish = Clock::now();
    return std::chrono::duration<double, std::milli>(finish - start).count();
}

static size_t readLimit(const char* text) {
    size_t used = 0;
    const unsigned long long value = std::stoull(text, &used);
    if (text[used] != '\0') {
        throw std::invalid_argument("Nguong SJF phai la so nguyen duong.");
    }
    return static_cast<size_t>(value);
}

static void printMedian(
    const std::string& label,
    const std::vector<double>& times,
    size_t processCount
) {
    std::cout << label
              << ": n=" << processCount
              << ", trung_vi=" << std::fixed << std::setprecision(3)
              << median(times) << " ms"
              << " (" << times.size() << " lan)\n";
}

int main(int argc, char* argv[]) {
    constexpr int repeats = 5;
    const std::string csvPath = argc > 1
        ? argv[1]
        : "testdata/processes_500000.csv";

    // Mặc định cho phép chạy SJF đến 500.000 tiến trình.
    // Có thể truyền ngưỡng khác ở đối số thứ hai để giới hạn thời gian chạy.
    size_t maxSjfProcesses = 500000;

    try {
        if (argc > 2) {
            maxSjfProcesses = readLimit(argv[2]);
        }

        std::vector<Process> processes;
        std::vector<std::string> errors;
        std::vector<double> readTimes;
        readTimes.reserve(repeats);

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

        std::vector<double> fcfsTimes;
        fcfsTimes.reserve(repeats);
        for (int i = 0; i < repeats; ++i) {
            ScheduleResult result;
            const double elapsed = measureMilliseconds([&] {
                result = run_fcfs(processes);
            });
            if (result.processes.size() != processes.size()) {
                throw std::runtime_error("FCFS tra ve sai so luong tien trinh.");
            }
            fcfsTimes.push_back(elapsed);
        }
        printMedian("Tinh lich FCFS", fcfsTimes, processes.size());

        if (processes.size() > maxSjfProcesses) {
            std::cout << "Tinh lich SJF: bo qua vi co " << processes.size()
                      << " tien trinh, vuot nguong " << maxSjfProcesses << ".\n";
            return 0;
        }

        std::vector<double> sjfTimes;
        sjfTimes.reserve(repeats);
        for (int i = 0; i < repeats; ++i) {
            ScheduleResult result;
            const double elapsed = measureMilliseconds([&] {
                result = run_sjf(processes);
            });
            if (result.processes.size() != processes.size()) {
                throw std::runtime_error("SJF tra ve sai so luong tien trinh.");
            }
            sjfTimes.push_back(elapsed);
        }
        printMedian("Tinh lich SJF", sjfTimes, processes.size());

        std::cout << "Ghi chu: chuong trinh nay khong do thoi gian cap nhat bang "
                     "hoac ve Gantt.\n";
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << "Loi benchmark: " << error.what() << "\n";
        std::cerr << "Cach dung: benchmark.exe [duong_dan_csv] [nguong_SJF]\n";
        return 1;
    }
}
