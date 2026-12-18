
// REQUIRES C VER 9+ TO RUN <filesystem>
// Usage: fractional_knapsack <dataset_root> [repetitions=10] [output_dir=.]
//
// Every folder under <dataset_root> that holds an instances_*.csv and an
// items_*.csv file is processed. Output files:
//   results_detailed.csv   one row per (instance, strategy)
//   results_summary.csv    averages per (n, family, strategy), used for the graphs
//   solutions_sample.csv   selected items and fractions of the first instance of each folder
//
// Build: g++ -O2 -std=c++17 -o fractional_knapsack fractional_knapsack.cpp

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace std;

// (position of the item in the instance, fraction of it that is taken)
using Solution = vector<pair<int, double>>;

// ---------------------------------------------------------------
// Sorting
// ---------------------------------------------------------------

// Merge sort on item indices, so the original index of every item is kept.
// key[i] is the sort key of item i. Stable, O(n log n) in every case.
static void mergeParts(vector<int>& idx, vector<int>& tmp, int lo, int mid, int hi,
                       const vector<double>& key, bool descending) {
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) {
        bool leftFirst = descending ? key[idx[i]] >= key[idx[j]]
                                    : key[idx[i]] <= key[idx[j]];
        tmp[k++] = leftFirst ? idx[i++] : idx[j++];
    }
    while (i < mid) tmp[k++] = idx[i++];
    while (j < hi) tmp[k++] = idx[j++];
    copy(tmp.begin() + lo, tmp.begin() + hi, idx.begin() + lo);
}

static void mergeSort(vector<int>& idx, vector<int>& tmp, int lo, int hi,
                      const vector<double>& key, bool descending) {
    if (hi - lo <= 1) return;
    int mid = lo + (hi - lo) / 2;
    mergeSort(idx, tmp, lo, mid, key, descending);
    mergeSort(idx, tmp, mid, hi, key, descending);
    mergeParts(idx, tmp, lo, mid, hi, key, descending);
}

static vector<int> sortedOrder(const vector<double>& key, bool descending) {
    int n = (int)key.size();
    vector<int> idx(n), tmp(n);
    for (int i = 0; i < n; i++) idx[i] = i;
    mergeSort(idx, tmp, 0, n, key, descending);
    return idx;
}

// ---------------------------------------------------------------
// The three strategies: each one is a different order of the items
// ---------------------------------------------------------------

static vector<int> orderByValue(const vector<double>& v, const vector<double>&) {
    return sortedOrder(v, true);                 // highest value first
}

static vector<int> orderByWeight(const vector<double>&, const vector<double>& w) {
    return sortedOrder(w, false);                // lowest weight first
}

static vector<int> orderByRatio(const vector<double>& v, const vector<double>& w) {
    vector<double> ratio(v.size());
    for (size_t i = 0; i < v.size(); i++) ratio[i] = v[i] / w[i];
    return sortedOrder(ratio, true);             // highest value/weight first
}

// Takes the items in the given order: whole while they fit, then a fraction of
// the first one that does not fit, then stops. Returns the total value.
static double fractionalKnapsack(const vector<double>& v, const vector<double>& w, double W,
                                 const vector<int>& order, Solution& solution) {
    double remaining = W, totalValue = 0;
    solution.clear();
    for (int i : order) {
        if (remaining <= 0) break;
        if (w[i] <= remaining) {
            totalValue += v[i];
            remaining -= w[i];
            solution.push_back({i, 1.0});
        } else {
            double fraction = remaining / w[i];
            totalValue += fraction * v[i];
            solution.push_back({i, fraction});
            break;
        }
    }
    return totalValue;
}

using OrderFunction = vector<int> (*)(const vector<double>&, const vector<double>&);

struct Strategy {
    const char* name;
    OrderFunction order;
};

static const Strategy STRATEGIES[3] = {
    {"value_first", orderByValue},
    {"weight_first", orderByWeight},
    {"ratio_first", orderByRatio},   // optimal for the fractional problem: the reference
};

// ---------------------------------------------------------------
// CSV reading
// ---------------------------------------------------------------

struct InstanceInfo {
    string id;
    string family = "unknown";
    int n = 0, replicate = 0;
    double capacity = 0;
};

struct ItemsData {
    vector<double> v, w;      // value (profit) and weight of each item
    vector<int> itemIndex;    // item_index as written in the file
};

static string trim(const string& s) {
    const char* blanks = " \t\r\n";
    size_t a = s.find_first_not_of(blanks);
    if (a == string::npos) return "";
    return s.substr(a, s.find_last_not_of(blanks) - a + 1);
}

static string lower(string s) {
    transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)tolower(c); });
    return s;
}

static vector<string> split(const string& line, char sep) {
    vector<string> out;
    string cell;
    stringstream ss(line);
    while (getline(ss, cell, sep)) out.push_back(trim(cell));
    return out;
}

// Columns are found by name. The separator (',' or ';') and a UTF-8 BOM are handled.
static char readHeader(ifstream& f, map<string, int>& col) {
    string line;
    getline(f, line);
    if (line.size() >= 3 && (unsigned char)line[0] == 0xEF) line = line.substr(3);
    char sep = (line.find(';') != string::npos && line.find(',') == string::npos) ? ';' : ',';
    vector<string> names = split(line, sep);
    for (size_t i = 0; i < names.size(); i++) col[lower(names[i])] = (int)i;
    return sep;
}

static vector<InstanceInfo> readInstances(const fs::path& path) {
    ifstream f(path);
    if (!f) throw runtime_error("cannot open " + path.string());
    map<string, int> col;
    char sep = readHeader(f, col);
    if (!col.count("instance_id") || !col.count("capacity"))
        throw runtime_error("missing instance_id or capacity column in " + path.string());

    vector<InstanceInfo> result;
    string line;
    while (getline(f, line)) {
        line = trim(line);
        if (line.empty()) continue;
        vector<string> c = split(line, sep);
        InstanceInfo in;
        in.id = c[col["instance_id"]];
        in.capacity = stod(c[col["capacity"]]);
        if (col.count("family")) in.family = c[col["family"]];
        if (col.count("n")) in.n = stoi(c[col["n"]]);
        if (col.count("replicate")) in.replicate = stoi(c[col["replicate"]]);
        result.push_back(in);
    }
    return result;
}

// Items are grouped by instance_id, so the order of the rows in the file does not matter.
static unordered_map<string, ItemsData> readItems(const fs::path& path) {
    ifstream f(path);
    if (!f) throw runtime_error("cannot open " + path.string());
    map<string, int> col;
    char sep = readHeader(f, col);
    int cId = col.count("instance_id") ? col["instance_id"] : 0;
    int cIdx = col.count("item_index") ? col["item_index"] : 1;
    int cW = col.count("weight") ? col["weight"] : 2;
    int cV = col.count("profit") ? col["profit"] : (col.count("value") ? col["value"] : 3);

    unordered_map<string, ItemsData> result;
    string line;
    while (getline(f, line)) {
        line = trim(line);
        if (line.empty()) continue;
        vector<string> c = split(line, sep);
        ItemsData& d = result[c[cId]];
        d.itemIndex.push_back(stoi(c[cIdx]));
        d.w.push_back(stod(c[cW]));
        d.v.push_back(stod(c[cV]));
    }
    return result;
}

// Folders that contain an instances*.csv file, in alphabetical order.
static vector<fs::path> findFolders(const fs::path& root) {
    set<fs::path> found;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        string name = entry.path().filename().string();
        if (entry.is_regular_file() && name.rfind("instances", 0) == 0 &&
            entry.path().extension() == ".csv")
            found.insert(entry.path().parent_path());
    }
    return {found.begin(), found.end()};
}

// ---------------------------------------------------------------
// Running and timing one strategy
// ---------------------------------------------------------------

struct RunResult {
    double avgTimeUs = 0;     // mean over the repetitions, in microseconds
    double value = 0;
    int itemsTaken = 0;
    double usedWeight = 0;
    bool valid = false;       // weight within the capacity and value consistent with the fractions
    Solution sol;
};

static RunResult runStrategy(const Strategy& s, const ItemsData& d, double W, int reps) {
    using clock = chrono::steady_clock;
    auto solve = [&](Solution& sol) { return fractionalKnapsack(d.v, d.w, W, s.order(d.v, d.w), sol); };

    RunResult r;
    solve(r.sol);                                // warm-up run, not timed

    double totalUs = 0;
    for (int k = 0; k < reps; k++) {
        Solution tmp;
        auto t0 = clock::now();
        double value = solve(tmp);               // the sort is part of the measured time
        auto t1 = clock::now();
        totalUs += chrono::duration<double, micro>(t1 - t0).count();
        r.value = value;
        r.sol.swap(tmp);
    }
    r.avgTimeUs = totalUs / reps;

    double weightSum = 0, valueSum = 0;
    for (const auto& [i, fraction] : r.sol) {
        weightSum += fraction * d.w[i];
        valueSum += fraction * d.v[i];
    }
    r.itemsTaken = (int)r.sol.size();
    r.usedWeight = weightSum;
    r.valid = weightSum <= W * (1 + 1e-9) + 1e-9 &&
              fabs(valueSum - r.value) <= 1e-6 * max(1.0, fabs(r.value));
    return r;
}

// ---------------------------------------------------------------
// Main
// ---------------------------------------------------------------

struct Accumulator {
    double time = 0, value = 0, gap = 0;
    int count = 0, invalid = 0;
};

int main(int argc, char** argv) {
    if (argc < 2) {
        cerr << "Usage: " << argv[0] << " <dataset_root> [repetitions=10] [output_dir=.]\n";
        return 1;
    }
    fs::path root = argv[1];
    int reps = argc > 2 ? max(1, atoi(argv[2])) : 10;
    fs::path outDir = argc > 3 ? argv[3] : ".";

    if (!fs::is_directory(root)) {
        cerr << "Dataset folder not found: " << root << "\n";
        return 1;
    }
    fs::create_directories(outDir);

    vector<fs::path> folders = findFolders(root);
    if (folders.empty()) {
        cerr << "No instances_*.csv found under " << root << "\n";
        return 1;
    }

    ofstream detailed(outDir / "results_detailed.csv");
    ofstream sample(outDir / "solutions_sample.csv");
    detailed << setprecision(12);
    sample << setprecision(12);
    detailed << "folder,instance_id,family,n,replicate,capacity,strategy,avg_time_us,"
                "total_value,items_taken,used_weight,valid,gap_vs_ratio_percent\n";
    sample << "folder,instance_id,strategy,item_index,fraction\n";

    map<tuple<int, string, int>, Accumulator> summary;   // (n, family, strategy)

    for (const fs::path& folder : folders) {
        fs::path instancesFile, itemsFile;
        for (const auto& entry : fs::directory_iterator(folder)) {
            string name = entry.path().filename().string();
            if (entry.path().extension() != ".csv") continue;
            if (name.rfind("instances", 0) == 0) instancesFile = entry.path();
            if (name.rfind("items", 0) == 0) itemsFile = entry.path();
        }
        if (instancesFile.empty() || itemsFile.empty()) {
            cerr << "skipping " << folder << " (instances or items file missing)\n";
            continue;
        }

        string folderName = folder.filename().string();
        cout << "== " << folderName << " ... " << flush;

        vector<InstanceInfo> instances = readInstances(instancesFile);
        unordered_map<string, ItemsData> items = readItems(itemsFile);

        bool sampleWritten = false;
        int done = 0;
        for (const InstanceInfo& in : instances) {
            auto found = items.find(in.id);
            if (found == items.end()) {
                cerr << "no items for " << in.id << "\n";
                continue;
            }
            const ItemsData& d = found->second;
            int n = in.n > 0 ? in.n : (int)d.v.size();

            RunResult res[3];
            for (int s = 0; s < 3; s++) res[s] = runStrategy(STRATEGIES[s], d, in.capacity, reps);

            // gap = value lost compared to Strategy 3, in percent
            double best = res[2].value;
            for (int s = 0; s < 3; s++) {
                double gap = best > 0 ? (best - res[s].value) / best * 100.0 : 0.0;
                detailed << folderName << ',' << in.id << ',' << in.family << ',' << n << ','
                         << in.replicate << ',' << in.capacity << ',' << STRATEGIES[s].name << ','
                         << res[s].avgTimeUs << ',' << res[s].value << ',' << res[s].itemsTaken << ','
                         << res[s].usedWeight << ',' << (res[s].valid ? 1 : 0) << ',' << gap << '\n';

                Accumulator& a = summary[{n, in.family, s}];
                a.time += res[s].avgTimeUs;
                a.value += res[s].value;
                a.gap += gap;
                a.count++;
                if (!res[s].valid) a.invalid++;

                if (!sampleWritten)
                    for (const auto& [i, fraction] : res[s].sol)
                        sample << folderName << ',' << in.id << ',' << STRATEGIES[s].name << ','
                               << d.itemIndex[i] << ',' << fraction << '\n';
            }
            sampleWritten = true;
            done++;
        }
        cout << done << " instances done\n";
    }

    ofstream summaryFile(outDir / "results_summary.csv");
    summaryFile << setprecision(12);
    summaryFile << "n,family,strategy,instances,avg_time_us,avg_value,"
                   "avg_gap_vs_ratio_percent,invalid_runs\n";
    for (const auto& [key, a] : summary) {
        const auto& [n, family, s] = key;
        summaryFile << n << ',' << family << ',' << STRATEGIES[s].name << ',' << a.count << ','
                    << a.time / a.count << ',' << a.value / a.count << ',' << a.gap / a.count << ','
                    << a.invalid << '\n';
    }

    cout << "\nWritten to " << outDir.string() << ": results_detailed.csv, results_summary.csv, "
         << "solutions_sample.csv\n";
    return 0;
}
