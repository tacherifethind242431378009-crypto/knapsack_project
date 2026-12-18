# ============================================================
#  BFS vs DFS recursif vs DFS iteratif : meme valeur optimale ?
#  (pandas + matplotlib)
#
#  Utilisation :  python plot_comparaison_solutions.py
#  Fichiers lus (separateur ;) : results_dfs.csv et results_bfs.csv
#  Fichiers crees (dans le dossier de results_dfs.csv) :
#     sol1_valeur_et_solution.png   2 graphes : % de valeurs differentes / % de solutions differentes
#     tableau_valeur_solution.csv   les pourcentages par famille et par paire
# ============================================================

import os
import pandas as pd
import matplotlib.pyplot as plt

CSV_DFS = "results_dfs.csv"
CSV_BFS = "results_bfs.csv"
DOSSIER = os.path.dirname(os.path.abspath(CSV_DFS))

dfs = pd.read_csv(CSV_DFS, sep=";")
bfs = pd.read_csv(CSV_BFS, sep=";")

# ----- 1) Instances resolues (OK) par les TROIS algorithmes -----
fusion = dfs.merge(bfs[["instance_id", "status_bfs", "value_bfs", "items_bfs"]], on="instance_id")
commun = fusion[(fusion["status_rec"] == "OK") &
                (fusion["status_iter"] == "OK") &
                (fusion["status_bfs"] == "OK")].copy()
print("Instances comparees (resolues par les 3 algorithmes) :", len(commun))

# ----- 2) Ensemble d'objets : on trie les indices pour ignorer l'ordre -----
def ensemble(texte):
    return " ".join(sorted(str(texte).split(), key=int))

commun["s_rec"] = commun["items_rec"].map(ensemble)
commun["s_iter"] = commun["items_iter"].map(ensemble)
commun["s_bfs"] = commun["items_bfs"].map(ensemble)

# ----- 3) Les trois paires comparees -----
paires = [("BFS vs DFS recursif", "value_bfs", "value_rec", "s_bfs", "s_rec"),
          ("BFS vs DFS iteratif", "value_bfs", "value_iter", "s_bfs", "s_iter"),
          ("DFS recursif vs DFS iteratif", "value_rec", "value_iter", "s_rec", "s_iter")]
noms = [p[0] for p in paires]
for nom, va, vb, sa, sb in paires:
    commun["val " + nom] = commun[va] != commun[vb]     # valeur optimale differente ?
    commun["sol " + nom] = commun[sa] != commun[sb]     # ensemble d'objets different ?

# ----- 4) Pourcentages -----
pct_valeur_total = [100 * commun["val " + nom].mean() for nom in noms]
pct_solution_famille = pd.DataFrame({nom: 100 * commun.groupby("family")["sol " + nom].mean()
                                     for nom in noms})
nb_par_famille = commun.groupby("family").size()

for nom, p in zip(noms, pct_valeur_total):
    print("Valeur optimale differente, %-30s : %.1f %%" % (nom, p))

tableau = pct_solution_famille.round(1).add_prefix("% solutions differentes - ")
tableau.insert(0, "nb_instances", nb_par_famille)
for nom in noms:
    tableau["% valeurs differentes - " + nom] = round(100 * commun.groupby("family")["val " + nom].mean(), 1)
tableau.to_csv(os.path.join(DOSSIER, "tableau_valeur_solution.csv"), sep=";")
print(tableau.to_string())

# ----- 5) Figure : 2 graphes -----
couleurs = ["#1f77b4", "#ff7f0e", "#2ca02c"]
fig, (g1, g2) = plt.subplots(1, 2, figsize=(15, 5.5), gridspec_kw={"width_ratios": [1, 2.3]})

# Graphe 1 : valeur optimale differente (toujours 0 %)
barres = g1.bar(range(3), pct_valeur_total, color=couleurs)
for b, p in zip(barres, pct_valeur_total):
    g1.text(b.get_x() + b.get_width() / 2, p + 2, "%.1f %%" % p, ha="center", fontweight="bold")
g1.set_xticks(range(3))
g1.set_xticklabels([n.replace(" vs ", "\nvs\n") for n in noms], fontsize=9)
g1.set_ylim(0, 100)
g1.set_ylabel("% d'instances")
g1.set_title("Valeur optimale differente\n(%d instances resolues par les 3 algorithmes)" % len(commun), fontsize=10)

# Graphe 2 : ensemble d'objets different, par famille
familles = list(pct_solution_famille.index)
largeur = 0.27
for k, nom in enumerate(noms):
    positions = [i + (k - 1) * largeur for i in range(len(familles))]
    g2.bar(positions, pct_solution_famille[nom], width=largeur, color=couleurs[k], label=nom)
g2.set_xticks(range(len(familles)))
g2.set_xticklabels(["%s\n(%d inst.)" % (f, nb_par_famille[f]) for f in familles], rotation=40, ha="right", fontsize=8)
g2.set_ylim(0, 105)
g2.set_ylabel("% d'instances")
g2.set_title("Ensemble d'objets different (meme valeur optimale), par famille", fontsize=10)
g2.legend()
g2.grid(axis="y", alpha=0.3)

fig.suptitle("BFS, DFS recursif et DFS iteratif : valeur optimale et solution obtenue", fontsize=13)
plt.tight_layout()
plt.savefig(os.path.join(DOSSIER, "sol1_valeur_et_solution.png"), dpi=150)
plt.close()
print("\nTermine : sol1_valeur_et_solution.png + tableau_valeur_solution.csv crees.")
