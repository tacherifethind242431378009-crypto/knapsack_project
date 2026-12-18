#!/usr/bin/env python3
"""
Draws the SVG graphs from  <out>/results.csv  (written by knapsack_dp.cpp).
It is started automatically by the C++ program, but you can also run it alone:

    pip install matplotlib numpy
    python plot_results.py --out results

Graphs written to <out>/ :
    fig1_time_vs_n.svg            execution time vs number of items
    fig2_solved_instances.svg     how many instances each algorithm solved
    fig3_time_vs_capacity.svg     effect of the capacity W on the time
    fig4_time_vs_nW.svg           measured time vs n*W   (theory: O(nW))
    fig5_memory_vs_nW.svg         measured memory vs n*W (theory: O(nW))
    fig6_topdown_vs_bottomup.svg  per-instance time ratio TD / BU
    fig7_families.svg             behaviour per instance family
It also prints a summary table and writes <out>/summary_by_n.csv.
"""
import argparse
import csv
import statistics
import sys
from collections import defaultdict
from pathlib import Path

ALGOS = ("td", "bu")
LABELS = {"td": "Top-down (recursive + memoization)",
          "bu": "Bottom-up (iterative + tabulation)"}
SHORT = {"td": "Top-down", "bu": "Bottom-up"}
COLORS = {"td": "#0072B2", "bu": "#D55E00"}
MARKERS = {"td": "o", "bu": "s"}
LINESTYLES = {"td": "-", "bu": "--"}


# ----------------------------------------------------------------------------
# Loading + console summary
# ----------------------------------------------------------------------------
def _num(s, cast=float):
    return cast(s) if s not in ("", None) else None


def load_rows(csv_path):
    if not Path(csv_path).exists():
        sys.exit(f"[error] {csv_path} not found - run the C++ benchmark first.")
    rows = []
    with open(csv_path, newline="", encoding="utf-8") as fh:
        for r in csv.DictReader(fh):
            for k in ("n", "replicate", "capacity", "nW"):
                r[k] = int(r[k])
            for k in ("time_mean_s", "time_min_s", "time_max_s", "time_std_s",
                      "mem_mb", "timeout_s"):
                r[k] = _num(r[k])
            r["value"] = _num(r["value"], int)
            r["states"] = _num(r["states"], int)
            rows.append(r)
    if not rows:
        sys.exit("[error] results.csv is empty")
    return rows


def print_summary(rows, out_dir):
    sizes = sorted({r["n"] for r in rows})
    print("\n" + "=" * 92)
    print(f"{'n':>6} | {'algo':<10} | {'solved':>9} | {'mean time (s)':>14} | "
          f"{'max time (s)':>13} | {'mean mem (MB)':>13}")
    print("-" * 92)
    summary = []
    for n in sizes:
        for a in ALGOS:
            allr = [r for r in rows if r["n"] == n and r["algo"] == a]
            ok = [r for r in allr if r["status"] == "ok"]
            mt = statistics.fmean(r["time_mean_s"] for r in ok) if ok else None
            xt = max(r["time_mean_s"] for r in ok) if ok else None
            mm = statistics.fmean(r["mem_mb"] for r in ok) if ok else None
            fails = {s: sum(1 for r in allr if r["status"] == s)
                     for s in ("timeout", "memory_limit", "not_run", "error")}
            print(f"{n:>6} | {SHORT[a]:<10} | {len(ok):>3}/{len(allr):<5} | "
                  f"{'-' if mt is None else format(mt, '.6f'):>14} | "
                  f"{'-' if xt is None else format(xt, '.6f'):>13} | "
                  f"{'-' if mm is None else format(mm, '.1f'):>13}")
            summary.append(dict(n=n, algo=a, solved=len(ok), total=len(allr),
                                mean_time_s=mt, max_time_s=xt, mean_mem_mb=mm, **fails))
    print("=" * 92)
    with open(Path(out_dir) / "summary_by_n.csv", "w", newline="", encoding="utf-8") as fh:
        w = csv.DictWriter(fh, fieldnames=list(summary[0]))
        w.writeheader()
        w.writerows(summary)

    for a in ALGOS:
        ok = [r for r in rows if r["algo"] == a and r["status"] == "ok"]
        if ok:
            big_n = max(ok, key=lambda r: r["n"])
            big_s = max(ok, key=lambda r: r["nW"])
            print(f"{SHORT[a]:<10} largest n solved: {big_n['n']:,}   "
                  f"largest n*W solved: {big_s['nW']:,} ({big_s['instance_id']}, "
                  f"n={big_s['n']}, W={big_s['capacity']:,})")

    by_inst = defaultdict(dict)
    for r in rows:
        by_inst[r["instance_id"]][r["algo"]] = r
    both = [d for d in by_inst.values()
            if d.get("td", {}).get("status") == "ok" and d.get("bu", {}).get("status") == "ok"]
    agree = sum(1 for d in both if d["td"]["value"] == d["bu"]["value"])
    invalid = sum(1 for r in rows if r["status"] == "ok" and r["valid"] != "1")
    print(f"\nVerification: Top-down and Bottom-up returned the same optimal value on "
          f"{agree}/{len(both)} instances solved by both.")
    print(f"              Infeasible / inconsistent solutions: {invalid}")


# ----------------------------------------------------------------------------
# Graph helpers
# ----------------------------------------------------------------------------
def _plt():
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    plt.rcParams.update({"font.size": 10, "axes.grid": True, "grid.alpha": 0.3,
                         "axes.spines.top": False, "axes.spines.right": False,
                         "svg.fonttype": "path", "legend.frameon": False})
    return plt


def _save(fig, out_dir, name, note=None):
    import matplotlib.pyplot as plt
    if note:
        fig.text(0.01, -0.01, note, fontsize=8, color="#555", ha="left", va="top")
    fig.savefig(Path(out_dir) / name, format="svg", bbox_inches="tight")
    plt.close(fig)
    print(f"  saved {name}")


def _plain_log_axis(ax, ticks):
    from matplotlib.ticker import NullLocator, ScalarFormatter
    ax.set_xscale("log")
    ax.set_xticks(ticks)
    ax.xaxis.set_major_formatter(ScalarFormatter())
    ax.xaxis.set_minor_locator(NullLocator())
    for lab in ax.get_xticklabels():
        lab.set_rotation(45)


# ----------------------------------------------------------------------------
# Figures
# ----------------------------------------------------------------------------
def fig_time_vs_n(rows, out):
    plt = _plt()
    fig, ax = plt.subplots(figsize=(8.5, 5.4))
    sizes = sorted({r["n"] for r in rows})
    timeout = next((r["timeout_s"] for r in rows if r["timeout_s"]), None)
    for a in ALGOS:
        xs, ys, lo, hi, hollow, failed = [], [], [], [], [], []
        for n in sizes:
            allr = [r for r in rows if r["algo"] == a and r["n"] == n]
            ok = [r["time_mean_s"] for r in allr if r["status"] == "ok"]
            if ok:
                xs.append(n); ys.append(statistics.fmean(ok))
                lo.append(min(ok)); hi.append(max(ok)); hollow.append(len(ok) < len(allr))
            elif allr:
                failed.append(n)
        if xs:
            ax.plot(xs, ys, color=COLORS[a], ls=LINESTYLES[a], lw=1.6, zorder=2)
            ax.errorbar(xs, ys, yerr=[[y - l for y, l in zip(ys, lo)],
                                      [h - y for y, h in zip(ys, hi)]],
                        fmt="none", ecolor=COLORS[a], alpha=0.45, capsize=3, zorder=1)
            ax.scatter(xs, ys, s=48, marker=MARKERS[a], edgecolors=COLORS[a], zorder=3,
                       facecolors=["white" if h else COLORS[a] for h in hollow],
                       label=LABELS[a])
        if failed and timeout:
            ax.scatter(failed, [timeout] * len(failed), marker="x", s=60, color=COLORS[a],
                       zorder=3, label=f"{SHORT[a]}: no instance solved")
    if timeout:
        ax.axhline(timeout, color="#888", ls=":", lw=1)
        ax.text(sizes[-1], timeout * 1.08, f"time limit = {timeout:g} s", color="#666",
                fontsize=8, ha="right")
    ax.set_yscale("log")
    _plain_log_axis(ax, sizes)
    ax.set_xlabel("Number of items n (log scale)")
    ax.set_ylabel("Execution time in seconds (log scale)")
    ax.set_title("0/1 Knapsack DP: execution time vs number of items")
    ax.legend(loc="lower right", fontsize=8)
    _save(fig, out, "fig1_time_vs_n.svg",
          "Points = mean over the instances solved at that n; bars = min-max; hollow marker = some "
          "instances at that n were not solved (see fig. 2); x = no instance solved.")


def fig_solved(rows, out):
    plt = _plt()
    sizes = sorted({r["n"] for r in rows})
    cats = [("ok", "Solved", "#009E73", None),
            ("timeout", "Timeout", "#E69F00", None),
            ("memory_limit", "Memory limit", "#CC79A7", None),
            ("not_run", "Not run (smaller instances already failed)", "#DDDDDD", "//"),
            ("error", "Other error", "#000000", None)]
    fig, axes = plt.subplots(2, 1, figsize=(9, 6.6), sharex=True)
    for ax, a in zip(axes, ALGOS):
        bottom = [0.0] * len(sizes)
        for key, lab, col, hatch in cats:
            vals = []
            for n in sizes:
                allr = [r for r in rows if r["algo"] == a and r["n"] == n]
                vals.append(100.0 * sum(1 for r in allr if r["status"] == key) / len(allr)
                            if allr else 0.0)
            if any(vals):
                ax.bar(range(len(sizes)), vals, bottom=bottom, color=col, hatch=hatch,
                       edgecolor="white", label=lab)
                bottom = [b + v for b, v in zip(bottom, vals)]
        ax.set_ylim(0, 100)
        ax.set_ylabel("% of instances")
        ax.set_title(LABELS[a], fontsize=10, loc="left")
        ax.legend(fontsize=7, loc="center left", bbox_to_anchor=(1.01, 0.5))
        ax.grid(axis="x", visible=False)
    axes[1].set_xticks(range(len(sizes)))
    axes[1].set_xticklabels([f"{n:,}" for n in sizes], rotation=45)
    axes[1].set_xlabel("Number of items n")
    fig.suptitle("Share of benchmark instances solved within the limits", y=0.995)
    fig.tight_layout()
    _save(fig, out, "fig2_solved_instances.svg")


def fig_time_vs_capacity(rows, out):
    plt = _plt()
    from matplotlib.colors import LogNorm
    ok = [r for r in rows if r["status"] == "ok" and r["time_mean_s"]]
    if not ok:
        return
    norm = LogNorm(vmin=min(r["n"] for r in ok), vmax=max(r["n"] for r in ok))
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.9), sharey=True)
    sc = None
    for ax, a in zip(axes, ALGOS):
        pts = [r for r in ok if r["algo"] == a]
        if pts:
            sc = ax.scatter([r["capacity"] for r in pts], [r["time_mean_s"] for r in pts],
                            c=[r["n"] for r in pts], cmap="viridis", norm=norm, s=24,
                            marker=MARKERS[a], alpha=0.85, edgecolors="none")
        ax.set_xscale("log"); ax.set_yscale("log")
        ax.set_xlabel("Knapsack capacity W (log scale)")
        ax.set_title(LABELS[a], fontsize=10)
    axes[0].set_ylabel("Execution time in seconds (log scale)")
    if sc is not None:
        fig.colorbar(sc, ax=axes, pad=0.02).set_label("Number of items n")
    fig.suptitle("Effect of the capacity W on the execution time (each point = one instance)")
    _save(fig, out, "fig3_time_vs_capacity.svg",
          "For a fixed n (same colour) the time grows with W; theory predicts O(n*W) for both approaches.")


def _loglog_fit(xs, ys):
    import numpy as np
    if len(xs) < 3 or len(set(xs)) < 2:
        return None
    b, a = np.polyfit(np.log10(xs), np.log10(ys), 1)
    return a, b


def _scatter_vs_nW(rows, out, ykey, ylabel, title, name, note, theory_bu=False, min_y=0.0):
    plt = _plt()
    import numpy as np
    fig, ax = plt.subplots(figsize=(8.5, 5.4))
    allx = []
    for a in ALGOS:
        pts = [r for r in rows if r["algo"] == a and r["status"] == "ok"
               and r[ykey] is not None and r[ykey] > min_y and r["nW"] > 0]
        if not pts:
            continue
        xs = [r["nW"] for r in pts]; ys = [r[ykey] for r in pts]
        allx += xs
        ax.scatter(xs, ys, s=22, marker=MARKERS[a], color=COLORS[a], alpha=0.6,
                   edgecolors="none", label=LABELS[a])
        fit = _loglog_fit(xs, ys)
        if fit:
            a0, b = fit
            gx = np.array([min(xs), max(xs)])
            ax.plot(gx, 10 ** (a0 + b * np.log10(gx)), color=COLORS[a], lw=1.6,
                    ls=LINESTYLES[a], label=f"{SHORT[a]} fit: ~ (n*W)^{b:.2f}")
    if theory_bu and allx:
        gx = np.array([min(allx), max(allx)])
        ax.plot(gx, 8 * gx / 1e6, color="#444", ls=":", lw=1.4,
                label="Theory, bottom-up table: 8 bytes x n*W")
    elif allx:
        bu = [r for r in rows if r["algo"] == "bu" and r["status"] == "ok" and r[ykey]]
        if bu:
            c = statistics.median(r[ykey] / r["nW"] for r in bu)
            gx = np.array([min(allx), max(allx)])
            ax.plot(gx, c * gx, color="#444", ls=":", lw=1.4, label="Reference O(n*W): slope 1")
    ax.set_xscale("log"); ax.set_yscale("log")
    ax.set_xlabel("Problem size n * W (log scale)")
    ax.set_ylabel(ylabel)
    ax.set_title(title)
    ax.legend(fontsize=8, loc="upper left")
    _save(fig, out, name, note)


def fig_ratio(rows, out):
    plt = _plt()
    by = defaultdict(dict)
    for r in rows:
        if r["status"] == "ok":
            by[r["instance_id"]][r["algo"]] = r
    pairs = [(d["td"]["n"], d["td"]["time_mean_s"] / d["bu"]["time_mean_s"])
             for d in by.values() if "td" in d and "bu" in d and d["bu"]["time_mean_s"] > 0
             and d["td"]["time_mean_s"] > 0]
    if not pairs:
        return
    fig, ax = plt.subplots(figsize=(8.5, 5.2))
    ax.scatter([p[0] for p in pairs], [p[1] for p in pairs], s=22, color="#555",
               alpha=0.5, edgecolors="none", label="one instance")
    sizes = sorted({p[0] for p in pairs})
    med = [statistics.median(p[1] for p in pairs if p[0] == n) for n in sizes]
    ax.plot(sizes, med, color="#0072B2", marker="o", lw=1.8, label="median per n")
    ax.axhline(1, color="#D55E00", ls="--", lw=1.2)
    ax.text(sizes[-1], 1.05, "equal speed", color="#D55E00", fontsize=8, ha="right", va="bottom")
    ax.set_yscale("log")
    _plain_log_axis(ax, sizes)
    ax.set_xlabel("Number of items n (log scale)")
    ax.set_ylabel("time(Top-down) / time(Bottom-up)   (log scale)")
    ax.set_title("Which implementation is faster? (instances solved by both)")
    ax.legend(loc="best", fontsize=8)
    _save(fig, out, "fig6_topdown_vs_bottomup.svg",
          "Above the dashed line the top-down version is slower; below it, it is faster.")


def fig_families(rows, out):
    plt = _plt()
    by = defaultdict(dict)
    for r in rows:
        if r["status"] == "ok":
            by[r["instance_id"]][r["algo"]] = r
    paired = [d for d in by.values() if "td" in d and "bu" in d]
    if not paired:
        return
    fams = list(dict.fromkeys(r["family"] for r in rows))
    fams = [f for f in fams if any(d["td"]["family"] == f for d in paired)]
    fig, axes = plt.subplots(1, 2, figsize=(12, 5.2))
    width = 0.38
    for k, a in enumerate(ALGOS):
        vals = []
        for f in fams:
            ds = [d[a] for d in paired if d[a]["family"] == f]
            vals.append(1e9 * sum(r["time_mean_s"] for r in ds) / sum(r["nW"] for r in ds))
        axes[0].bar([i + (k - 0.5) * width for i in range(len(fams))], vals, width,
                    color=COLORS[a], label=LABELS[a])
    axes[0].set_yscale("log")
    axes[0].set_ylabel("Time per unit of n*W, in nanoseconds (log scale)")
    axes[0].set_title("(a) Cost per table cell")
    axes[0].set_ylim(top=axes[0].get_ylim()[1] * 40)
    axes[0].legend(fontsize=7, loc="upper left")
    fr = []
    for f in fams:
        ds = [d["td"] for d in paired if d["td"]["family"] == f]
        fr.append(100.0 * sum(r["states"] for r in ds) / sum(r["nW"] for r in ds))
    axes[1].bar(range(len(fams)), fr, color=COLORS["td"])
    axes[1].axhline(100, color=COLORS["bu"], ls="--", lw=1.2, label="Bottom-up: 100% of the table")
    axes[1].set_ylabel("% of the n*W states computed by top-down")
    axes[1].set_title("(b) Share of the state space explored by memoization")
    axes[1].legend(fontsize=8)
    for ax in axes:
        ax.set_xticks(range(len(fams)))
        ax.set_xticklabels(fams, rotation=35, ha="right")
        ax.set_xlabel("Instance family")
        ax.grid(axis="x", visible=False)
    fig.suptitle("Behaviour per instance family (instances solved by both algorithms)")
    fig.tight_layout()
    _save(fig, out, "fig7_families.svg")


def make_plots(rows, out_dir):
    print("\nDrawing SVG graphs...")
    fig_time_vs_n(rows, out_dir)
    fig_solved(rows, out_dir)
    fig_time_vs_capacity(rows, out_dir)
    _scatter_vs_nW(rows, out_dir, "time_mean_s", "Execution time in seconds (log scale)",
                   "Measured time vs problem size n*W", "fig4_time_vs_nW.svg",
                   "Each point = one instance. Slope 1 on this log-log plot = time linear in n*W "
                   "(theory: O(n*W)); the fitted exponent is shown in the legend.")
    _scatter_vs_nW(rows, out_dir, "mem_mb", "Peak extra memory in MB (log scale)",
                   "Measured memory vs problem size n*W", "fig5_memory_vs_nW.svg",
                   "Peak heap memory allocated by the algorithm during the run. "
                   "Values below 0.05 MB are omitted (too small to read on a log scale).",
                   theory_bu=True, min_y=0.05)
    fig_ratio(rows, out_dir)
    fig_families(rows, out_dir)
    print(f"\nDone. Graphs are in: {Path(out_dir).resolve()}")


def main():
    ap = argparse.ArgumentParser(description="Draw SVG graphs from results.csv")
    ap.add_argument("--out", default="results", help="folder containing results.csv")
    args = ap.parse_args()
    out = Path(args.out)
    rows = load_rows(out / "results.csv")
    print_summary(rows, out)
    make_plots(rows, out)


if __name__ == "__main__":
    main()
