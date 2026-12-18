

//================================================================================
// 1. Compile the program:
//g++ -O2 -std=c++17 knapsack_dp.cpp -o knapsack_dp.exe

//2. Run the benchmark:
// .\knapsack_dp.exe --data knapsack_dataset_students --no-plots

//3. Open the generated CSV:
//Invoke-Item .\results\results.csv

// =============================================================================
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <pthread.h>
#endif

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;


// =============================================================================
namespace mem {
static size_t cur = 0, peak = 0, limit = SIZE_MAX;
}

template <class T>
struct TAlloc {
    using value_type = T;
    TAlloc() = default;
    template <class U> TAlloc(const TAlloc<U>&) noexcept {}
    T* allocate(size_t n) {
        size_t bytes = n * sizeof(T);
        if (mem::limit != SIZE_MAX && mem::cur + bytes > mem::limit) throw std::bad_alloc();
        void* p = std::malloc(bytes);
        if (!p) throw std::bad_alloc();
        mem::cur += bytes;
        if (mem::cur > mem::peak) mem::peak = mem::cur;
        return static_cast<T*>(p);
    }
    void deallocate(T* p, size_t n) noexcept {
        mem::cur -= n * sizeof(T);
        std::free(p);
    }
};
template <class T, class U> bool operator==(const TAlloc<T>&, const TAlloc<U>&) { return true; }
template <class T, class U> bool operator!=(const TAlloc<T>&, const TAlloc<U>&) { return false; }



struct Instance {
    std::string id, family;
    int n = 0, replicate = 0, capacity = 0;
    std::vector<int> weights, values;
};

struct Result {                   // what every algorithm returns
    long long value = 0;          // optimal value
    std::vector<int> items;       // selected items (1-based indices, increasing)
    long long states = 0;         // number of DP states computed / stored
};

struct TimeoutEx {};              // thrown when the time limit is exceeded

struct Deadline {
    Clock::time_point end;
    void check() const { if (Clock::now() > end) throw TimeoutEx(); }
};

// =============================================================================
// the main structure 
//
//  State      : f(i, c) = best value using only the first i items, capacity c
//  Recurrence : f(i, c) = f(i-1, c)                                  if w_i > c
//               f(i, c) = max( f(i-1, c), v_i + f(i-1, c - w_i) )    otherwise
//  Base cases : f(0, c) = 0 for all c      f(i, 0) = 0 for all i
//  Answer     : f(n, W)
// =============================================================================

// ---------- 2.A  Top-Down: recursion + memoization (sparse hash table) -------
struct TopDown {
    const std::vector<int>& w;
    const std::vector<int>& v;
    unsigned long long width;                       // W + 1, used to build the key
    Deadline dl;
    using Key = unsigned long long;
    std::unordered_map<Key, long long, std::hash<Key>, std::equal_to<Key>,
                       TAlloc<std::pair<const Key, long long>>> memo;   // key = i*(W+1)+c
    unsigned long long calls = 0;

    TopDown(const Instance& in, Deadline d)
        : w(in.weights), v(in.values), width((unsigned long long)in.capacity + 1), dl(d) {}

    long long f(int i, int c) {
        if (i == 0 || c == 0) return 0;                          // base cases
        if ((++calls & 16383ULL) == 0) dl.check();               // cooperative timeout
        unsigned long long key = (unsigned long long)i * width + (unsigned long long)c;
        auto it = memo.find(key);
        if (it != memo.end()) return it->second;                 // already solved
        long long best = f(i - 1, c);                            // skip item i
        int wi = w[i - 1];
        if (wi <= c) {                                           // take item i
            long long take = v[i - 1] + f(i - 1, c - wi);
            if (take > best) best = take;
        }
        memo.emplace(key, best);
        return best;
    }
};

Result knapsack_top_down(const Instance& in, Deadline dl) {
    TopDown td(in, dl);
    Result r;
    r.value = td.f(in.n, in.capacity);
    int c = in.capacity;                                         // reconstruction
    for (int i = in.n; i >= 1; --i) {
        if (td.f(i, c) != td.f(i - 1, c)) {                      // item i was taken
            r.items.push_back(i);
            c -= in.weights[i - 1];
        }
    }
    std::reverse(r.items.begin(), r.items.end());
    r.states = (long long)td.memo.size();
    return r;
}

// ---------- 2.B  Bottom-Up: iteration + tabulation (full table) --------------
Result knapsack_bottom_up(const Instance& in, Deadline dl) {
    const size_t n = in.n, W = in.capacity, cols = W + 1;
    std::vector<long long, TAlloc<long long>> dp((n + 1) * cols, 0);   // row 0 = zeros
    for (size_t i = 1; i <= n; ++i) {
        dl.check();                                              // cooperative timeout
        const size_t wi = in.weights[i - 1];
        const long long vi = in.values[i - 1];
        const long long* prev = &dp[(i - 1) * cols];
        long long* cur = &dp[i * cols];
        std::copy(prev, prev + cols, cur);                       // skip item i
        for (size_t c = wi; c <= W; ++c) {                       // take item i
            long long cand = prev[c - wi] + vi;
            if (cand > cur[c]) cur[c] = cand;
        }
    }
    Result r;
    r.value = dp[n * cols + W];
    size_t c = W;                                                // reconstruction
    for (size_t i = n; i >= 1; --i) {
        if (dp[i * cols + c] != dp[(i - 1) * cols + c]) {
            r.items.push_back((int)i);
            c -= in.weights[i - 1];
        }
    }
    std::reverse(r.items.begin(), r.items.end());
    r.states = (long long)((n + 1) * cols);
    return r;
}

//  3. ISOLATED, MEASURED EXECUTION
// =============================================================================
// Run a job on a thread with a big stack (Top-Down recursion depth = n).
#ifdef _WIN32
static DWORD WINAPI trampoline(LPVOID p) { (*static_cast<std::function<void()>*>(p))(); return 0; }
static bool run_big_stack(std::function<void()>& fn) {
    for (size_t mb : std::initializer_list<size_t>{512, 128, 32}) {
        HANDLE h = CreateThread(nullptr, mb << 20, trampoline, &fn,
                                STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        if (h) { WaitForSingleObject(h, INFINITE); CloseHandle(h); return true; }
    }
    return false;
}
#else
static void* trampoline(void* p) { (*static_cast<std::function<void()>*>(p))(); return nullptr; }
static bool run_big_stack(std::function<void()>& fn) {
    for (size_t mb : std::initializer_list<size_t>{512, 128, 32}) {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_t t;
        if (pthread_attr_setstacksize(&attr, mb << 20) == 0 &&
            pthread_create(&t, &attr, trampoline, &fn) == 0) {
            pthread_join(t, nullptr);
            pthread_attr_destroy(&attr);
            return true;
        }
        pthread_attr_destroy(&attr);
    }
    return false;
}
#endif

struct Config {
    std::string data = "knapsack_dataset_students", out = "results";
    std::string plotScript = "plot_results.py";
    std::vector<int> sizes;
    std::vector<std::string> families;
    int perFamily = 2, repeats = 3, giveup = 3;
    double timeout = 60;
    long long memLimitMB = 2000;
    bool quick = false, plots = true;
};

struct Row {                                   // one line of results.csv
    const Instance* in;
    std::string algo, status = "", note = "";
    bool ok = false, valid = false;
    long long value = 0, nSelected = 0, totalWeight = 0, states = 0, runs = 0;
    double tMean = 0, tMin = 0, tMax = 0, tStd = 0, memMB = 0;
};

Row execute(const std::string& algo, const Instance& in, const Config& cfg) {
    Row row;
    row.in = &in;
    row.algo = algo;
    std::vector<double> times;
    Result res;
    std::string failure, note;

    const size_t base = mem::cur;
    mem::peak = base;
    mem::limit = base + (size_t)cfg.memLimitMB * 1024ULL * 1024ULL;

    std::function<void()> job = [&]() {
        try {
            double total = 0;
            const double budget = cfg.timeout * 0.5;       // extra repeats only if cheap
            for (;;) {
                Deadline dl{Clock::now() + std::chrono::duration_cast<Clock::duration>(
                                               std::chrono::duration<double>(cfg.timeout))};
                auto t0 = Clock::now();
                Result r = (algo == "td") ? knapsack_top_down(in, dl) : knapsack_bottom_up(in, dl);
                double dt = std::chrono::duration<double>(Clock::now() - t0).count();
                times.push_back(dt);
                total += dt;
                res = std::move(r);
                if ((int)times.size() >= cfg.repeats || total + dt > budget) break;
            }
        } catch (const TimeoutEx&) {
            failure = "timeout";
        } catch (const std::bad_alloc&) {
            failure = "memory_limit";
            note = "allocation above " + std::to_string(cfg.memLimitMB) + " MB limit";
        } catch (const std::exception& e) {
            failure = "error"; note = e.what();
        } catch (...) {
            failure = "error"; note = "unknown exception";
        }
    };
    if (!run_big_stack(job)) job();

    mem::limit = SIZE_MAX;
    const size_t peak = mem::peak > base ? mem::peak - base : 0;

    if (times.empty()) {                           // not even one complete run
        row.status = failure.empty() ? "error" : failure;
        row.note = note;
        return row;
    }
    // verification: feasible, consistent value, no duplicates
    long long tw = 0, tv = 0;
    bool unique = true;
    for (size_t k = 0; k < res.items.size(); ++k) {
        int it = res.items[k];
        tw += in.weights[it - 1];
        tv += in.values[it - 1];
        if (k && res.items[k - 1] >= it) unique = false;
    }
    double sum = 0;
    for (double t : times) sum += t;
    double mean = sum / times.size(), var = 0;
    for (double t : times) var += (t - mean) * (t - mean);
    row.ok = true;
    row.status = "ok";
    row.value = res.value;
    row.nSelected = (long long)res.items.size();
    row.totalWeight = tw;
    row.valid = (tw <= in.capacity && tv == res.value && unique);
    row.tMean = mean;
    row.tMin = *std::min_element(times.begin(), times.end());
    row.tMax = *std::max_element(times.begin(), times.end());
    row.tStd = std::sqrt(var / times.size());
    row.runs = (long long)times.size();
    row.memMB = peak / 1e6;
    row.states = res.states;
    return row;
}


//  4. DATASET LOADING
// =============================================================================
static std::vector<std::string> split(const std::string& s, char sep = ',') {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        size_t p = s.find(sep, start);
        if (p == std::string::npos) { out.push_back(s.substr(start)); break; }
        out.push_back(s.substr(start, p - start));
        start = p + 1;
    }
    return out;
}
static void trim_cr(std::string& s) { while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back(); }

static int col(const std::vector<std::string>& header, const std::string& name) {
    for (size_t i = 0; i < header.size(); ++i) if (header[i] == name) return (int)i;
    std::cerr << "[error] column '" << name << "' missing in CSV header\n";
    std::exit(1);
}

// Finds every instances_nXXXX.csv / items_nXXXX.csv below the dataset folder.
static std::map<int, std::pair<fs::path, fs::path>> scan_dataset(const std::string& dir) {
    std::map<int, std::pair<fs::path, fs::path>> sizes;
    if (!fs::exists(dir)) {
        std::cerr << "[error] dataset folder not found: " << dir
                  << "\n        extract the zip and use --data <folder>\n";
        std::exit(1);
    }
    for (auto& e : fs::recursive_directory_iterator(dir)) {
        std::string name = e.path().filename().string();
        int n;
        if (std::sscanf(name.c_str(), "instances_n%d.csv", &n) == 1) sizes[n].first = e.path();
        else if (std::sscanf(name.c_str(), "items_n%d.csv", &n) == 1) sizes[n].second = e.path();
    }
    return sizes;
}

static std::vector<Instance> load_size(const fs::path& instFile, const fs::path& itemFile,
                                       const Config& cfg) {
    std::vector<Instance> chosen;
    std::map<std::string, int> perFam;
    {
        std::ifstream f(instFile);
        std::string line;
        std::getline(f, line); trim_cr(line);
        auto h = split(line);
        int cId = col(h, "instance_id"), cFam = col(h, "family"), cN = col(h, "n"),
            cRep = col(h, "replicate"), cCap = col(h, "capacity");
        while (std::getline(f, line)) {
            trim_cr(line);
            if (line.empty()) continue;
            auto p = split(line);
            const std::string& fam = p[cFam];
            if (!cfg.families.empty() &&
                std::find(cfg.families.begin(), cfg.families.end(), fam) == cfg.families.end())
                continue;
            if (perFam[fam] >= cfg.perFamily) continue;
            perFam[fam]++;
            Instance in;
            in.id = p[cId]; in.family = fam; in.n = std::stoi(p[cN]);
            in.replicate = std::stoi(p[cRep]); in.capacity = std::stoi(p[cCap]);
            in.weights.assign(in.n, 0); in.values.assign(in.n, 0);
            chosen.push_back(std::move(in));
        }
    }
    if (chosen.empty()) return chosen;
    std::unordered_map<std::string, size_t> where;
    std::string last;
    for (size_t k = 0; k < chosen.size(); ++k) {
        where[chosen[k].id] = k;
        if (chosen[k].id > last) last = chosen[k].id;
    }
    std::ifstream f(itemFile);
    std::string line;
    std::getline(f, line); trim_cr(line);
    auto h = split(line);
    int cIdx = col(h, "item_index"), cW = col(h, "weight"), cP = col(h, "profit");
    while (std::getline(f, line)) {                      // fast streaming scan
        size_t comma = line.find(',');
        if (comma == std::string::npos) continue;
        std::string id = line.substr(0, comma);
        auto it = where.find(id);
        if (it == where.end()) {
            if (id > last) break;                        // file is sorted by id
            continue;
        }
        trim_cr(line);
        auto p = split(line);
        Instance& in = chosen[it->second];
        int idx = std::stoi(p[cIdx]) - 1;
        if (idx >= 0 && idx < in.n) {
            in.weights[idx] = std::stoi(p[cW]);
            in.values[idx] = std::stoi(p[cP]);
        }
    }
    return chosen;
}


//  5. DRIVER
// =============================================================================
static const char* HEADER =
    "instance_id,family,n,replicate,capacity,nW,algo,status,value,n_selected,total_weight,"
    "valid,time_mean_s,time_min_s,time_max_s,time_std_s,runs,mem_mb,states,timeout_s,note";

static void write_row(std::ostream& os, const Row& r, double timeout) {
    const Instance& in = *r.in;
    char b[512];
    os << in.id << ',' << in.family << ',' << in.n << ',' << in.replicate << ','
       << in.capacity << ',' << (long long)in.n * in.capacity << ',' << r.algo << ','
       << r.status << ',';
    if (r.ok) {
        std::snprintf(b, sizeof b, "%lld,%lld,%lld,%d,%.9g,%.9g,%.9g,%.9g,%lld,%.6g,%lld",
                      r.value, r.nSelected, r.totalWeight, r.valid ? 1 : 0, r.tMean, r.tMin,
                      r.tMax, r.tStd, r.runs, r.memMB, r.states);
        os << b;
    } else {
        os << ",,,,,,,,,,";                      // 11 empty fields
    }
    os << ',' << timeout << ',' << r.note << '\n';
}

static void usage() {
    std::cout <<
        "0/1 Knapsack DP benchmark (Top-Down vs Bottom-Up) -> results.csv + SVG graphs\n\n"
        "  --data DIR          extracted dataset folder   (default knapsack_dataset_students)\n"
        "  --out DIR           output folder              (default results)\n"
        "  --sizes N N ...     item counts to use         (default: all available)\n"
        "  --families F F ...  families to use            (default: all)\n"
        "  --per-family K      instances per family/size  (default 2 -> 20 per size)\n"
        "  --timeout S         seconds allowed per run    (default 60)\n"
        "  --repeats R         runs averaged per instance (default 3, fewer if slow)\n"
        "  --mem-limit-mb M    memory limit per run       (default 2000)\n"
        "  --giveup K          stop an algorithm after K consecutive failures on growing\n"
        "                      sizes, 0 = never           (default 3)\n"
        "  --quick             n<=150, 1 instance/family, 20 s timeout\n"
        "  --plot-script FILE  python plotting script     (default plot_results.py)\n"
        "  --no-plots          only write results.csv\n";
}

static Config parse(int argc, char** argv) {
    Config c;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::cerr << "missing value for " << a << "\n"; std::exit(1); }
            return argv[++i];
        };
        auto list = [&](auto push) {
            while (i + 1 < argc && std::strncmp(argv[i + 1], "--", 2) != 0) push(argv[++i]);
        };
        if (a == "--data") c.data = next();
        else if (a == "--out") c.out = next();
        else if (a == "--sizes") list([&](const char* s) { c.sizes.push_back(std::atoi(s)); });
        else if (a == "--families") list([&](const char* s) { c.families.push_back(s); });
        else if (a == "--per-family") c.perFamily = std::atoi(next().c_str());
        else if (a == "--timeout") c.timeout = std::atof(next().c_str());
        else if (a == "--repeats") c.repeats = std::max(1, std::atoi(next().c_str()));
        else if (a == "--mem-limit-mb") c.memLimitMB = std::atoll(next().c_str());
        else if (a == "--giveup") c.giveup = std::atoi(next().c_str());
        else if (a == "--plot-script") c.plotScript = next();
        else if (a == "--quick") c.quick = true;
        else if (a == "--no-plots") c.plots = false;
        else if (a == "--help" || a == "-h") { usage(); std::exit(0); }
        else { std::cerr << "unknown option " << a << "\n"; usage(); std::exit(1); }
    }
    if (c.quick) {
        if (c.sizes.empty()) c.sizes = {10, 20, 30, 50, 75, 100, 150};
        c.perFamily = 1;
        c.timeout = std::min(c.timeout, 20.0);
    }
    return c;
}

static void launch_plots(const Config& cfg, const char* argv0) {
    fs::path script = cfg.plotScript;
    if (!fs::exists(script)) {                              // try next to the executable
        fs::path alt = fs::path(argv0).parent_path() / cfg.plotScript;
        if (fs::exists(alt)) script = alt;
    }
    if (!fs::exists(script)) {
        std::cerr << "[warning] " << cfg.plotScript << " not found; results.csv is ready, run:\n"
                  << "          python plot_results.py --out " << cfg.out << "\n";
        return;
    }
#ifdef _WIN32
    const char* pythons[] = {"python", "py -3"};
#else
    const char* pythons[] = {"python3", "python"};
#endif
    std::cout << "\nDrawing graphs with " << script.string() << " ...\n" << std::flush;
    for (const char* py : pythons) {
        std::string cmd = std::string(py) + " \"" + script.string() + "\" --out \"" + cfg.out + "\"";
        if (std::system(cmd.c_str()) == 0) return;
    }
    std::cerr << "[warning] could not run the plotting script. Install Python and then:\n"
              << "          pip install matplotlib numpy\n"
              << "          python plot_results.py --out " << cfg.out << "\n";
}

int main(int argc, char** argv) {
    Config cfg = parse(argc, argv);
    auto available = scan_dataset(cfg.data);
    std::vector<int> sizes;
    for (auto& kv : available) {
        if (kv.second.first.empty() || kv.second.second.empty()) continue;   // need both files
        if (!cfg.sizes.empty() && std::find(cfg.sizes.begin(), cfg.sizes.end(), kv.first) == cfg.sizes.end())
            continue;
        sizes.push_back(kv.first);
    }
    if (sizes.empty()) { std::cerr << "[error] no usable instance/items files found\n"; return 1; }

    std::cout << "Loading sizes:";
    std::vector<Instance> instances;
    for (int n : sizes) {
        auto t0 = Clock::now();
        auto got = load_size(available[n].first, available[n].second, cfg);
        std::cout << "\n  n=" << n << ": " << got.size() << " instances ("
                  << std::chrono::duration<double>(Clock::now() - t0).count() << " s)" << std::flush;
        for (auto& g : got) instances.push_back(std::move(g));
    }
    // smallest state space first: once an algorithm keeps failing, larger ones are skipped
    std::sort(instances.begin(), instances.end(), [](const Instance& a, const Instance& b) {
        long long sa = (long long)a.n * a.capacity, sb = (long long)b.n * b.capacity;
        return sa != sb ? sa < sb : a.id < b.id;
    });

    fs::create_directories(cfg.out);
    const std::string csvPath = (fs::path(cfg.out) / "results.csv").string();
    std::ofstream csv(csvPath);
    csv << HEADER << '\n';
    std::cout << "\n\n" << instances.size() << " instances x 2 algorithms | timeout "
              << cfg.timeout << " s | repeats " << cfg.repeats << " | memory limit "
              << cfg.memLimitMB << " MB\n\n";

    std::map<std::string, int> streak{{"td", 0}, {"bu", 0}};
    const char* names[2] = {"Top-down", "Bottom-up"};
    for (size_t k = 0; k < instances.size(); ++k) {
        const Instance& in = instances[k];
        char head[160];
        std::snprintf(head, sizeof head, "[%4zu/%zu] %s %-14.14s n=%-6d W=%-9d", k + 1,
                      instances.size(), in.id.c_str(), in.family.c_str(), in.n, in.capacity);
        std::cout << head;
        int a = 0;
        for (const char* algo : {"td", "bu"}) {
            Row row;
            if (cfg.giveup > 0 && streak[algo] >= cfg.giveup) {
                row.in = &in; row.algo = algo; row.status = "not_run";
                row.note = std::to_string(cfg.giveup) + " consecutive failures on smaller instances";
            } else {
                row = execute(algo, in, cfg);
                bool failed = row.status == "timeout" || row.status == "memory_limit" ||
                              row.status == "error";
                streak[algo] = failed ? streak[algo] + 1 : 0;
            }
            write_row(csv, row, cfg.timeout);
            csv.flush();
            char cell[64];
            if (row.ok) std::snprintf(cell, sizeof cell, "%.4fs", row.tMean);
            else std::snprintf(cell, sizeof cell, "%s", row.status.c_str());
            std::cout << " | " << std::string(names[a++]).substr(0, 2) << " " << cell << std::flush;
        }
        std::cout << '\n';
    }
    csv.close();
    std::cout << "\nRaw results written to " << csvPath << "\n";
    if (cfg.plots) launch_plots(cfg, argv[0]);
    return 0;
}
