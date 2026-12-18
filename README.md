# knapsack_project
# Knapsack Problem Benchmarks (Fractional & 0/1)

> **Layout vs. execution note:** Files are separated into `code/`, `plots/`, `results/`, and the report folder for readability on GitHub. If you re-run the benchmarks or plotting scripts locally and hit path issues, copy the needed scripts, `data/`, and output files into a single working directory before executing .
> 
> **Datasets not included:** . Place the dataset folders (`knapsack_n0010` through `knapsack_n10000`).

This repository contains C++ implementations, benchmark results, plots, and the report for comparing greedy **Fractional Knapsack** strategies and exact **0/1 Knapsack** solvers (**Dynamic Programming**, **BFS**, and **DFS**) across problem sizes up to `n = 10000`.

## Repository Structure

```text
.
├── code/                         # C++ benchmark implementations
│   ├── fractional_knapsack.cpp   # Greedy Fractional Knapsack (3 sorting strategies)
│   ├── knapsack_dp.cpp           # 0/1 Knapsack DP (Top-Down memoization vs. Bottom-Up tabulation)
│   ├── bfsKnapsack.cpp           # 0/1 Knapsack exact BFS state-space search
│   └── DFS.cpp                   # 0/1 Knapsack exact DFS (recursive vs. iterative)
├── plots/                        # Generated figures and graphs
├── results/                      # Benchmark outputs organized by problem type
│   ├── greedy/
│   └── Knapsack01/
│       ├── DP/
│       ├── BFS/
│       └── DFS/
├── report.pdf                    # Final project report
└── README.md

Note on extra graphs and tables: plots/ and results/ include additional graphs and summary/detailed tables beyond those cited in the report. Because the report had a strict 30-page limit, not all supplementary figures and tables could be included in the main document.


