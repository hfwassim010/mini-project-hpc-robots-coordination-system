issat SOUSSE INSTITUT SUPERIEUR DES SCIENCES APPLIQUÉES ET DE TECHNOLOGIE DE SOUSSE



Code: FR-AI-09 Révision: 00 Date: 28/09/2026

INSTITUT SUPÉRIEUR DES SCIENCES APPLIQUÉES ET DE TECHNOLOGIE DE SOUSSE UNIVERSITÉ DE SOUSSE – TUNISIE

Département Génie Informatique 3ième Année LISI AU. 2026/2027

# Mini Projet HPC :

## Simulation de coordination de robots et traitements d'images

### 1. Contexte

Dans un entrepôt automatisé, plusieurs robots mobiles transportent des pièces entre des postes de travail. Chaque robot doit atteindre sa cible sans collision. Une fois arrivé, il capture une image de l'objet à manipuler et la compresse avec l'algorithme RLE (Run-Length Encoding) avant de la transmettre. Le projet consiste à simuler cette coordination et ce traitement d'image, puis à les paralléliser et à analyser les performances obtenues.

### 2. Objectifs

* Appliquer le parallélisme à mémoire partagée (OpenMP) et à mémoire distribuée (MPI).
* Concevoir un algorithme de coordination sans collision, correct et déterministe.
* Paralléliser un algorithme de compression dont la sortie est de taille variable.
* Mesurer et interpréter rigoureusement les performances (temps, speedup, efficacité, scalabilité).

---

### 3. Choix technologiques (obligatoire)

| Composant | Séquentiel | OpenMP | MPI |
| :--- | :--- | :--- | :--- |
| Simulation des robots | obligatoire | obligatoire | bonus (robot-chef) |
| Compression/décompression RLE | obligatoire | obligatoire | Obligatoire |

Le bonus MPI sur la simulation des robots est valorisé dans la grille d'évaluation, mais n'est pas requis pour obtenir la note maximale du tronc commun.

### 4. Partie 1 - Simulation des robots

#### 4.1 Modèle

* L'entrepôt est une grille $N \times N$. Chaque cellule est libre, occupée par un obstacle fixe, ou occupée par un robot.
* Les obstacles sont lus dans le fichier de configuration ou générés aléatoirement avec une graine fixe (pour la reproductibilité).
* Chaque robot possède un identifiant unique, une position, une cible distincte et un état (EN_ROUTE, ARRIVE, BLOQUE).
* Un robot se déplace d'au plus une case par itération, dans les 4 directions (haut, bas, gauche, droite) ou reste sur place.
* Au plus un robot par cellule à tout instant.

#### 4.2 Cycle d'une itération (deux phases)

**Phase de proposition (parallélisable).** Chaque robot lit la grille (en lecture seule) et propose une nouvelle position: direction vers la cible, puis alternative parmi les voisins libres si la case visée est un obstacle, est hors grille ou est occupée.

**Phase de validation (coordination).** Le coordinateur (serveur central ou robot-chef) examine toutes les propositions et applique les règles suivantes :

1. Conflit de destination : si plusieurs robots visent la même case, seul le robot de plus petit identifiant avance; les autres restent sur place. Cette règle s'applique à un nombre quelconque de robots, pas seulement aux paires.
2. Échange interdit : deux robots ne peuvent pas échanger leurs positions dans la même itération; le robot de plus grand identifiant reste sur place.
3. Case occupée : un robot ne peut entrer dans une case occupée par un robot qui ne la quitte pas dans la même itération. La validation doit être répétée jusqu'à stabilité, car l'annulation d'un mouvement peut en invalider un autre.
4. La grille n'est mise à jour qu'une fois toutes les positions validées (mise à jour synchronisée).

#### 4.3 Terminaison et blocages

La simulation s'arrête lorsque tous les robots sont arrivés ou lorsque NB_ITERATIONS est atteint. Un robot immobile pendant plus de K itérations consécutives (K paramétrable) passe à l'état BLOQUE. Le rapport indiquera le nombre de robots arrivés et bloqués à la fin de chaque exécution.

#### 4.4 Parallélisation

* **Granularité:** on ne crée pas un thread ou un processus par robot. Les robots sont répartis par groupes entre T threads (ou P processus), afin de pouvoir étudier la scalabilité.
* **OpenMP:** la phase de proposition est parallélisée avec `#pragma omp parallel for` (la grille est lue seulement). La phase de validation et la mise à jour de la grille sont soit séquentielles, soit parallélisées avec une synchronisation justifiée. Le choix et son impact sur les performances doivent être discutés.
* **MPI (bonus):** les propositions sont collectées par le robot-chef (`MPI_Gather`) et les positions validées diffusées (`MPI_Bcast`). Le robot-chef peut être fixe ou désigné dynamiquement.
* **Affichage:** l'affichage de la grille est réservé aux petits cas de démonstration. Il est désactivé (option `--quiet`) pour toute mesure de performance.

---

#### Pipeline d'une itération de l'algorithme (parallélisation MPI)

**1 Phase de calcul locale (Parallèle pur)** Chaque processus parcourt sa liste locale de 250 robots et calcule leurs propositions de déplacement (en lisant la grille globale qu'il possède en mémoire).

* Processus 0 : 250 robots -> Propositions locales $(r_{1}\rightarrow\uparrow)$, $(r_{2}\rightarrow\rightarrow)$, ..., $(r_{250}\rightarrow\downarrow)$
* Processus 1 : 250 robots -> Propositions locales $(r_{1}\rightarrow\uparrow)$, $(r_{2}\rightarrow\rightarrow)$, ..., $(r_{250}\rightarrow\downarrow)$
* Processus P-1 : 250 robots -> Propositions locales $(r_{1}\rightarrow\uparrow)$, $(r_{2}\rightarrow\rightarrow)$, ..., $(r_{250}\rightarrow\downarrow)$

**2 Collecte (Communication)** Le processus maître (robot-chef) rassemble toutes les propositions des différents processus à l'aide d'une opération collective (comme `MPI_Gather` ou `MPI_Gatherv`). Processus 0 (Processus maître / robot-chef), Processus 1, Processus P-1 -> `MPI_Gather` / `MPI_Gatherv` -> Toutes les propositions de mouvement

**3 Validation centralisée** Le robot-chef applique les règles de validation sur l'ensemble des propositions pour résoudre les conflits (collisions, échanges interdits, etc.). Processus maître (robot-chef) :

* ✔ Détection des collisions
* ✔ Interdiction des échanges
* ✔ Application des règles -> Positions validées et grille finale

**4 Diffusion (Communication)** Le robot-chef diffuse les positions validées et l'état final de la grille à tous les processus (`MPI_Bcast`), afin que chaque processus mette à jour sa vision de l'entrepôt pour l'itération suivante. Processus maître (robot-chef) -> `MPI_Bcast` (Positions validées et état final de la grille) -> Processus 1, Processus 2, ..., Processus P-1 Itération suivante (chaque processus met à jour sa vision de l'entrepôt et recommence)

Légende :

* Robot (Processus 0, Processus 1, Processus P-1)
* Obstacle
* Case vide

#### 4.5 Tailles de problème

Les tests de correction utilisent de petites instances (par exemple $N=20$, 5 robots). Les mesures de performance doivent utiliser des instances suffisamment grandes pour qu'un gain soit observable, par exemple $N \ge 1000$ et au moins 1000 robots. Si le speedup reste inférieur à 1 sur de petites instances, le rapport doit l'expliquer (coût de création des threads, de communication, etc.).

### 5. Partie 2 - Compression et décompression RLE

#### 5.1 Images

Les images sont au format PGM (niveaux de gris, texte P2 ou binaire P5), divisible/lisible sans bibliothèque externe. Un générateur fourni dans `utils.c` produit des images de taille paramétrable (par exemple $4096 \times 4096$) avec des zones uniformes de longueurs variables, afin d'obtenir des taux de compression différents. L'énoncé n'impose pas de décoder des fichiers PNG.

---

#### Algorithme RLE

1. Transformation de l'image niveau de gris en noir et blanc (Algorithme de seuillage)
2. Numérisation de l'image :

```
N | N | B | N
B | B | N | N
N | B | B | B
N | N | N | N
B | B | B | n
```

3. Compression ligne par ligne :

```
0 | 2 | 1 | 1 | -1
2 | 2 | -1 |   |
0 | 1 | 3 | -1 |
0 | 4 | -1 |   |
3 | 1 | -1 |   |
```

4. Réassemblage dans un vecteur de séquences (image compressée) :

```
0 | 2 | 1 | 1 | -1 | 2 | 2 | -1 | 0 | 1 | 3 | -1 | 0 | 4 | -1 | 3 | 1 | -1 | -1
```

#### 5.2 Algorithme

La compression remplace chaque suite de pixels identiques par un couple (valeur, nombre de répétitions). Le nombre de répétitions est codé sur un octet (maximum 255) : une suite plus longue est découpée en plusieurs couples. L'image est traitée ligne par ligne en un flux d'octets, ou comme un seul flux linéaire, au choix du binôme (le choix est justifié dans le rapport). La décompression doit restituer exactement l'image d'origine. Chaque version est validée par comparaison avec l'original (octet par octet) et avec la version séquentielle.

#### 5.3 Parallélisation (points d'attention)

* L'image est découpée en blocs traités indépendamment. Que se passe-t-il lorsqu'une séquence de pixels identiques est coupée à la frontière entre deux blocs ? Les étudiants doivent traiter ce cas: soit fusionner les couples à la frontière, soit accepter une sortie légèrement moins compacte en le justifiant et en mesurant la perte.
* La taille de sortie de chaque bloc n'est connue qu'après compression. Il faut donc calculer les positions d'écriture dans le tampon final (somme préfixe) ou concaténer les résultats par bloc.
* **OpenMP:** compression par blocs (`#pragma omp parallel for`), avec étude de l'effet de la taille de bloc et de la clause `schedule`.
* **MPI:** distribution des blocs (`MPI_Scatter`/`MPI_Scatterv`), compression locale, rassemblement des résultats de taille variable (`MPI_Gatherv`).

---

La décompression parallèle exige de connaître la taille décompressée de chaque bloc : les étudiants doivent concevoir le format de sortie (par exemple un en-tête contenant les tailles des blocs).

### 6. Intégration des deux parties

Lorsqu'un robot atteint sa cible, il capture une image (générée avec une graine dépendant de son identifiant) et la compresse. Les robots arrivent à des itérations différentes et les images ont des coûts de compression différents: la charge de travail est donc irrégulière. Le rapport comparera au moins deux stratégies d'ordonnancement (par exemple `schedule(static)` et `schedule(dynamic)`) sur cette phase.

### 7. Mesures de performance attendues

* **Protocole:** au moins 5 exécutions par configuration, temps moyen et écart-type, avec `omp_get_wtime()` ou `MPI_Wtime()`.
* **Nombre de threads/processus testés:** 1, 2, 4, 8 (et plus si la machine le permet).
* **Indicateurs:** temps d'exécution, speedup $S = T_{seq} / T_{par}$, efficacité $E = S / p$.
* **Graphiques:** temps et speedup en fonction du nombre de threads/processus, et en fonction de la taille du problème.
* **Analyse:** parties séquentielles incompressibles (loi d'Amdahl), surcoût de synchronisation et de communication, équilibrage de charge, comparaison OpenMP/MPI sur le RLE.
* Le matériel utilisé (processeur, nombre de cœurs, RAM) et les options de compilation (`-O2`, etc.) sont indiqués dans le rapport.

### 8. Fichiers de configuration

Contenu de `data/config.txt` (le mode est déterminé par l'exécutable lancé, il n'est donc plus dans le fichier):

* `N=20`
* `NB_ROBOTS=5`
* `NB_ITERATIONS=50`
* `NB_OBSTACLES=15`
* `SEUIL_BLOCAGE=5`
* `GRAINE=42`
* `AFFICHAGE=1`

Un second jeu de paramètres (`config_perf.txt`) définit les grandes instances pour les benchmarks.

---

### 9. Travail demandé et planning

| Travail |
| :--- |
| Modèle de la grille et des robots, simulation séquentielle avec règles de validation, affichage, tests de correction. |
| Parallélisation OpenMP de la simulation, mesures de performance (bonus : version MPI avec robot-chef). |
| RLE séquentiel, puis versions OpenMP et MPI, validation de la décompression, intégration avec la simulation. |
| Campagne de mesures, rédaction du rapport, finalisation du code et du README. |

Le travail s'effectue en binôme.

### 10. Livrables

* **Code source** versions séquentielle, OpenMP et MPI, organisé selon l'arborescence fournie (`include/`, `src/`, `data/`), avec un `Makefile` (cibles `seq`, `openmp`, `mpi`, `clean`).
* **README.md** dépendances, compilation, exemples d'exécution (`./main_openmp 8`, `mpirun -np 4 ./main_mpi`), description des paramètres.
* **Rapport PDF de 5 pages maximum:** architecture, choix de conception, résultats chiffrés, graphiques, analyse critique, conclusion.

**Pénalités:** code qui ne compile pas (-4), résultats parallèles différents du séquentiel sans explication (-3), mesures faites avec l'affichage activé (-1), plagiat (note nulle).