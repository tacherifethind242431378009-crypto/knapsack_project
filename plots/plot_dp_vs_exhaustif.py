

import os
import pandas as pd
import matplotlib.pyplot as plt

CSV_DP = "results_dp_.csv"
CSV_DFS = "results_dfs.csv"
CSV_BFS = "results_bfs.csv"
DOSSIER = os.path.dirname(os.path.abspath(CSV_DP))

dp = pd.read_csv(CSV_DP)                 # separateur , pour ce fichier
dfs = pd.read_csv(CSV_DFS, sep=";")
bfs = pd.read_csv(CSV_BFS, sep=";")

# ----- 1) Une ligne par instance : top-down (td) et bottom-up (bu) cote a cote -----
td = dp[dp["algo"] == "td"].set_index("instance_id")[["status", "value", "time_mean_s", "states"]].add_suffix("_td")
bu = dp[dp["algo"] == "bu"].set_index("instance_id")[["status", "value", "time_mean_s", "states"]].add_suffix("_bu")

tout = dfs.merge(bfs[["instance_id", "status_bfs", "value_bfs", "time_bfs_us", "queue_bfs"]], on="instance_id")
tout = tout.join(td, on="instance_id").join(bu, on="instance_id")

# ----- 2) Instances "possibles" : resolues (OK) par les 5 algorithmes -----
# greedy_trap est EXCLUE : c'est la seule famille que l'exhaustif termine pour les grands n
# (arbre tres petit), elle ne represente pas le cas general.
commun = tout[(tout["family"] != "greedy_trap") &
              (tout["status_rec"] == "OK") & (tout["status_iter"] == "OK") &
              (tout["status_bfs"] == "OK") &
              (tout["status_td"] == "ok") & (tout["status_bu"] == "ok")].copy()
print("Instances comparees (resolues par les 5 algorithmes, sans greedy_trap) :", len(commun))
print("Instances par n :", commun.groupby("n").size().to_dict())

# Verification : meme valeur optimale partout ?
memes = (commun["value_rec"] == commun["value_iter"]) & (commun["value_rec"] == commun["value_bfs"]) \
        & (commun["value_rec"] == commun["value_td"]) & (commun["value_rec"] == commun["value_bu"])
print("Instances ou les 5 algorithmes donnent la meme valeur :", int(memes.sum()), "/", len(commun))

# ----- 3) Temps (microsecondes) et memoire (nombre d'elements) -----
commun["t_dfs_rec"] = commun["time_rec_us"]
commun["t_dfs_iter"] = commun["time_iter_us"]
commun["t_bfs"] = commun["time_bfs_us"]
commun["t_td"] = commun["time_mean_s_td"] * 1e6      # secondes -> microsecondes
commun["t_bu"] = commun["time_mean_s_bu"] * 1e6

# Memoire = nombre d'elements gardes en memoire (meme unite pour tous) :
#   DFS recursif : profondeur max ; DFS iteratif : taille max de la pile ; BFS : taille max de la file
#   DP top-down : etats memorises ; DP bottom-up : cases du tableau
commun["m_dfs_rec"] = commun["depth_rec"]
commun["m_dfs_iter"] = commun["stack_iter"]
commun["m_bfs"] = commun["queue_bfs"]
commun["m_td"] = commun["states_td"]
commun["m_bu"] = commun["states_bu"]

moyennes = commun.groupby("n")[["t_dfs_rec", "t_dfs_iter", "t_bfs", "t_td", "t_bu",
                                "m_dfs_rec", "m_dfs_iter", "m_bfs", "m_td", "m_bu"]].mean()
nb = commun.groupby("n").size()
tableau = moyennes.round(1)
tableau.insert(0, "nb_instances", nb)
tableau.to_csv(os.path.join(DOSSIER, "tableau_dp_vs_exhaustif.csv"), sep=";")
print(tableau.to_string())

# ----- 4) Figure : temps et memoire -----
# (colonne, nom + complexite theorique, couleur, marqueur, style)
temps = [("t_dfs_rec", "DFS recursif - O(2^n)", "#1f77b4", "o", "-"),
         ("t_dfs_iter", "DFS iteratif - O(2^n)", "#ff7f0e", "D", "--"),
         ("t_bfs", "BFS - O(2^n)", "#2ca02c", "s", "-"),
         ("t_td", "DP top-down - O(n.W)", "#d62728", "^", "-"),
         ("t_bu", "DP bottom-up - O(n.W)", "#9467bd", "v", "--")]
memoire = [("m_dfs_rec", "DFS recursif (profondeur) - O(n)", "#1f77b4", "o", "-"),
           ("m_dfs_iter", "DFS iteratif (pile) - O(n)", "#ff7f0e", "D", "--"),
           ("m_bfs", "BFS (file) - O(2^n)", "#2ca02c", "s", "-"),
           ("m_td", "DP top-down (etats memorises) - O(n.W)", "#d62728", "^", "-"),
           ("m_bu", "DP bottom-up (tableau) - O(n.W)", "#9467bd", "v", "--")]

fig, (g1, g2) = plt.subplots(1, 2, figsize=(15, 5.5))
positions = list(range(len(moyennes)))
etiquettes = ["n = %d\n(%d inst.)" % (n, nb[n]) for n in moyennes.index]
for ax, courbes, titre, ylabel in ((g1, temps, "Temps d'execution", "Temps moyen (us, echelle log)"),
                                   (g2, memoire, "Memoire", "Nombre d'elements en memoire (echelle log)")):
    for colonne, nom, couleur, marqueur, style in courbes:
        ax.plot(positions, moyennes[colonne], marker=marqueur, linestyle=style, color=couleur, label=nom)
    ax.set_yscale("log")
    ax.set_xticks(positions)
    ax.set_xticklabels(etiquettes)
    ax.set_xlabel("Nombre d'objets n")
    ax.set_ylabel(ylabel)
    ax.set_title(titre)
    ax.grid(True, which="both", alpha=0.3)
    ax.legend(fontsize=8)

fig.suptitle("Programmation dynamique vs recherche exhaustive (%d instances resolues par les 5 algorithmes, sans greedy_trap)"
             % len(commun), fontsize=12)
plt.tight_layout()
plt.savefig(os.path.join(DOSSIER, "dp1_temps_memoire.png"), dpi=150)
plt.close()
print("\nTermine : dp1_temps_memoire.png + tableau_dp_vs_exhaustif.csv crees.")
