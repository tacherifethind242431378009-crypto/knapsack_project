"""Report figures and tables for the fractional knapsack (3 greedy strategies).

Usage:   python plot_fractional_report.py <results_detailed.csv> [output_dir]
Needs:   pip install pandas matplotlib numpy

Figures
  fig1_gap_by_family.png   -> questions 1, 3, 4  (loss of each strategy, every family)
  fig2_value_vs_ratio.png  -> question 2         (Strategy 3 gives the max value)
  fig3_time.png            -> questions 6, 7     (execution time vs n)
Tables (CSV, open in Excel)
  table_execution_times_by_n.csv
  table_gap_by_family.csv
  table_times_by_family_and_n.csv   (full table, for the appendix)
"""
import os
import sys

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

in_file = sys.argv[1] if len(sys.argv) > 1 else "results_detailed.csv"
out_dir = sys.argv[2] if len(sys.argv) > 2 else "."
os.makedirs(out_dir, exist_ok=True)

STRATS = ["value_first", "weight_first", "ratio_first"]
LABEL = {"value_first": "Strategy 1: highest value first",
         "weight_first": "Strategy 2: lowest weight first",
         "ratio_first": "Strategy 3: highest value/weight ratio"}
COLOR = {"value_first": "tab:blue", "weight_first": "tab:orange", "ratio_first": "tab:green"}
MARK = {"value_first": "o", "weight_first": "s", "ratio_first": "^"}
FAMILY_ORDER = ["uncorrelated", "weakly_correlated", "strongly_correlated",
                "inverse_strongly_correlated", "almost_equal_weights", "small_capacity",
                "large_capacity", "subset_sum", "multiple_optima", "greedy_trap"]
TOL = 1e-7          # gap (in %) below which a strategy counts as optimal

# ---------------------------------------------------------------- load
d = pd.read_csv(in_file)
w = d.pivot_table(index=["instance_id", "family", "n"], columns="strategy",
                  values=["total_value", "avg_time_us", "gap_vs_ratio_percent"])
w.columns = [f"{a}|{b}" for a, b in w.columns]
w = w.reset_index()
fams = [f for f in FAMILY_ORDER if f in set(w.family)] + \
       sorted(set(w.family) - set(FAMILY_ORDER))
sizes = sorted(w.n.unique())
per_n = int(w.groupby("n").size().min())
print(f"{len(w)} instances, {len(fams)} families, {len(sizes)} sizes")

# ================================================================ FIGURE 1
g_mean = w.groupby("family")[[f"gap_vs_ratio_percent|{s}" for s in STRATS]].mean().loc[fams]
g_max = w.groupby("family")[[f"gap_vs_ratio_percent|{s}" for s in STRATS]].max().loc[fams]
fig, ax = plt.subplots(figsize=(13.5, 6))
bw = 0.27
for k, s in enumerate(STRATS):
    xs = np.arange(len(fams)) + (k - 1) * bw
    vals = g_mean[f"gap_vs_ratio_percent|{s}"].values
    ax.bar(xs, vals, bw, color=COLOR[s], label=LABEL[s])
    ax.scatter(xs, g_max[f"gap_vs_ratio_percent|{s}"].values, marker="D", s=22,
               facecolor="white", edgecolor="black", zorder=3,
               label="worst instance" if k == 0 else None)
    for x, v in zip(xs, vals):
        ax.text(x, v + 1.0, f"{v:.1f}", ha="center", va="bottom", fontsize=8)
ax.set_xticks(range(len(fams)))
ax.set_xticklabels([f.replace("_", "\n") for f in fams], fontsize=9)
ax.set_ylabel("Value lost compared to the optimum (%)\n(0 = optimal, higher = worse)")
ax.set_ylim(0, max(g_max.values.max() * 1.1, 10))
ax.set_title(f"Quality gap of the three strategies, all families "
             f"(bars = average over all {len(sizes)} sizes, {int(w.groupby('family').size().min())} instances per family)")
ax.grid(True, axis="y", alpha=0.3)
ax.legend(loc="upper right")
fig.tight_layout()
fig.savefig(os.path.join(out_dir, "fig1_gap_by_family.png"), dpi=200)
plt.close(fig)

# ================================================================ FIGURE 2
cmap = plt.get_cmap("tab10")
fig, axes = plt.subplots(1, 3, figsize=(16, 5.2), gridspec_kw={"width_ratios": [1, 1, 0.8]})
vmin = min(w[f"total_value|{s}"][w[f"total_value|{s}"] > 0].min() for s in STRATS)
vmax = max(w[f"total_value|{s}"].max() for s in STRATS)
for ax, s in zip(axes[:2], ["value_first", "weight_first"]):
    for i, f in enumerate(fams):
        g = w[w.family == f]
        ax.scatter(g["total_value|ratio_first"], g[f"total_value|{s}"], s=5, alpha=0.35,
                   color=cmap(i % 10), label=f.replace("_", " "))
    ax.plot([vmin, vmax], [vmin, vmax], "k--", lw=1)
    above = int((w[f"total_value|{s}"] > w["total_value|ratio_first"] * (1 + 1e-9)).sum())
    ax.set_xscale("log"); ax.set_yscale("log")
    ax.set_xlabel("Strategy 3 total value (optimum, log scale)")
    ax.set_ylabel(f"{LABEL[s].split(':')[0]} total value (log scale)")
    ax.set_title(f"{LABEL[s]}\none dot = one instance; points above the dashed line: {above}", fontsize=10)
    ax.grid(True, which="both", alpha=0.25)
axes[0].legend(fontsize=7, markerscale=3, loc="upper left", ncol=1)
share = [100 * (w[f"gap_vs_ratio_percent|{s}"] < TOL).mean() for s in STRATS]
bars = axes[2].bar(["Strategy 1\nvalue", "Strategy 2\nweight", "Strategy 3\nratio"], share,
                   color=[COLOR[s] for s in STRATS])
for b, v in zip(bars, share):
    axes[2].text(b.get_x() + b.get_width() / 2, v + 1, f"{v:.1f}%", ha="center", fontweight="bold")
axes[2].set_ylim(0, 112)
axes[2].set_ylabel("% of instances where the strategy reaches the best value")
axes[2].set_title(f"Reaches the optimum in\n(all {len(w)} instances)", fontsize=10)
axes[2].grid(True, axis="y", alpha=0.3)
fig.suptitle("Strategy 3 never gives less value than Strategies 1 and 2", fontsize=12)
fig.tight_layout()
fig.savefig(os.path.join(out_dir, "fig2_value_vs_ratio.png"), dpi=200)
plt.close(fig)

# ================================================================ FIGURE 3
med = w.groupby("n")[[f"avg_time_us|{s}" for s in STRATS]].median()
mean = w.groupby("n")[[f"avg_time_us|{s}" for s in STRATS]].mean()
fig, axes = plt.subplots(1, 2, figsize=(13, 4.8))
for s in STRATS:
    axes[0].plot(sizes, med[f"avg_time_us|{s}"], label=LABEL[s], color=COLOR[s], marker=MARK[s])
    axes[1].plot(sizes, med[f"avg_time_us|{s}"] * 1000 / (np.array(sizes) * np.log2(sizes)),
                 label=LABEL[s], color=COLOR[s], marker=MARK[s])
axes[0].set_xscale("log"); axes[0].set_yscale("log")
axes[0].set_xlabel("Number of items n (log scale)")
axes[0].set_ylabel("Median execution time (microseconds, log scale)")
axes[0].set_title("Execution time against n")
axes[0].grid(True, which="both", alpha=0.3); axes[0].legend()
axes[1].set_xscale("log")
axes[1].set_xlabel("Number of items n (log scale)")
axes[1].set_ylabel("Time / (n x log2 n)   [nanoseconds]")
axes[1].set_ylim(0, None)
axes[1].set_title("Time divided by n log n (flat line = n log n growth)")
axes[1].grid(True, which="both", alpha=0.3)
fig.suptitle(f"Median over {per_n} instances per size (10 families x 100)", fontsize=11)
fig.tight_layout()
fig.savefig(os.path.join(out_dir, "fig3_time.png"), dpi=200)
plt.close(fig)

# ================================================================ TABLES
t = pd.DataFrame({"n": sizes, "instances": [per_n] * len(sizes)}).set_index("n")
for s in STRATS:
    t[f"median_us_{s}"] = med[f"avg_time_us|{s}"]
for s in STRATS:
    t[f"mean_us_{s}"] = mean[f"avg_time_us|{s}"]
t["ratio_vs_value_%"] = (med["avg_time_us|ratio_first"] / med["avg_time_us|value_first"] - 1) * 100
t["ratio_vs_weight_%"] = (med["avg_time_us|ratio_first"] / med["avg_time_us|weight_first"] - 1) * 100
t["ns_per_nlog2n_ratio"] = med["avg_time_us|ratio_first"] * 1000 / (t.index * np.log2(t.index))
t.round(3).to_csv(os.path.join(out_dir, "table_execution_times_by_n.csv"))

rows = []
for f in fams:
    g = w[w.family == f]
    r = {"family": f, "instances": len(g)}
    for s in ["value_first", "weight_first"]:
        x = g[f"gap_vs_ratio_percent|{s}"]
        r[f"{s}_mean_gap_%"] = x.mean(); r[f"{s}_median_gap_%"] = x.median()
        r[f"{s}_max_gap_%"] = x.max(); r[f"{s}_%_instances_optimal"] = 100 * (x < TOL).mean()
    r["all_three_equal_%"] = 100 * ((g["gap_vs_ratio_percent|value_first"] < TOL) &
                                    (g["gap_vs_ratio_percent|weight_first"] < TOL)).mean()
    rows.append(r)
allr = {"family": "ALL", "instances": len(w)}
for s in ["value_first", "weight_first"]:
    x = w[f"gap_vs_ratio_percent|{s}"]
    allr[f"{s}_mean_gap_%"] = x.mean(); allr[f"{s}_median_gap_%"] = x.median()
    allr[f"{s}_max_gap_%"] = x.max(); allr[f"{s}_%_instances_optimal"] = 100 * (x < TOL).mean()
allr["all_three_equal_%"] = 100 * ((w["gap_vs_ratio_percent|value_first"] < TOL) &
                                   (w["gap_vs_ratio_percent|weight_first"] < TOL)).mean()
rows.append(allr)
pd.DataFrame(rows).round(3).to_csv(os.path.join(out_dir, "table_gap_by_family.csv"), index=False)

full = w.groupby(["n", "family"])[[f"avg_time_us|{s}" for s in STRATS]].median().reset_index()
full.columns = ["n", "family"] + [f"median_us_{s}" for s in STRATS]
full.round(3).to_csv(os.path.join(out_dir, "table_times_by_family_and_n.csv"), index=False)

print("\nExecution times (median, microseconds):")
print(t[[f"median_us_{s}" for s in STRATS] + ["ratio_vs_value_%", "ratio_vs_weight_%"]].round(2).to_string())
print("\nSaved: fig1_gap_by_family.png, fig2_value_vs_ratio.png, fig3_time.png and 3 CSV tables in", out_dir)
