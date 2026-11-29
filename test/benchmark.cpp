#include "../gui.cpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

template <typename Function>
double measureMilliseconds(Function function) {
    const auto begin = Clock::now();
    function();
    const auto end = Clock::now();
    return std::chrono::duration<double, std::milli>(end - begin).count();
}

int main(int argc, char* argv[]) {
    const std::string csvPath = argc > 1
        ? argv[1]
        : "testdata/input_500k.csv";
    const size_t maxSjfProcesses = argc > 2
        ? static_cast<size_t>(std::stoull(argv[2]))
        : 10000;
    const int repeats = 5;

    std::vector<double> readTimes;
    std::vector<Process> processes;
    std::vector<std::string> errors;

    for (int i = 0; i < repeats; ++i) {
        readTimes.push_back(measureMilliseconds([&] {
            if (!readCsvProcesses(csvPath, processes, errors)) {
                std::cerr << "Khong doc duoc CSV:\n";
                for (const auto& error : errors) std::cerr << "- " << error << "\n";
                std::exit(1);
            }
        }));
    }

    std::cout << "CSV read + validate: n=" << processes.size()
              << ", median_ms=" << median(readTimes)
              << " (" << repeats << " lan)\n";

    std::vector<double> fcfsTimes;
    for (int i = 0; i < repeats; ++i) {
        fcfsTimes.push_back(measureMilliseconds([&] {
            const ScheduleResult result = run_fcfs(processes);
            if (result.processes.size() != processes.size()) std::exit(2);
        }));
    }
    std::cout << "FCFS compute: n=" << processes.size()
              << ", median_ms=" << median(fcfsTimes)
              << " (" << repeats << " lan)\n";
    std::cout << "UI display: chua do trong benchmark core; can do tren ban GUI "
                 "sau khi TV3/TV4 tich hop.\n";

    if (processes.size() > maxSjfProcesses) {
        std::cout << "SJF compute: SKIP (n vuot nguong an toan "
                  << maxSjfProcesses << ").\n"
                  << "SJF hien tai quet lai toan bo danh sach moi luot. "
                  << "Chi tang nguong sau khi TV2 tich hop ban heap O(n log n).\n";
        return 0;
    }

    std::vector<double> sjfTimes;
    for (int i = 0; i < repeats; ++i) {
        sjfTimes.push_back(measureMilliseconds([&] {
            const ScheduleResult result = run_sjf(processes);
            if (result.processes.size() != processes.size()) std::exit(3);
        }));
    }
    std::cout << "SJF compute: n=" << processes.size()
              << ", median_ms=" << median(sjfTimes)
              << " (" << repeats << " lan)\n";

    return 0;
}
