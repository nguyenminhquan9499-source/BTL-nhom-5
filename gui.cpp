
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <algorithm>
#include <climits>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <initializer_list>
#include <chrono>
#include <queue>
#include <unordered_map>

// =====================================================================
// 1. HỢP ĐỒNG DỮ LIỆU 
// =====================================================================
struct Process { std::string pid; int arrival_time; int burst_time; };
struct Segment { enum Type { PROCESS, IDLE } type; std::string pid; int start_time, end_time; };
struct ProcessResult {
    std::string pid;
    int arrival_time, burst_time, start_time, completion_time, waiting_time, turnaround_time, response_time;
};
struct Averages { double average_waiting_time = 0, average_turnaround_time = 0, average_response_time = 0; };
struct ScheduleResult {
    std::string algorithm;
    std::vector<Segment> segments;
    std::vector<ProcessResult> processes;
    Averages averages;
};

// =====================================================================
// 2. THUẬT TOÁN FCFS VÀ SJF (cùng trả về ScheduleResult cho GUI).
// =====================================================================
static ScheduleResult run_fcfs(const std::vector<Process>& ps) {
    if (ps.empty()) throw std::invalid_argument("Chưa có tiến trình để lập lịch.");
    ScheduleResult result;
    result.algorithm = "FCFS";

    // Sắp theo arrival; stable_sort giữ thứ tự CSV khi arrival bằng nhau.
    std::vector<size_t> order(ps.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t left, size_t right) {
        return ps[left].arrival_time < ps[right].arrival_time;
        });

    std::vector<ProcessResult> byInputOrder(ps.size());
    long long currentTime = 0;
    long double totalWaiting = 0, totalTurnaround = 0, totalResponse = 0;
    for (size_t index : order) {
        const Process& p = ps[index];
        if (currentTime < p.arrival_time) {
            result.segments.push_back({ Segment::IDLE, "", (int)currentTime, p.arrival_time });
            currentTime = p.arrival_time;
        }
        const long long start = currentTime;
        const long long completion = start + p.burst_time;
        if (start > INT_MAX || completion > INT_MAX)
            throw std::overflow_error("Tổng thời gian mô phỏng vượt giới hạn; hãy dùng dữ liệu nhỏ hơn.");

        const int waiting = (int)(start - p.arrival_time);
        const int turnaround = (int)(completion - p.arrival_time);
        const int response = waiting; // CPU burst không bị ngắt nên response = waiting.
        result.segments.push_back({ Segment::PROCESS, p.pid, (int)start, (int)completion });
        byInputOrder[index] = { p.pid, p.arrival_time, p.burst_time, (int)start,
                               (int)completion, waiting, turnaround, response };
        totalWaiting += waiting;
        totalTurnaround += turnaround;
        totalResponse += response;
        currentTime = completion;
    }

    // Bảng kết quả giữ thứ tự dòng CSV để dễ đối chiếu với dữ liệu nhập.
    result.processes = std::move(byInputOrder);
    const long double count = static_cast<long double>(result.processes.size());
    result.averages = { (double)(totalWaiting / count),
                       (double)(totalTurnaround / count),
                       (double)(totalResponse / count) };
    return result;
}

// SJF không độc quyền tối ưu O(n log n) dùng hàng đợi ưu tiên (Min-Heap).
// Chỉ đưa tiến trình đã đến vào hàng đợi sẵn sàng; tie theo arrival_time rồi thứ tự dòng CSV.
ScheduleResult run_sjf(const std::vector<Process>& ps) {
    if (ps.empty()) throw std::invalid_argument("Chưa có tiến trình để lập lịch.");

    const size_t n = ps.size();
    ScheduleResult result;
    result.algorithm = "SJF";

    // 1. Sắp xếp chỉ số tiến trình theo arrival_time tăng dần (giữ nguyên thứ tự CSV nếu bằng nhau).
    std::vector<size_t> order(n);
    for (size_t i = 0; i < n; ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t left, size_t right) {
        return ps[left].arrival_time < ps[right].arrival_time;
        });

    // 2. Bộ so sánh cho Min-Heap: trả về true nếu 'a' có độ ưu tiên THẤP hơn 'b'.
    auto cmp = [&](size_t a, size_t b) {
        if (ps[a].burst_time != ps[b].burst_time)
            return ps[a].burst_time > ps[b].burst_time;         // burst_time nhỏ hơn ưu tiên hơn
        if (ps[a].arrival_time != ps[b].arrival_time)
            return ps[a].arrival_time > ps[b].arrival_time;     // arrival_time sớm hơn ưu tiên hơn
        return a > b;                                           // thứ tự dòng CSV nhỏ hơn ưu tiên hơn
        };
    std::priority_queue<size_t, std::vector<size_t>, decltype(cmp)> readyQueue(cmp);

    std::vector<ProcessResult> byInputOrder(n);
    size_t nextIdx = 0;         // Vị trí tiến trình tiếp theo trong mảng 'order' chưa vào hàng đợi
    size_t completedCount = 0;  // Số tiến trình đã hoàn thành
    long long currentTime = 0;
    long double totalWaiting = 0, totalTurnaround = 0, totalResponse = 0;

    while (completedCount < n) {
        // Nạp tất cả tiến trình đã đến tính đến thời điểm currentTime vào hàng đợi sẵn sàng
        while (nextIdx < n && ps[order[nextIdx]].arrival_time <= currentTime) {
            readyQueue.push(order[nextIdx]);
            ++nextIdx;
        }

        // Nếu hàng đợi rỗng (CPU rảnh): nhảy tới arrival_time của tiến trình kế tiếp
        if (readyQueue.empty()) {
            const int nextArrival = ps[order[nextIdx]].arrival_time;
            if (currentTime > INT_MAX)
                throw std::overflow_error("Tổng thời gian mô phỏng vượt giới hạn kiểu int.");
            if (currentTime < nextArrival) {
                result.segments.push_back({ Segment::IDLE, "", static_cast<int>(currentTime), nextArrival });
                currentTime = nextArrival;
            }
            continue;
        }

        // Lấy tiến trình ngắn nhất ra chạy một mạch đến khi hoàn thành
        const size_t index = readyQueue.top();
        readyQueue.pop();

        const Process& p = ps[index];
        const long long start = currentTime;
        const long long completion = start + p.burst_time;
        if (start > INT_MAX || completion > INT_MAX)
            throw std::overflow_error("Tổng thời gian mô phỏng vượt giới hạn; hãy dùng dữ liệu nhỏ hơn.");

        const int waiting = static_cast<int>(start - p.arrival_time);
        const int turnaround = static_cast<int>(completion - p.arrival_time);
        const int response = waiting; // Một CPU burst, không bị ngắt.

        result.segments.push_back({ Segment::PROCESS, p.pid,
                                   static_cast<int>(start), static_cast<int>(completion) });
        byInputOrder[index] = { p.pid, p.arrival_time, p.burst_time,
                               static_cast<int>(start), static_cast<int>(completion),
                               waiting, turnaround, response };

        totalWaiting += waiting;
        totalTurnaround += turnaround;
        totalResponse += response;
        currentTime = completion;
        ++completedCount;
    }

    result.processes = std::move(byInputOrder); // Trả bảng theo thứ tự input/CSV.
    const long double count = static_cast<long double>(n);
    result.averages = { static_cast<double>(totalWaiting / count),
                       static_cast<double>(totalTurnaround / count),
                       static_cast<double>(totalResponse / count) };
    return result;
}

// =====================================================================
// 3. TIỆN ÍCH + KIỂM TRA DỮ LIỆU NHẬP
// =====================================================================
static std::wstring W(const std::string& s) {
    if (s.empty()) return L"";

    int size = MultiByteToWideChar(
        CP_UTF8, 0, s.c_str(), -1, nullptr, 0
    );
    if (size <= 0) return L"";

    std::wstring result(size, L'\0');

    int written = MultiByteToWideChar(
        CP_UTF8, 0, s.c_str(), -1, &result[0], size
    );
    if (written <= 0) return L"";

    result.resize(written - 1);
    return result;
}

static std::string U(const std::wstring& w) {
    if (w.empty()) return "";

    int size = WideCharToMultiByte(
        CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr
    );
    if (size <= 0) return "";

    std::string result(size, '\0');

    int written = WideCharToMultiByte(
        CP_UTF8, 0, w.c_str(), -1, &result[0], size, nullptr, nullptr
    );
    if (written <= 0) return "";

    result.resize(written - 1);
    return result;
}
static std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n"), e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}
static bool parseInt(const std::string& s, int& out) {
    std::string t = trim(s); if (t.empty()) return false;
    try { size_t pos; long v = std::stol(t, &pos); if (pos != t.size()) return false; out = (int)v; return true; }
    catch (...) { return false; }
}
struct RawRow { std::string pid, arrival, burst; };
static std::vector<std::string> validate(const std::vector<RawRow>& rows, std::vector<Process>& procs) {
    std::vector<std::string> err; procs.clear();
    if (rows.empty()) { err.push_back("Chưa có tiến trình nào."); return err; }
    std::set<std::string> seen;
    for (size_t i = 0; i < rows.size(); ++i) {
        std::string n = "Dòng " + std::to_string(i + 1), pid = trim(rows[i].pid);
        if (pid.empty()) { err.push_back(n + ": pid rỗng."); continue; }
        if (!seen.insert(pid).second) err.push_back(n + ": pid '" + pid + "' bị trùng.");
        int a, b;
        if (!parseInt(rows[i].arrival, a) || a < 0) { err.push_back(n + " (" + pid + "): arrival_time phải là số nguyên >= 0."); continue; }
        if (!parseInt(rows[i].burst, b) || b <= 0) { err.push_back(n + " (" + pid + "): burst_time phải là số nguyên > 0."); continue; }
        procs.push_back({ pid, a, b });
    }
    return err;
}
// =====================================================================
// Hàm đọc tiến trình từ file CSV
// =====================================================================
// Tách một dòng CSV, hỗ trợ dấu phẩy và ngoặc kép trong ô.
static bool parseCsvRow(
    const std::string& text,
    std::vector<std::string>& cells
) {
    cells.clear();

    std::string cell;
    bool quoted = false;
    bool closedQuote = false;

    for (size_t i = 0; i < text.size(); ++i) {
        char ch = text[i];

        if (quoted) {
            if (ch == '"') {
                // Hai dấu "" liên tiếp bên trong ô có nghĩa là một dấu "
                if (i + 1 < text.size() && text[i + 1] == '"') {
                    cell += '"';
                    ++i;
                }
                else {
                    quoted = false;
                    closedQuote = true;
                }
            }
            else {
                cell += ch;
            }
        }
        else if (ch == ',') {
            cells.push_back(trim(cell));
            cell.clear();
            closedQuote = false;
        }
        else if (ch == '"' && trim(cell).empty() && !closedQuote) {
            cell.clear();
            quoted = true;
        }
        else if (closedQuote && ch != ' ' && ch != '\t') {
            return false;
        }
        else if (!closedQuote) {
            cell += ch;
        }
    }

    if (quoted) return false;  // Dấu ngoặc kép mở nhưng chưa đóng

    cells.push_back(trim(cell));
    return true;
}

// Đọc CSV và kiểm tra dữ liệu. GUI và Test.cpp đều gọi hàm này.
static bool readCsvProcesses(
    const std::filesystem::path& path,
    std::vector<Process>& processes,
    std::vector<std::string>& errors
) {
    processes.clear();
    errors.clear();

    std::ifstream file(path, std::ios::binary);
    std::string line;

    if (!file || !std::getline(file, line)) {
        errors.push_back("Không đọc được file hoặc file rỗng.");
        return false;
    }

    // Bỏ UTF-8 BOM nếu file có.
    if (line.size() >= 3 &&
        (unsigned char)line[0] == 0xEF &&
        (unsigned char)line[1] == 0xBB &&
        (unsigned char)line[2] == 0xBF) {
        line.erase(0, 3);
    }

    std::vector<std::string> headers;
    if (!parseCsvRow(line, headers)) {
        errors.push_back("Dòng tiêu đề CSV có dấu ngoặc kép sai.");
        return false;
    }

    int pidCol = -1;
    int arrivalCol = -1;
    int burstCol = -1;

    for (int i = 0; i < (int)headers.size(); ++i) {
        if (headers[i] == "pid") pidCol = i;
        if (headers[i] == "arrival_time") arrivalCol = i;
        if (headers[i] == "burst_time") burstCol = i;
    }

    if (pidCol < 0 || arrivalCol < 0 || burstCol < 0) {
        errors.push_back("CSV cần có cột pid, arrival_time, burst_time.");
        return false;
    }

    std::vector<RawRow> rows;
    int lineNumber = 1;
    // Bắt đầu đo thời gian đọc dữ liệu
    auto readStart = std::chrono::steady_clock::now();

    while (std::getline(file, line)) {
        ++lineNumber;

        if (trim(line).empty())
            continue;

        std::vector<std::string> cells;
        if (!parseCsvRow(line, cells)) {
            errors.push_back(
                "Dòng " + std::to_string(lineNumber) +
                " có dấu ngoặc kép sai."
            );
            return false;
        }

        auto getCell = [&](int column) {
            return column < (int)cells.size()
                ? cells[column]
                : std::string();
            };

        rows.push_back({
            getCell(pidCol),
            getCell(arrivalCol),
            getCell(burstCol)
            });
    }


    // THÊM: Kết thúc đo thời gian đọc CSV
    auto readEnd = std::chrono::steady_clock::now();

    double readTime = std::chrono::duration<double, std::milli>(
        readEnd - readStart
    ).count();
    auto validateStart = std::chrono::steady_clock::now();

    errors = validate(rows, processes);

    auto validateEnd = std::chrono::steady_clock::now();

    double validateTime = std::chrono::duration<double, std::milli>(
        validateEnd - validateStart
    ).count();

    wchar_t timingMessage[256];

    swprintf_s(
        timingMessage,
        256,
        L"CSV read time: %.2f ms | Validation time: %.2f ms\n",
        readTime,
        validateTime
    );

    OutputDebugStringW(timingMessage);

    if (!errors.empty())
        processes.clear();

    return errors.empty();
}
// =====================================================================
// 4. GUI
// =====================================================================
enum {
    ID_PID = 101, ID_AT, ID_BT, ID_ADD, ID_DEL, ID_CLR,
    ID_OPEN, ID_ALGO, ID_RUN, ID_EXPORT, ID_INLIST, ID_RESLIST,
    ID_IN_PREV, ID_IN_NEXT, ID_RES_PREV, ID_RES_NEXT,
    ID_COMPARE, ID_CMPLIST
};
static HWND hPid, hAt, hBt, hInList, hResList, hAlgo, hCmpList;   // hCmpList: bảng so sánh FCFS và SJF
// Biến quản lý phân trang bảng đầu vào
static HWND hInPageLabel;
static HWND hResPageLabel;
static const size_t PAGE_SIZE = 100;
static size_t g_inputPage = 0;
static size_t g_resultPage = 0;
static ScheduleResult g_result; static bool g_has = false;
// Lưu toàn bộ dữ liệu đầu vào, không phụ thuộc số dòng đang hiển thị
static std::vector<RawRow> g_inputRows;
static const RECT kGantt = { 10, 215, 975, 335 };   // vùng vẽ Gantt

static HWND mk(HWND p, const wchar_t* cls, const wchar_t* txt, DWORD style, int x, int y, int w, int h, int id = 0, DWORD ex = 0) {
    HWND c = CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | style, x, y, w, h, p, (HMENU)(INT_PTR)id, GetModuleHandle(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return c;
}
static void addCols(HWND lv, const std::vector<const wchar_t*>& names, int width) {
    for (int i = 0; i < (int)names.size(); ++i) {
        LVCOLUMNW c{}; c.mask = LVCF_TEXT | LVCF_WIDTH; c.pszText = (LPWSTR)names[i]; c.cx = width;
        SendMessageW(lv, LVM_INSERTCOLUMNW, i, (LPARAM)&c);
    }
}
static void addRow(HWND lv, const std::vector<std::wstring>& cells) {
    LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = ListView_GetItemCount(lv); it.pszText = (LPWSTR)cells[0].c_str();
    int r = (int)SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it);
    for (int c = 1; c < (int)cells.size(); ++c) {
        LVITEMW s{}; s.iSubItem = c; s.pszText = (LPWSTR)cells[c].c_str();
        SendMessageW(lv, LVM_SETITEMTEXTW, r, (LPARAM)&s);
    }
}
// Hiển thị tối đa 100 dòng trên mỗi trang
static void showInputPage() {
    ListView_DeleteAllItems(hInList);

    size_t totalRows = g_inputRows.size();

    size_t totalPages = (totalRows + PAGE_SIZE - 1) / PAGE_SIZE;

    if (totalPages == 0) {
        g_inputPage = 0;
    }
    else if (g_inputPage >= totalPages) {
        g_inputPage = totalPages - 1;
    }

    size_t start = g_inputPage * PAGE_SIZE;
    size_t end = std::min(start + PAGE_SIZE, totalRows);

    for (size_t i = start; i < end; ++i) {
        const auto& p = g_inputRows[i];

        addRow(hInList, {
            W(p.pid),
            W(p.arrival),
            W(p.burst)
            });
    }

    if (hInPageLabel) {
        std::wstring text =
            L"Trang " + std::to_wstring(g_inputPage + 1) +
            L"/" + std::to_wstring(std::max(size_t(1), totalPages)) +
            L" | Tổng: " + std::to_wstring(totalRows);

        SetWindowTextW(hInPageLabel, text.c_str());
    }
}
static std::string cellText(HWND lv, int row, int col) {
    wchar_t buf[256] = L""; ListView_GetItemText(lv, row, col, buf, 256); return U(buf);
}
static std::string editText(HWND e) { wchar_t b[256]; GetWindowTextW(e, b, 256); return U(b); }
static void msg(HWND h, const std::string& t, const wchar_t* title, UINT icon) { MessageBoxW(h, W(t).c_str(), title, MB_OK | icon); }

static void resetOutput(HWND hwnd) {
    g_has = false;
    g_resultPage = 0;

    ListView_DeleteAllItems(hResList);
    ListView_DeleteAllItems(hCmpList);   // dữ liệu hoặc thuật toán đổi thì xóa luôn bảng so sánh cũ

    if (hResPageLabel) {
        SetWindowTextW(
            hResPageLabel,
            L"Trang 1/1 | Tổng: 0"
        );
    }

    InvalidateRect(hwnd, &kGantt, TRUE);
}
// Hàm đọc CSV .
static void openCsv(HWND hwnd) {
    // Mở hộp thoại để chọn file CSV
    wchar_t path[MAX_PATH] = L"";

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"CSV (*.csv)\0*.csv\0";
    ofn.Flags = OFN_FILEMUSTEXIST;

    if (!GetOpenFileNameW(&ofn)) return;

    // Đọc và kiểm tra dữ liệu trong file
    std::vector<Process> processes;
    std::vector<std::string> errors;

    if (!readCsvProcesses(
        std::filesystem::path(path),
        processes,
        errors
    )) {
        std::string message;

        for (const auto& error : errors) {
            message += error + "\n";
        }

        msg(hwnd, message, L"Lỗi đọc CSV", MB_ICONERROR);
        return;
    }

    // Đưa dữ liệu hợp lệ lên bảng trong GUI
// Lưu toàn bộ dữ liệu CSV vào bộ nhớ
    g_inputRows.clear();

    for (const auto& p : processes) {
        g_inputRows.push_back({
            p.pid,
            std::to_string(p.arrival_time),
            std::to_string(p.burst_time)
            });
    }

    // Xóa dữ liệu đang hiển thị
   // Hiển thị trang đầu tiên, mỗi trang tối đa 100 dòng
    g_inputPage = 0;
    showInputPage();

    resetOutput(hwnd);
}

// Hiển thị một trang kết quả, tối đa 100 tiến trình
static void showResultPage() {
    ListView_DeleteAllItems(hResList);

    size_t totalRows = g_result.processes.size();
    size_t totalPages = (totalRows + PAGE_SIZE - 1) / PAGE_SIZE;

    if (totalPages == 0) {
        g_resultPage = 0;
    }
    else if (g_resultPage >= totalPages) {
        g_resultPage = totalPages - 1;
    }

    size_t start = g_resultPage * PAGE_SIZE;
    size_t end = std::min(start + PAGE_SIZE, totalRows);

    // Chỉ thêm các tiến trình thuộc trang hiện tại
    for (size_t i = start; i < end; ++i) {
        const auto& p = g_result.processes[i];

        addRow(hResList, {
            W(p.pid),
            std::to_wstring(p.arrival_time),
            std::to_wstring(p.burst_time),
            std::to_wstring(p.start_time),
            std::to_wstring(p.completion_time),
            std::to_wstring(p.waiting_time),
            std::to_wstring(p.turnaround_time),
            std::to_wstring(p.response_time)
            });
    }

    // Chỉ hiển thị dòng trung bình ở trang cuối
    if (totalPages == 0 || g_resultPage + 1 == totalPages) {
        wchar_t a[32], b[32], c[32];

        swprintf_s(a, 32, L"%.2f",
            g_result.averages.average_waiting_time);
        swprintf_s(b, 32, L"%.2f",
            g_result.averages.average_turnaround_time);
        swprintf_s(c, 32, L"%.2f",
            g_result.averages.average_response_time);

        addRow(hResList, {
            L"TRUNG BÌNH", L"", L"", L"", L"", a, b, c
            });
    }

    // Cập nhật số trang
    if (hResPageLabel) {
        std::wstring text =
            L"Trang " + std::to_wstring(g_resultPage + 1) +
            L"/" + std::to_wstring(std::max(size_t(1), totalPages)) +
            L" | Tổng: " + std::to_wstring(totalRows);

        SetWindowTextW(hResPageLabel, text.c_str());
    }
}

// Đưa bảng kết quả về trang đầu tiên sau mỗi lần chạy
static void fillTable() {
    g_resultPage = 0;
    showResultPage();
}


static void run(HWND hwnd) {
    std::vector<Process> procs;
    auto errs = validate(g_inputRows, procs);
    if (!errs.empty()) { std::string m; for (auto& e : errs) m += e + "\n"; msg(hwnd, m, L"Dữ liệu không hợp lệ", MB_ICONERROR); return; }
    try {
        auto computeStart = std::chrono::steady_clock::now();

        g_result = (SendMessageW(hAlgo, CB_GETCURSEL, 0, 0) == 0)
            ? run_fcfs(procs)
            : run_sjf(procs);

        auto computeEnd = std::chrono::steady_clock::now();

        double computeTime = std::chrono::duration<double, std::milli>(
            computeEnd - computeStart
        ).count();

        wchar_t computeMessage[128];

        swprintf_s(
            computeMessage,
            128,
            L"Computation time: %.2f ms\n",
            computeTime
        );

        OutputDebugStringW(computeMessage);
        g_has = true;
        fillTable();
        InvalidateRect(hwnd, &kGantt, TRUE);
    }
    catch (const std::exception& e) {
        resetOutput(hwnd);
        msg(hwnd, e.what(), L"Chưa chạy được thuật toán", MB_ICONINFORMATION);
    }
}
// ---------------------------------------------------------------------
// compareAlgorithms(): nút "So sánh FCFS và SJF" (chức năng mới của TV4).
// Chạy CẢ HAI thuật toán trên CÙNG một danh sách đã validate (toàn bộ g_inputRows,
// không chỉ trang đang hiển thị). Chỉ đo thời gian phần tính thuật toán
// (không tính đọc file, vẽ Gantt, cập nhật bảng). Mỗi thuật toán chạy kReps lần, lấy TRUNG VỊ.
// ---------------------------------------------------------------------
static void compareAlgorithms(HWND hwnd) {
    std::vector<Process> procs; auto errs = validate(g_inputRows, procs);
    if (!errs.empty()) { std::string m; for (auto& e : errs) m += e + "\n"; msg(hwnd, m, L"Dữ liệu không hợp lệ", MB_ICONERROR); return; }
    try {
        // Số lần chạy lặp: dữ liệu nhỏ chạy tối đa 1.000.000 lần cho số đo ổn định.
        // Cả hai thuật toán đều O(n log n) nên giảm số lần theo n*log2(n)
        // (tổng công việc kReps * n * (log2 n + 1) <= 100 triệu), ít nhất 1 lần.
        const unsigned long long n = procs.size();
        unsigned long long lg = 1; for (unsigned long long t = n; t > 1; t >>= 1) ++lg;
        const int kReps = (int)std::min<unsigned long long>(1000000ULL, std::max<unsigned long long>(1ULL, 100000000ULL / (n * lg)));
        HCURSOR oldCur = SetCursor(LoadCursor(nullptr, IDC_WAIT));
        auto bench = [&](ScheduleResult(*fn)(const std::vector<Process>&)) {
            std::vector<double> ms; ScheduleResult res;
            for (int i = 0; i < kReps; ++i) {
                auto t0 = std::chrono::steady_clock::now();
                res = fn(procs);                                // CHỈ phần tính toán
                auto t1 = std::chrono::steady_clock::now();
                ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
            }
            std::sort(ms.begin(), ms.end());
            return std::make_pair(ms[ms.size() / 2], res);      // phần tử giữa = trung vị
            };
        auto f = bench(run_fcfs), s = bench(run_sjf);
        SetCursor(oldCur);
        ListView_DeleteAllItems(hCmpList);
        auto num = [](double v, int prec) { wchar_t t[48]; swprintf(t, 48, L"%.*f", prec, v); return std::wstring(t); };
        auto ms = [&](double v) { return num(v, v >= 1.0 ? 3 : 6); };
        addRow(hCmpList, { L"Số lần chạy",   std::to_wstring(kReps),                          std::to_wstring(kReps) });
        addRow(hCmpList, { L"ms (trung vị)", ms(f.first),                                     ms(s.first) });
        addRow(hCmpList, { L"TB waiting",    num(f.second.averages.average_waiting_time, 2),    num(s.second.averages.average_waiting_time, 2) });
        addRow(hCmpList, { L"TB turnaround", num(f.second.averages.average_turnaround_time, 2), num(s.second.averages.average_turnaround_time, 2) });
        addRow(hCmpList, { L"TB response",   num(f.second.averages.average_response_time, 2),   num(s.second.averages.average_response_time, 2) });
    }
    catch (const std::exception& e) {
        SetCursor(LoadCursor(nullptr, IDC_ARROW));
        ListView_DeleteAllItems(hCmpList);
        msg(hwnd, e.what(), L"Chưa so sánh được", MB_ICONINFORMATION);
    }
}
static std::string csvEscape(const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) return value;
    std::string escaped = "\"";
    for (char ch : value) {
        if (ch == '\"') escaped += "\"\"";
        else escaped += ch;
    }
    escaped += "\"";
    return escaped;
}

static void writeCsvRow(
    std::ofstream& file,
    std::initializer_list<std::string> cells
) {
    bool firstCell = true;
    for (const auto& cell : cells) {
        if (!firstCell) file << ",";
        file << csvEscape(cell);
        firstCell = false;
    }
    file << "\n";
}

static void writeScheduleResult(
    std::ofstream& file,
    const ScheduleResult& result
) {
    // Tên các cột
    writeCsvRow(file, {
        "record_type", "algorithm", "pid", "segment_type",
        "start_time", "end_time", "arrival_time", "burst_time",
        "completion_time", "waiting_time", "turnaround_time",
        "response_time", "average_waiting_time",
        "average_turnaround_time", "average_response_time"
        });

    // Các đoạn Gantt
    for (const auto& s : result.segments) {
        writeCsvRow(file, {
            "SEGMENT",
            result.algorithm,
            s.pid,
            s.type == Segment::PROCESS ? "PROCESS" : "IDLE",
            std::to_string(s.start_time),
            std::to_string(s.end_time),
            "", "", "", "", "", "", "", "", ""
            });
    }

    // Kết quả từng tiến trình
    for (const auto& p : result.processes) {
        writeCsvRow(file, {
            "PROCESS", result.algorithm, p.pid,
            "", std::to_string(p.start_time), "",
            std::to_string(p.arrival_time),
            std::to_string(p.burst_time),
            std::to_string(p.completion_time),
            std::to_string(p.waiting_time),
            std::to_string(p.turnaround_time),
            std::to_string(p.response_time),
            "", "", ""
            });
    }

    // Các giá trị trung bình
    writeCsvRow(file, {
        "AVERAGES", result.algorithm,
        "", "", "", "", "", "", "", "", "", "",
        std::to_string(result.averages.average_waiting_time),
        std::to_string(result.averages.average_turnaround_time),
        std::to_string(result.averages.average_response_time)
        });
}
//  hàm ghi CSV .
static void exportCsv(HWND hwnd) {
    if (!g_has) {
        msg(hwnd, "Hãy bấm Chạy trước.",
            L"Chưa có kết quả", MB_ICONINFORMATION);
        return;
    }

    wchar_t path[MAX_PATH] = L"ketqua.csv";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"CSV (*.csv)\0*.csv\0";
    ofn.lpstrDefExt = L"csv";
    ofn.Flags = OFN_OVERWRITEPROMPT;

    if (!GetSaveFileNameW(&ofn)) return;

    std::ofstream file{ std::filesystem::path(path) };
    if (!file) {
        msg(hwnd, "Không ghi được file.",
            L"Lỗi CSV", MB_ICONERROR);
        return;
    }

    writeScheduleResult(file, g_result);

    if (!file) {
        msg(hwnd, "Có lỗi khi ghi CSV.",
            L"Lỗi CSV", MB_ICONERROR);
        return;
    }

    msg(hwnd, "Đã xuất kết quả CSV.",
        L"Hoàn tất", MB_ICONINFORMATION);
}
// ---- Vẽ Gantt chart
static void drawGantt(HDC dc) {
    HGDIOBJ oldFont = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);

    TextOutW(dc, 10, 195, L"3. Gantt chart", 14);

    if (g_has && !g_result.segments.empty()) {
        const int x0 = kGantt.left + 10;
        const int y0 = kGantt.top + 25;
        const int h = 45;
        const int chartWidth = kGantt.right - kGantt.left - 20;

        int total = 0;
        for (const auto& s : g_result.segments) {
            total = std::max(total, s.end_time);
        }

        if (total <= 0) {
            SelectObject(dc, oldFont);
            return;
        }
        static const COLORREF pal[] = {
            RGB(76,120,168), RGB(245,133,24),
            RGB(84,162,75), RGB(228,87,86),
            RGB(114,183,178), RGB(178,121,162),
            RGB(238,202,59), RGB(157,117,93)
        };

        // Lưu màu tương ứng với từng PID để tìm kiếm nhanh
        std::unordered_map<std::string, size_t> colorMap;
        size_t nextColor = 0;

        // Chỉ vẽ tối đa 300 đoạn để tránh quá tải giao diện
        const size_t MAX_DRAW_SEGMENTS = 300;
        size_t drawCount = std::min(
            g_result.segments.size(),
            MAX_DRAW_SEGMENTS
        );

        // Thời điểm kết thúc của đoạn cuối cùng đang hiển thị
        int visibleEnd = g_result.segments[drawCount - 1].end_time;

        // Tính tỷ lệ theo 300 đoạn đang hiển thị
        double unit = double(chartWidth) / visibleEnd;
        for (size_t i = 0; i < drawCount; ++i) {
            const auto& s = g_result.segments[i];

            int xs = x0 + static_cast<int>(s.start_time * unit);
            int xe = x0 + static_cast<int>(s.end_time * unit);

            // Bỏ qua đoạn quá nhỏ hoặc không có chiều rộng
            if (xe <= xs) {
                xe = xs + 1;
            }

            RECT rc = { xs, y0, xe, y0 + h };

            COLORREF col = RGB(189, 189, 189);
            std::wstring label = L"IDLE";
            COLORREF txt = RGB(0, 0, 0);

            if (s.type == Segment::PROCESS) {
                auto it = colorMap.find(s.pid);

                if (it == colorMap.end()) {
                    it = colorMap.emplace(
                        s.pid,
                        nextColor++
                    ).first;
                }

                col = pal[it->second % 8];
                label = W(s.pid);
                txt = RGB(255, 255, 255);
            }

            HBRUSH br = CreateSolidBrush(col);
            FillRect(dc, &rc, br);
            DeleteObject(br);

            FrameRect(
                dc,
                &rc,
                (HBRUSH)GetStockObject(BLACK_BRUSH)
            );

            // Chỉ ghi PID nếu đoạn đủ rộng để hiển thị
            if (xe - xs >= 30) {
                SetTextColor(dc, txt);
                DrawTextW(
                    dc,
                    label.c_str(),
                    -1,
                    &rc,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE
                );
            }

            SetTextColor(dc, RGB(0, 0, 0));

            // Chỉ ghi mốc thời gian ở đoạn đầu
            if (i == 0) {
                std::wstring t = std::to_wstring(s.start_time);
                TextOutW(
                    dc,
                    xs - 4,
                    y0 + h + 4,
                    t.c_str(),
                    (int)t.size()
                );
            }
        }

        // Mốc thời gian kết thúc toàn bộ biểu đồ
        std::wstring t = std::to_wstring(visibleEnd);
        TextOutW(
            dc,
            x0 + chartWidth - 4,
            y0 + h + 4,
            t.c_str(),
            (int)t.size()
        );

        // Thông báo nếu biểu đồ chưa vẽ hết các đoạn
        if (g_result.segments.size() > MAX_DRAW_SEGMENTS) {
            std::wstring notice =
                L"Chi hien thi 300/" +
                std::to_wstring(g_result.segments.size()) +
                L" doan. Xuat CSV de xem day du.";

            TextOutW(
                dc,
                x0,
                y0 + h + 25,
                notice.c_str(),
                (int)notice.size()
            );
        }
    }

    SelectObject(dc, oldFont);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        INITCOMMONCONTROLSEX ic{ sizeof(ic), ICC_LISTVIEW_CLASSES }; InitCommonControlsEx(&ic);
        mk(hwnd, L"STATIC", L"pid", 0, 10, 10, 80, 18);
        mk(hwnd, L"STATIC", L"arrival_time", 0, 100, 10, 80, 18);
        mk(hwnd, L"STATIC", L"burst_time", 0, 190, 10, 80, 18);
        hPid = mk(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 10, 30, 80, 24, ID_PID);
        hAt = mk(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 100, 30, 80, 24, ID_AT);
        hBt = mk(hwnd, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 190, 30, 80, 24, ID_BT);
        mk(hwnd, L"BUTTON", L"Thêm", BS_PUSHBUTTON, 280, 30, 60, 24, ID_ADD);
        mk(hwnd, L"BUTTON", L"Xóa dòng chọn", BS_PUSHBUTTON, 345, 30, 100, 24, ID_DEL);
        mk(hwnd, L"BUTTON", L"Xóa tất cả", BS_PUSHBUTTON, 450, 30, 80, 24, ID_CLR);
        mk(hwnd, L"BUTTON", L"Mở CSV...", BS_PUSHBUTTON, 535, 30, 90, 24, ID_OPEN);
        hInList = mk(hwnd, WC_LISTVIEW, L"", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, 10, 62, 420, 105, ID_INLIST, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(hInList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        addCols(hInList, { L"pid", L"arrival_time", L"burst_time" }, 130);

        // Nút chuyển trang bảng đầu vào
        mk(hwnd, L"BUTTON", L"< Trang trước", BS_PUSHBUTTON, 10, 170, 95, 22, ID_IN_PREV);

        // Nhãn hiển thị số trang và tổng số dòng
        hInPageLabel = mk(hwnd, L"STATIC", L"Trang 1/1 | Tổng: 0", 0, 115, 173, 190, 18);

        // Nút sang trang tiếp theo
        mk(hwnd, L"BUTTON", L"Trang sau >", BS_PUSHBUTTON, 310, 170, 100, 22, ID_IN_NEXT);
        mk(hwnd, L"STATIC", L"2. Thuật toán:", 0, 450, 66, 100, 18);
        hAlgo = mk(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 450, 86, 220, 100, ID_ALGO);
        SendMessageW(hAlgo, CB_ADDSTRING, 0, (LPARAM)L"FCFS");
        SendMessageW(hAlgo, CB_ADDSTRING, 0, (LPARAM)L"SJF (không độc quyền)");
        SendMessageW(hAlgo, CB_SETCURSEL, 0, 0);
        mk(hwnd, L"BUTTON", L"▶ Chạy", BS_PUSHBUTTON, 450, 120, 100, 30, ID_RUN);
        mk(hwnd, L"BUTTON", L"Xuất CSV...", BS_PUSHBUTTON, 560, 120, 110, 30, ID_EXPORT);
        mk(hwnd, L"BUTTON", L"So sánh FCFS và SJF", BS_PUSHBUTTON, 450, 158, 220, 28, ID_COMPARE);
        mk(hwnd, L"STATIC", L"So sánh FCFS và SJF (cùng dữ liệu)", 0, 680, 44, 295, 18);
        hCmpList = mk(hwnd, WC_LISTVIEW, L"", LVS_REPORT | LVS_SHOWSELALWAYS | LVS_NOSCROLL, 680, 62, 295, 112, ID_CMPLIST, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(hCmpList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        addCols(hCmpList, { L"Chỉ số", L"FCFS", L"SJF" }, 90);
        RECT crc; GetClientRect(hCmpList, &crc);
        int cw = crc.right, w0 = cw * 34 / 100, w1 = cw * 33 / 100;
        ListView_SetColumnWidth(hCmpList, 0, w0);
        ListView_SetColumnWidth(hCmpList, 1, w1);
        ListView_SetColumnWidth(hCmpList, 2, cw - w0 - w1);
        mk(hwnd, L"STATIC", L"4. Kết quả", 0, 10, 342, 100, 18);

        mk(hwnd, L"BUTTON", L"< Trang trước", BS_PUSHBUTTON,
            400, 340, 95, 22, ID_RES_PREV);

        hResPageLabel = mk(hwnd, L"STATIC", L"Trang 1/1 | Tổng: 0",
            0, 505, 343, 190, 18);

        mk(hwnd, L"BUTTON", L"Trang sau >", BS_PUSHBUTTON,
            710, 340, 100, 22, ID_RES_NEXT);

        hResList = mk(hwnd, WC_LISTVIEW, L"",
            LVS_REPORT | LVS_SHOWSELALWAYS,
            10, 365, 965, 290, ID_RESLIST, WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(hResList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        addCols(hResList, { L"pid", L"arrival_time", L"burst_time", L"start_time", L"completion_time",
                           L"waiting_time", L"turnaround_time", L"response_time" }, 118);
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_ADD: {
            std::string a = editText(hPid);
            std::string b = editText(hAt);
            std::string c = editText(hBt);

            // Lưu dữ liệu vào bộ nhớ
            g_inputRows.push_back({ a, b, c });

            // Hiển thị dữ liệu lên ListView
            // Chuyển đến trang chứa dòng vừa thêm
            g_inputPage = (g_inputRows.size() - 1) / PAGE_SIZE;
            showInputPage();

            SetWindowTextW(hPid, L"");
            SetWindowTextW(hAt, L"");
            SetWindowTextW(hBt, L"");
            SetFocus(hPid);

            resetOutput(hwnd);
            break;
        }

        case ID_DEL: {
            int i = ListView_GetNextItem(hInList, -1, LVNI_SELECTED);

            if (i >= 0) {
                size_t globalIndex =
                    g_inputPage * PAGE_SIZE + static_cast<size_t>(i);

                if (globalIndex < g_inputRows.size()) {
                    g_inputRows.erase(g_inputRows.begin() + globalIndex);

                    showInputPage();
                    resetOutput(hwnd);
                }
            }
            break;
        }

        case ID_CLR: {
            // Xóa toàn bộ dữ liệu trong bộ nhớ
            g_inputRows.clear();
            g_inputPage = 0;

            // Cập nhật lại bảng
            showInputPage();
            resetOutput(hwnd);
            break;
        }

        case ID_IN_PREV: {
            // Chuyển về trang trước
            if (g_inputPage > 0) {
                --g_inputPage;
                showInputPage();
            }
            break;
        }

        case ID_IN_NEXT: {
            // Tính tổng số trang
            size_t totalPages =
                (g_inputRows.size() + PAGE_SIZE - 1) / PAGE_SIZE;

            // Chuyển sang trang tiếp theo
            if (g_inputPage + 1 < totalPages) {
                ++g_inputPage;
                showInputPage();
            }
            break;
        }
        case ID_RES_PREV: {
            // Chuyển về trang kết quả trước
            if (g_resultPage > 0) {
                --g_resultPage;
                showResultPage();
            }
            break;
        }

        case ID_RES_NEXT: {
            // Tính tổng số trang kết quả
            size_t totalPages =
                (g_result.processes.size() + PAGE_SIZE - 1) / PAGE_SIZE;

            // Chuyển sang trang kết quả tiếp theo
            if (g_resultPage + 1 < totalPages) {
                ++g_resultPage;
                showResultPage();
            }
            break;
        }

        case ID_OPEN: openCsv(hwnd); break;
        case ID_RUN: run(hwnd); break;
        case ID_COMPARE: compareAlgorithms(hwnd); break;
        case ID_EXPORT: exportCsv(hwnd); break;
        case ID_ALGO:
            if (HIWORD(wp) == CBN_SELCHANGE)
                resetOutput(hwnd);
            break;
        }
        // Đóng switch (LOWORD(wp))
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        drawGantt(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, m, wp, lp);
}


int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int show) {
    WNDCLASSW wc{}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.lpszClassName = L"OS_SCH_TV4";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    RegisterClassW(&wc);
    HWND h = CreateWindowExW(0, wc.lpszClassName, L"OS_SCH_01 - Mô phỏng lập lịch CPU",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 1005, 710, nullptr, nullptr, hi, nullptr);
    ShowWindow(h, show);
    MSG msg; while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
