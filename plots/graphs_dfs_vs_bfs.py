

import os
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from matplotlib.ticker import ScalarFormatter
from matplotlib.colors import ListedColormap, BoundaryNorm
from matplotlib.patches import Patch

# >>>>>> Input CSV paths (semicolon-separated) <<<<<<
CSV_DFS = "results_dfs.csv"
CSV_BFS = "results_bfs.csv"

DOSSIER = os.path.dirname(os.path.abspath(CSV_DFS))
def chemin(nom_fichier):
    return os.path.join(DOSSIER, nom_fichier)

# ----- Global Report Styling -----
plt.rcParams.update({
    "font.sans-serif": ["DejaVu Sans", "Arial", "Helvetica"],
    "axes.edgecolor": "#CCCCCC",
    "axes.linewidth": 0.8,
    "axes.titlesize": 11,
    "axes.titleweight": "bold",
    "axes.labelsize": 10,
    "xtick.labelsize": 9,
    "ytick.labelsize": 9,
    "legend.fontsize": 8.5,
    "figure.facecolor": "white",
    "axes.facecolor": "#FAFAFA",
})

# ----- 1) Load Datasets -----
dfs = pd.read_csv(CSV_DFS, sep=";")
bfs = pd.read_csv(CSV_BFS, sep=";")

if "peak_nodes_bfs" not in bfs.columns:
    if "queue_bfs" in bfs.columns:
        bfs = bfs.rename(columns={"queue_bfs": "peak_nodes_bfs"})
    else:
        raise SystemExit("Missing BFS memory column. Available: " + str(list(bfs.columns)))

# ----- 2) Filter Common Solved Instances (All 3 OK) -----
bfs_utile = bfs[["instance_id", "status_bfs", "value_bfs", "time_bfs_us", "peak_nodes_bfs"]]
fusion = dfs.merge(bfs_utile, on="instance_id", how="inner")
commun = fusion[(fusion["status_rec"] == "OK") &
                (fusion["status_iter"] == "OK") &
                (fusion["status_bfs"] == "OK")].copy()

differents = commun[(commun["value_rec"] != commun["value_iter"]) |
                    (commun["value_rec"] != commun["value_bfs"])]
print("Common solved instances:", len(commun))
print("Optimal value mismatches:", len(differents))

# ----- 3) Two Composition-Consistent Views (Avoids Artificial Dip) -----
toutes_familles = set(commun["family"].unique())
familles_par_n = commun.groupby("n")["family"].apply(set)
tailles_A = [n for n in familles_par_n.index if familles_par_n[n] == toutes_familles]
familles_B = set.intersection(*familles_par_n.values)

vue_A = commun[commun["n"].isin(tailles_A)]
vue_B = commun[commun["family"].isin(familles_B)]
titre_A = "All 10 Families (n = 10, 20)"
titre_B = f"Family Solved Across All Sizes: {', '.join(sorted(familles_B))}"

cols_metrics = ["time_rec_us", "time_iter_us", "time_bfs_us",
                "depth_rec", "stack_iter", "peak_nodes_bfs"]
moy_A = vue_A.groupby("n")[cols_metrics].mean()
moy_B = vue_B.groupby("n")[cols_metrics].mean()

# Export summary CSV tables
tab_A = moy_A.copy()
tab_A.insert(0, "vue", "A_all_families")
tab_A.insert(1, "nb_instances", vue_A.groupby("n").size())
tab_B = moy_B.copy()
tab_B.insert(0, "vue", "B_" + "+".join(sorted(familles_B)))
tab_B.insert(1, "nb_instances", vue_B.groupby("n").size())
pd.concat([tab_A, tab_B]).round(2).to_csv(chemin("tableau_exhaustive.csv"), sep=";")

C_REC  = "#2563EB"  # Royal Blue
C_ITER = "#F59E0B"  # Warm Amber
C_BFS  = "#10B981"  # Emerald Teal
C_THEO = "#6B7280"  # Muted Slate Gray

def pos(s):
    return s.where(s > 0)

def format_clean_x_ticks(ax, x_vals):
    ax.xaxis.set_major_formatter(ScalarFormatter())
    ax.xaxis.set_minor_formatter(plt.NullFormatter())
    ax.set_xticks(x_vals)
    ax.set_xticklabels([str(int(v)) for v in x_vals], rotation=35 if len(x_vals) > 5 else 0)

def make_dual_plot_with_theory(filename, suptitle, ylabel, curves, theory_curves_A, theory_curves_B, ymin=None):
    fig, axes = plt.subplots(1, 2, figsize=(14, 5.4), dpi=200)
    for ax, moy, sub, th_list, is_log_x in [
        (axes[0], moy_A, titre_A, theory_curves_A, False),
        (axes[1], moy_B, titre_B, theory_curves_B, True),
    ]:
        for col, label, color, marker, ls in curves:
            ax.plot(moy.index, pos(moy[col]), marker=marker, markersize=6.5, linewidth=2.2,
                    linestyle=ls, color=color, label=label, zorder=3)

        for th_y, th_label, th_color, th_ls in th_list:
            ax.plot(moy.index, th_y, linestyle=th_ls, linewidth=1.8,
                    color=th_color, alpha=0.85, label=th_label, zorder=2)

        if is_log_x:
            ax.set_xscale("log")
            ax.set_xlabel("Number of Items n (log scale)")
        else:
            ax.set_xlim(8.5, 21.5)
            ax.set_xlabel("Number of Items n")

        format_clean_x_ticks(ax, list(moy.index))
        ax.set_yscale("log")
        if ymin is not None:
            ax.set_ylim(bottom=ymin)

        ax.set_title(sub, pad=10, color="#1F2937")
        ax.set_ylabel(ylabel)
        ax.grid(True, which="major", linestyle="-", alpha=0.45, color="#D1D5DB")
        ax.grid(True, which="minor", linestyle=":", alpha=0.25, color="#E5E7EB")
        ax.spines["top"].set_visible(False)
        ax.spines["right"].set_visible(False)
        ax.legend(frameon=True, facecolor="white", edgecolor="#E5E7EB", loc="best", fontsize=8)

    fig.suptitle(suptitle, fontsize=13, fontweight="bold", color="#111827", y=0.98)
    plt.tight_layout(rect=(0, 0, 1, 0.94))
    plt.savefig(chemin(filename), dpi=200)
    plt.close()

n_A = np.array(moy_A.index, dtype=float)
n_B = np.array(moy_B.index, dtype=float)

# ----- Graph 1: Execution Time + Theoretical Complexity -----
th_time_A = moy_A["time_rec_us"].iloc[0] * (2.0 ** (n_A - 10.0))
th_lin_B  = 0.1 * (n_B / 20.0)

make_dual_plot_with_theory(
    "exh1_temps_comparaison.png",
    "Exhaustive Search Execution Time vs. Theoretical Complexity",
    "Mean Execution Time (µs, log scale)",
    curves=[
        ("time_rec_us",  r"Recursive DFS — Time $O(2^n)$", C_REC,  "o", "-"),
        ("time_iter_us", r"Iterative DFS — Time $O(2^n)$", C_ITER, "D", "--"),
        ("time_bfs_us",  r"BFS — Time $O(2^n)$",           C_BFS,  "s", "-"),
    ],
    theory_curves_A=[(th_time_A, r"Theoretical Worst Case $\propto 2^n$", C_THEO, ":")],
    theory_curves_B=[(th_lin_B,  r"Pruned Reference $\propto n$ (greedy_trap)", C_THEO, ":")],
    ymin=0.05
)

# ----- Graph 2: Peak Memory + Theoretical Space Complexity -----
th_mem_n_A  = n_A
th_mem_2n_A = moy_A["peak_nodes_bfs"].iloc[0] * (2.0 ** (n_A - 10.0))
th_mem_n_B  = n_B

make_dual_plot_with_theory(
    "exh2_memoire_comparaison.png",
    "Exhaustive Search Peak Memory vs. Theoretical Space Complexity",
    "Peak Elements in Memory (count, log scale)",
    curves=[
        ("depth_rec",      r"Recursive DFS (Call Stack) — Space $O(n)$", C_REC,  "o", "-"),
        ("stack_iter",     r"Iterative DFS (Explicit Stack) — Space $O(n)$", C_ITER, "D", "--"),
        ("peak_nodes_bfs", r"BFS (Peak Queue Nodes) — Space $O(2^n)$",   C_BFS,  "s", "-"),
    ],
    theory_curves_A=[
        (th_mem_n_A,  r"Theoretical DFS Space $= n$ ($O(n)$)",   "#1E3A8A", ":"),
        (th_mem_2n_A, r"Theoretical BFS Space $\propto 2^n$ ($O(2^n)$)", "#065F46", ":"),
    ],
    theory_curves_B=[
        (th_mem_n_B,  r"Theoretical Depth $= n$ ($O(n)$)",       "#1E3A8A", ":"),
    ],
    ymin=1
)

# ----- Graph 3: Solved Benchmark Families Heatmap -----
tailles = sorted(set(dfs["n"]) | set(bfs["n"]))
familles = sorted(set(dfs["family"]) | set(bfs["family"]))

FAMILY_LABELS = {
    "almost_equal_weights": "Almost Equal Weights",
    "greedy_trap": "Greedy Trap",
    "inverse_strongly_correlated": "Inverse Strongly Correlated",
    "large_capacity": "Large Capacity",
    "multiple_optima": "Multiple Optima",
    "small_capacity": "Small Capacity",
    "strongly_correlated": "Strongly Correlated",
    "subset_sum": "Subset Sum",
    "uncorrelated": "Uncorrelated",
    "weakly_correlated": "Weakly Correlated",
}

def cell_info(table, col, n, fam):
    sub = table[(table["n"] == n) & (table["family"] == fam) & (table[col] != "SKIPPED")]
    if len(sub) == 0:
        return -1, "—"
    nb_ok = int((sub[col] == "OK").sum())
    tot = len(sub)
    txt = f"{nb_ok}/{tot}"
    if nb_ok == tot:
        return 2, txt
    if nb_ok > 0:
        return 1, txt
    return 0, txt

C_SKIP = "#E5E7EB"
C_FAIL = "#FCA5A5"
C_PART = "#FDE047"
C_OK   = "#86EFAC"

cmap = ListedColormap([C_SKIP, C_FAIL, C_PART, C_OK])
norm = BoundaryNorm([-1.5, -0.5, 0.5, 1.5, 2.5], 4)

fig, axes = plt.subplots(1, 3, figsize=(22, 6.5), sharey=True, dpi=200)
algos = [
    ("Recursive DFS", dfs, "status_rec"),
    ("Iterative DFS", dfs, "status_iter"),
    ("Breadth-First Search (BFS)", bfs, "status_bfs"),
]

for ax, (nom, table, col) in zip(axes, algos):
    grid = np.zeros((len(familles), len(tailles)))
    for r, fam in enumerate(familles):
        for c, n in enumerate(tailles):
            code, txt = cell_info(table, col, n, fam)
            grid[r, c] = code
            txt_color = "#6B7280" if code == -1 else "#111827"
            fw = "bold" if code == 2 else "normal"
            fs = 6.5 if len(txt) >= 6 else 7.8
            ax.text(c, r, txt, ha="center", va="center", fontsize=fs,
                    color=txt_color, fontweight=fw)

    ax.imshow(grid, cmap=cmap, norm=norm, aspect="auto")
    ax.set_xticks(np.arange(-0.5, len(tailles), 1), minor=True)
    ax.set_yticks(np.arange(-0.5, len(familles), 1), minor=True)
    ax.grid(which="minor", color="white", linestyle="-", linewidth=2.2)
    ax.tick_params(which="minor", bottom=False, left=False)

    ax.set_xticks(range(len(tailles)))
    ax.set_xticklabels(tailles, rotation=45, ha="right", fontsize=8.5)
    ax.set_yticks(range(len(familles)))
    ax.set_yticklabels([FAMILY_LABELS.get(f, f) for f in familles], fontsize=10, fontweight="medium")
    ax.set_xlabel("Number of Items (n)", labelpad=8, fontweight="medium")
    ax.set_title(nom, pad=10, fontsize=12, fontweight="bold", color="#111827")
    for spine in ax.spines.values():
        spine.set_visible(False)

legend_handles = [
    Patch(facecolor=C_OK,   edgecolor="#4ADE80", label="All Solved (100% OK)"),
    Patch(facecolor=C_PART, edgecolor="#FACC15", label="Partially Solved"),
    Patch(facecolor=C_FAIL, edgecolor="#F87171", label="Failed (Timeout / Memory Limit)"),
    Patch(facecolor=C_SKIP, edgecolor="#D1D5DB", label="Skipped / Not Run"),
]
fig.legend(handles=legend_handles, loc="lower center", ncol=4, frameon=True,
           facecolor="white", edgecolor="#E5E7EB", fontsize=9.5, bbox_to_anchor=(0.5, 0.01))
fig.suptitle("Solved Benchmark Families by Algorithm and Problem Size (OK / Launched)",
             fontsize=14, fontweight="bold", color="#111827", y=0.97)
plt.tight_layout(rect=(0, 0.07, 1, 0.93))
plt.savefig(chemin("exh3_familles_resolues.png"), dpi=200)
plt.close()

# ----- Graph 4: Solve Rate & Failure Modes (Timeout vs Memory Limit) -----
fig, axes = plt.subplots(1, 3, figsize=(16.5, 4.8), sharey=True, dpi=200)
for idx, (ax, (nom, table, col)) in enumerate(zip(axes, algos)):
    records = []
    for n in tailles:
        sub = table[(table["n"] == n) & (table[col] != "SKIPPED")]
        tot = len(sub)
        if tot == 0:
            records.append({"n": str(n), "OK": 0, "TIMEOUT": 0, "MEMORY_LIMIT": 0})
        else:
            vc = sub[col].value_counts()
            records.append({
                "n": str(n),
                "OK": 100.0 * vc.get("OK", 0) / tot,
                "TIMEOUT": 100.0 * vc.get("TIMEOUT", 0) / tot,
                "MEMORY_LIMIT": 100.0 * vc.get("MEMORY_LIMIT", 0) / tot,
            })
    df_st = pd.DataFrame(records)
    x = np.arange(len(tailles))
    ax.bar(x, df_st["OK"], color="#10B981", edgecolor="white", linewidth=0.6, label="Solved (OK)")
    ax.bar(x, df_st["TIMEOUT"], bottom=df_st["OK"], color="#F59E0B", edgecolor="white", linewidth=0.6, label="Timeout")
    ax.bar(x, df_st["MEMORY_LIMIT"], bottom=df_st["OK"] + df_st["TIMEOUT"], color="#EF4444", edgecolor="white", linewidth=0.6, label="Memory Limit")

    ax.set_xticks(x)
    ax.set_xticklabels(df_st["n"], rotation=45, ha="right", fontsize=8.5)
    ax.set_ylim(0, 105)
    ax.set_xlabel("Number of Items (n)")
    if idx == 0:
        ax.set_ylabel("Share of Launched Instances (%)")
    ax.set_title(nom, pad=10, fontsize=11, fontweight="bold")
    ax.grid(axis="y", linestyle="--", alpha=0.4, color="#D1D5DB")
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    if idx == 2:
        ax.legend(loc="upper right", frameon=True, facecolor="white", edgecolor="#E5E7EB")

fig.suptitle("Solve Rate & Failure Modes (Timeout vs. Memory Limit) by Problem Size",
             fontsize=13, fontweight="bold", color="#111827", y=0.98)
plt.tight_layout(rect=(0, 0, 1, 0.93))
plt.savefig(chemin("exh4_taux_resolution_echecs.png"), dpi=200)
plt.close()

print("Done: 4 report-ready PNG figures generated.")