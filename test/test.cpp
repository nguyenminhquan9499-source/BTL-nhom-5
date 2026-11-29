#include "../gui.cpp"

#include <iostream>
#include <iterator>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

int soLoi = 0;

void kiemTra(bool dung, const std::string& ten) {
    if (dung) {
        std::cout << "PASS: " << ten << "\n";
    } else {
        std::cout << "FAIL: " << ten << "\n";
        ++soLoi;
    }
}

void kiemTraGan(double thucTe, double mongDoi, const std::string& ten) {
    kiemTra(std::abs(thucTe - mongDoi) < 0.000001, ten);
}

void kiemTraThuatToan() {
    // Bộ dữ liệu chuẩn để đối chiếu FCFS và SJF.
    const std::vector<Process> mau = {
        {"P1", 0, 5}, {"P2", 1, 3}, {"P3", 2, 1}
    };

    const ScheduleResult fcfs = run_fcfs(mau);
    kiemTra(
        fcfs.segments.size() == 3 &&
        fcfs.segments[0].pid == "P1" &&
        fcfs.segments[1].pid == "P2" &&
        fcfs.segments[2].pid == "P3",
        "FCFS chay theo arrival time"
    );
    kiemTra(
        fcfs.processes[1].waiting_time == 4 &&
        fcfs.processes[1].turnaround_time == 7 &&
        fcfs.processes[2].waiting_time == 6,
        "FCFS waiting va turnaround"
    );
    kiemTraGan(fcfs.averages.average_waiting_time, 10.0 / 3,
               "FCFS waiting trung binh");

    const ScheduleResult sjf = run_sjf(mau);
    kiemTra(
        sjf.segments.size() == 3 &&
        sjf.segments[0].pid == "P1" &&
        sjf.segments[1].pid == "P3" &&
        sjf.segments[2].pid == "P2",
        "SJF chon burst ngan nhat trong tien trinh da den"
    );
    kiemTra(
        sjf.processes[1].start_time == 6 &&
        sjf.processes[1].waiting_time == 5 &&
        sjf.processes[2].start_time == 5 &&
        sjf.processes[2].waiting_time == 3,
        "SJF waiting theo tung tien trinh"
    );
    kiemTraGan(sjf.averages.average_turnaround_time, 17.0 / 3,
               "SJF turnaround trung binh");

    // Khi burst bằng nhau, SJF ưu tiên arrival sớm hơn, rồi theo thứ tự input.
    const std::vector<Process> hoa = {
        {"A", 0, 3}, {"B", 2, 2}, {"C", 1, 2},
        {"D", 1, 2}, {"E", 1, 2}
    };
    const ScheduleResult sjfHoa = run_sjf(hoa);
    kiemTra(
        sjfHoa.segments.size() == 5 &&
        sjfHoa.segments[1].pid == "C" &&
        sjfHoa.segments[2].pid == "D" &&
        sjfHoa.segments[3].pid == "E" &&
        sjfHoa.segments[4].pid == "B",
        "SJF pha hoa theo arrival roi thu tu input"
    );

    // Tiến trình đến muộn tạo đoạn CPU IDLE trước khi chạy.
    const std::vector<Process> denMuon = {{"Late", 4, 2}};
    const ScheduleResult fcfsIdle = run_fcfs(denMuon);
    const ScheduleResult sjfIdle = run_sjf(denMuon);
    kiemTra(
        fcfsIdle.segments.size() == 2 &&
        fcfsIdle.segments[0].type == Segment::IDLE &&
        fcfsIdle.segments[0].start_time == 0 &&
        fcfsIdle.segments[0].end_time == 4,
        "FCFS co khoang IDLE khi tien trinh den muon"
    );
    kiemTra(
        sjfIdle.segments.size() == 2 &&
        sjfIdle.segments[0].type == Segment::IDLE &&
        sjfIdle.segments[1].pid == "Late",
        "SJF co khoang IDLE khi tien trinh den muon"
    );

    // Một tiến trình: các chỉ số phải được tính đúng ở cả hai thuật toán.
    const std::vector<Process> motTienTrinh = {{"Only", 3, 2}};
    const ScheduleResult motFcfs = run_fcfs(motTienTrinh);
    const ScheduleResult motSjf = run_sjf(motTienTrinh);
    kiemTra(
        motFcfs.processes.size() == 1 &&
        motFcfs.processes[0].completion_time == 5 &&
        motFcfs.processes[0].waiting_time == 0 &&
        motSjf.processes.size() == 1 &&
        motSjf.processes[0].turnaround_time == 2,
        "Mot tien trinh cho ket qua dung"
    );

    bool fcfsTuChoiRong = false;
    bool sjfTuChoiRong = false;
    try { run_fcfs({}); } catch (const std::invalid_argument&) { fcfsTuChoiRong = true; }
    try { run_sjf({}); } catch (const std::invalid_argument&) { sjfTuChoiRong = true; }
    kiemTra(fcfsTuChoiRong && sjfTuChoiRong,
            "Hai thuat toan tu choi input rong");
}

int main() {
    kiemTraThuatToan();

    std::vector<Process> processes;
    std::vector<std::string> errors;
    std::vector<std::string> cells;

    // Kiểm tra tách ô CSV có dấu phẩy trong PID.
    bool tachDuoc = parseCsvRow("\"P,1\",0,5", cells);
    kiemTra(
        tachDuoc && cells.size() == 3 && cells[0] == "P,1",
        "Tach CSV co dau phay trong PID"
    );

    // Đọc file CSV hợp lệ.
    bool docDuoc = readCsvProcesses(
        "testdata/valid.csv", processes, errors
    );
    kiemTra(
        docDuoc && processes.size() == 3 && processes[1].pid == "P2",
        "Doc file CSV hop le"
    );

    // PID bị trùng phải bị từ chối.
    bool docPIDTrung = readCsvProcesses(
        "testdata/duplicate.csv", processes, errors
    );
    kiemTra(
        !docPIDTrung && !errors.empty(),
        "Tu choi PID bi trung"
    );

    // Arrival âm và burst bằng 0 phải bị từ chối.
    bool docThoiGianSai = readCsvProcesses(
        "testdata/invalid_times.csv", processes, errors
    );
    kiemTra(
        !docThoiGianSai && !errors.empty(),
        "Tu choi thoi gian khong hop le"
    );

    // Đọc PID có dấu phẩy và dấu ngoặc kép.
    bool docPIDCoNgoac = readCsvProcesses(
        "testdata/quoted_pid.csv", processes, errors
    );
    kiemTra(
        docPIDCoNgoac &&
        processes.size() == 2 &&
        processes[0].pid == "P,1" &&
        processes[1].pid == "P\"2",
        "Doc PID co dau phay va ngoac kep"
    );

    // Ngoặc kép mở nhưng không đóng phải bị từ chối.
    bool docNgoacLoi = readCsvProcesses(
        "testdata/bad_quote.csv", processes, errors
    );
    kiemTra(
        !docNgoacLoi && !errors.empty(),
        "Tu choi CSV co ngoac kep sai"
    );

    // Thiếu cột bắt buộc phải bị từ chối.
    bool docThieuCot = readCsvProcesses(
        "testdata/missing_header.csv", processes, errors
    );
    kiemTra(
        !docThieuCot && !errors.empty(),
        "Tu choi CSV thieu cot"
    );

    // File rỗng phải bị từ chối.
    bool docFileRong = readCsvProcesses(
        "testdata/empty.csv", processes, errors
    );
    kiemTra(
        !docFileRong && !errors.empty(),
        "Tu choi file CSV rong"
    );

    // Tạo kết quả có khoảng CPU IDLE để thử ghi CSV.
    ScheduleResult result = run_fcfs({{"P,1", 3, 2}});

    std::ofstream output(
        "testdata/output.csv",
        std::ios::binary
    );

    kiemTra((bool)output, "Tao file CSV ket qua");

    if (output) {
        writeScheduleResult(output, result);
        output.close();
    }

    // Đọc lại file vừa ghi để kiểm tra nội dung.
    std::ifstream input(
        "testdata/output.csv",
        std::ios::binary
    );

    std::string content(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>()
    );

    kiemTra(
        content.find("record_type,algorithm") != std::string::npos,
        "File ket qua co dong tieu de"
    );

    kiemTra(
        content.find("SEGMENT") != std::string::npos &&
        content.find("PROCESS") != std::string::npos &&
        content.find("AVERAGES") != std::string::npos,
        "File ket qua co cac loai ban ghi"
    );

    kiemTra(
        content.find("IDLE") != std::string::npos,
        "File ket qua ghi doan CPU IDLE"
    );

    kiemTra(
        content.find("\"P,1\"") != std::string::npos,
        "File ket qua bao ve PID co dau phay"
    );

    if (soLoi == 0) {
        std::cout << "\nTat ca kiem tra deu PASS.\n";
        return 0;
    }

    std::cout << "\nCo " << soLoi << " kiem tra FAIL.\n";
    return 1;
}
// kết thúc
