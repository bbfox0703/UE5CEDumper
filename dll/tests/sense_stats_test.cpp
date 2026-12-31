// sense_stats_test.cpp
// UE5CEDumper -- the numbers the UI's diagnostics show (Sense.cpp), and what the DLL says it is (BuildStamp.cpp).
//
// WHAT IT DRIVES
//   Sense: the per-command dispatch table, the clock conversion, uptime, Reset, and the process sample. BuildStamp's
//   accessors, over the BuildInfo.h this tree was configured with.
//
// WHY IT #includes THE .cpp
//   The clock, the CPU times and the processor count are the machine's; the macros below let a check choose them. The
//   rest of the process sample is the real one, of this process.

#include <Windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <thread>
#include <vector>

#include "../src/Sein.h"

static LONGLONG g_freq = 10000000;
static ULONGLONG g_tick = 1000;
static uint64_t g_kernel = 0, g_user = 0;   // 100 ns units
static bool g_timesFail = false;
static DWORD g_all = 16;                    // logical processors, every group's
static BOOL WINAPI FxFreq(LARGE_INTEGER* f) { f->QuadPart = g_freq; return TRUE; }
static ULONGLONG WINAPI FxTick() { return g_tick; }
static BOOL WINAPI FxTimes(HANDLE, FILETIME* c, FILETIME* e, FILETIME* k, FILETIME* u) {
    if (g_timesFail) return FALSE;
    *c = *e = FILETIME{};
    *k = {static_cast<DWORD>(g_kernel), static_cast<DWORD>(g_kernel >> 32)};
    *u = {static_cast<DWORD>(g_user), static_cast<DWORD>(g_user >> 32)};
    return TRUE;
}
static DWORD WINAPI FxActive(WORD group) { return group == ALL_PROCESSOR_GROUPS ? g_all : (g_all > 64 ? 64 : g_all); }

#define QueryPerformanceFrequency FxFreq
#define GetTickCount64 FxTick
#define GetProcessTimes FxTimes
#define GetActiveProcessorCount FxActive
#include "../src/Sense.cpp"  // NOLINT -- see "WHY IT #includes THE .cpp" above
#undef QueryPerformanceFrequency
#undef GetTickCount64
#undef GetProcessTimes
#undef GetActiveProcessorCount
#include "../src/BuildStamp.cpp"  // NOLINT

static int g_resetLines = 0;
namespace Sein { void Info(const char*, const char* fmt, ...) { g_resetLines += strstr(fmt, "reset") != nullptr; } }

static int g_pass = 0, g_fail = 0;
static void check(const char* name, bool ok, const std::string& got = "") {
    if (ok) { ++g_pass; return; }
    ++g_fail;
    printf("  FAIL  %s%s%s\n", name, got.empty() ? "" : "   got: ", got.c_str());
}
static std::string num(double v) { return std::to_string(v); }
static std::string names(size_t limit) {
    std::string s;
    for (auto& c : Sense::TopCommands(limit)) s += c.cmd + " ";
    return s;
}

static void Blocks_Dispatch() {
    using namespace Sense;
    check("DISP.01 nothing recorded: nothing to show", TopCommands(0).empty() && TotalDispatches() == 0 && TotalBusyUs() == 0);
    RecordDispatch("walk", 5);
    RecordDispatch("walk", 40);
    RecordDispatch("walk", 7);
    const auto one = TopCommands(0);
    check("DISP.02 a command's count, sum, worst and last", one.size() == 1 && one[0].cmd == "walk" && one[0].count == 3 && one[0].totalUs == 52
          && one[0].maxUs == 40 && one[0].lastUs == 7);
    RecordDispatch("scan", 60);
    RecordDispatch("zoom", 52);   // walk's total, a worse single one
    RecordDispatch("zz", 26); RecordDispatch("zz", 26);
    RecordDispatch("yy", 26); RecordDispatch("yy", 26);
    check("DISP.03 the heaviest total first, then the worst single one, then the name", names(0) == "scan zoom walk yy zz ", names(0));
    check("DISP.04 a limit cuts from the light end", names(2) == "scan zoom " && names(99) == "scan zoom walk yy zz ", names(2));
    check("DISP.05 the totals are every command's", TotalDispatches() == 9 && TotalBusyUs() == 268, num(double(TotalBusyUs())));
    std::vector<std::thread> t;
    for (int i = 0; i < 4; ++i) t.emplace_back([i] { for (int k = 0; k < 5000; ++k) RecordDispatch("t" + std::to_string(i % 2), 1); });
    for (auto& x : t) x.join();
    uint64_t sum = 0;
    for (auto& c : TopCommands(0)) sum += c.count;
    check("DISP.06 no dispatch is lost between the pipe's two lanes", TotalDispatches() == 20009 && sum == 20009 && TotalBusyUs() == 20268);
    g_tick += 4321;
    check("DISP.07 uptime runs from the load", UptimeMs() == 4321, num(double(UptimeMs())));
    g_tick -= 5000;
    check("DISP.08 a clock that went back reads zero, not an age of the universe", UptimeMs() == 0);
    g_tick += 5000;
    Reset();
    check("DISP.09 a reset drops the commands, the totals and the clock, and says so",
          TopCommands(0).empty() && TotalDispatches() == 0 && TotalBusyUs() == 0 && UptimeMs() == 0 && g_resetLines == 1);
    RecordDispatch("walk", 3);
    check("DISP.10 and counting starts over", TopCommands(0)[0].maxUs == 3 && TopCommands(0)[0].count == 1);
    RecordDispatch("walk", 10, 71);
    RecordDispatch("scan", 20, 71);
    RecordDispatch("walk", 500, 72);
    auto of = [](uint32_t client) {
        std::string s;
        for (auto& c : TopCommands(0, client)) s += c.cmd + " " + std::to_string(c.count) + "x" + std::to_string(c.totalUs) + " ";
        return s;
    };
    check("DISP.11 a client's own commands leave another's out", of(71) == "scan 1x20 walk 1x10 " && of(72) == "walk 1x500 ", of(71) + "| " + of(72));
    check("DISP.12 without a client, every one's, those of a client not known included", of(0) == "walk 3x513 scan 1x20 ", of(0));
    check("DISP.13 one that sent nothing has none, and the limit holds", of(73).empty() && TopCommands(1, 71).size() == 1);
    Reset();
    check("DISP.14 a reset drops them too", of(71).empty() && of(0).empty());
}

static void Blocks_Clock() {
    using namespace Sense;
    check("CLK.01 ticks to microseconds", TicksToUs(0) == 0 && TicksToUs(10) == 1 && TicksToUs(9) == 0 && TicksToUs(12345678) == 1234567);
    // 2^64 / 10^6 ticks is 21 days at 10 MHz.
    const uint64_t days40 = 40ULL * 86400;
    check("CLK.02 a delta of weeks does not wrap", TicksToUs(days40 * 10000000ULL + 5000000) == days40 * 1000000ULL + 500000, std::to_string(TicksToUs(days40 * 10000000ULL + 5000000)));
    const uint64_t a = NowTicks();
    Sleep(2);
    check("CLK.03 the clock runs forward", NowTicks() > a);
}

static void Blocks_Process() {
    using namespace Sense;
    auto near1 = [](double v, double want) { return std::fabs(v - want) < 0.001; };
    Reset();
    g_kernel = (5ULL << 32) - 10; g_user = 7;
    ProcessStat p = SampleProcess();
    check("PROC.01 the first sample has no CPU figure", p.cpuPercent == -1.0, num(p.cpuPercent));
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof m;
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
    auto close = [](uint64_t x, uint64_t y) { return x > 0 && (x > y ? x - y : y - x) < (8ULL << 20); };
    check("PROC.02 memory is this process's, each number its own", close(p.workingSetBytes, m.WorkingSetSize) && close(p.privateBytes, m.PrivateUsage)
          && close(p.peakWorkingSet, m.PeakWorkingSetSize) && p.peakWorkingSet >= p.workingSetBytes);
    std::vector<HANDLE> ev;
    for (int i = 0; i < 50; ++i) ev.push_back(CreateEventW(nullptr, TRUE, FALSE, nullptr));
    HANDLE go = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::vector<std::thread> t;
    for (int i = 0; i < 7; ++i) t.emplace_back([go] { WaitForSingleObject(go, INFINITE); });
    g_tick += 1000;
    g_user += 16 * 1000 * 10000ULL / 4;   // a quarter of 16 processors for a second
    const ProcessStat q = SampleProcess();
    SetEvent(go);
    for (auto& x : t) x.join();
    for (HANDLE h : ev) CloseHandle(h);
    CloseHandle(go);
    check("PROC.03 its handles and threads are counted", q.handleCount >= p.handleCount + 51 && q.threadCount >= p.threadCount + 7 && q.threadCount < 100,
          num(q.handleCount) + " " + num(q.threadCount));
    check("PROC.04 CPU is of the whole machine, since the last sample", near1(q.cpuPercent, 25.0), num(q.cpuPercent));
    g_tick += 500;
    g_kernel += 16 * 500 * 10000ULL;      // every processor, kernel time only; it passes 5 << 32
    check("PROC.05 kernel time counts, and the span is from the last sample", near1(SampleProcess().cpuPercent, 100.0));
    check("PROC.06 two samples in one clock tick have no figure", SampleProcess().cpuPercent == -1.0);
    g_tick += 100;
    check("PROC.07 an idle process is at zero", near1(SampleProcess().cpuPercent, 0.0));
    g_tick += 100;
    g_user -= 5000;                       // read before another thread's later sample, compared after it
    check("PROC.12 a CPU time older than the last sample's has no figure", SampleProcess().cpuPercent == -1.0);
    DWORD before = 0, after = 0;
    GetProcessHandleCount(GetCurrentProcess(), &before);
    for (int i = 0; i < 20; ++i) SampleProcess();
    GetProcessHandleCount(GetCurrentProcess(), &after);
    check("PROC.13 sampling leaves no handle behind", after < before + 10, num(before) + " " + num(after));
    g_all = 128;
    g_tick += 1000;
    g_user += 128 * 1000 * 10000ULL;
    double c = SampleProcess().cpuPercent;
    check("PROC.08 past 64 processors the whole machine is still 100", near1(c, 100.0), num(c));
    g_all = 0;                  // a count that cannot be read
    g_tick += 1000;
    g_user += 1000 * 10000ULL;
    c = SampleProcess().cpuPercent;
    check("PROC.09 an unknown processor count is taken as one", near1(c, 100.0), num(c));
    g_all = 16;
    g_timesFail = true;
    g_tick += 1000;
    c = SampleProcess().cpuPercent;
    g_timesFail = false;
    check("PROC.10 times that cannot be read: no figure", c == -1.0, num(c));
    g_tick += 1000;
    Reset();
    g_tick += 1000;
    check("PROC.11 after a reset there is no figure over the gap", SampleProcess().cpuPercent == -1.0);
}

static void Blocks_BuildStamp() {
    const std::string v = BuildStamp::VersionString(), s = BuildStamp::GitShort(), h = BuildStamp::GitHash(), t = BuildStamp::Timestamp(), c = BuildStamp::Config();
    const std::string got = v + " | " + s + " | " + h + " | " + t + " | " + c;
    check("STAMP.01 the full hash is 40 hex digits", h.size() == 40 && h.find_first_not_of("0123456789abcdef") == std::string::npos, got);
    const std::string bare = s.substr(0, s.find('-'));
    check("STAMP.02 the short one is its start", bare.size() >= 7 && bare.size() < 40 && h.rfind(bare, 0) == 0, got);
    check("STAMP.03 the build number is the version's fourth part", BuildStamp::BuildNumber() > 3000 && v.rfind("1.0.0." + std::to_string(BuildStamp::BuildNumber()) + " ", 0) == 0, got);
    check("STAMP.04 the version line carries the short hash, the configuration and the time", v.find(s) != std::string::npos && v.find(c) != std::string::npos && v.find(t) != std::string::npos, got);
    check("STAMP.05 the time is ISO 8601", t.size() >= 19 && t[4] == '-' && t[7] == '-' && t[10] == 'T' && t[13] == ':' && t.rfind("20", 0) == 0, got);
    check("STAMP.06 the configuration is one", c == "Release" || c == "Debug", got);
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("sense_stats_test -- the diagnostics numbers (Sense.cpp) and the build's identity (BuildStamp.cpp)\n");
#ifdef __SANITIZE_ADDRESS__
    printf("asan: on\n");
    size_t negLen = 0;
    if (getenv_s(&negLen, nullptr, 0, "UE5_ASAN_NEGATIVE_CONTROL") == 0 && negLen > 0) {
        char* volatile p = new char[16];
        p[16] = 1;   // heap-buffer-overflow: ASan ends the process here
        delete[] p;
    }
#endif
    Blocks_Dispatch();
    Blocks_Clock();
    Blocks_Process();
    Blocks_BuildStamp();
    printf("\n%d checks, %d failure(s)\n", g_pass + g_fail, g_fail);
    return g_fail ? 1 : 0;
}
