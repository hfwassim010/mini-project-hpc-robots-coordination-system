# Mini-projet HPC en C — Robots et compression RLE

Projet realise pour le mini-projet HPC (ISSAT Sousse, 3e annee LISI,
2026/2027). Le programme est ecrit en **C11**, sans C++ et sans bibliotheque
externe. Chaque ligne du code source est accompagnee d'un commentaire en
francais.

Le projet contient deux parties :

1. simulation de robots sur une grille `N x N`, avec obstacles et collisions ;
2. compression et decompression RLE d'images PGM, apres seuillage noir/blanc.

Chaque partie existe en version sequentielle, OpenMP et MPI (le RLE MPI est
obligatoire ; la simulation MPI des robots est un bonus facultatif).

## 1. Arborescence

```text
hpc_robot_methods/
├── Makefile                 # cibles seq, openmp, mpi, clean
├── README.md
├── include/
│   └── common.h             # structures et prototypes communs
├── src/
│   ├── main_seq.c           # programme sequentiel
│   ├── main_openmp.c        # programme OpenMP
│   ├── main_mpi.c           # programme MPI (RLE distribue)
│   ├── robots.c             # grille, robots et validation des collisions
│   └── rle_utils.c          # configuration, PGM, seuillage, RLE, mesures, MPI
└── data/
    ├── config.txt           # petit cas de demonstration
    ├── config_perf.txt      # grandes instances pour les mesures
    ├── sample_p2.pgm        # exemple PGM ASCII 8x8
    └── sample_p5.pgm        # exemple PGM binaire 8x8
```

## 2. Dependances

- un compilateur C11 (`cc`, Apple clang ou GCC) ;
- `make` ;
- OpenMP : `libomp` avec Homebrew sur macOS, ou `-fopenmp` avec GCC sous Linux ;
- MPI : Open MPI (`mpicc`, `mpirun`).

Installation macOS (Apple Silicon) :

```bash
brew install libomp open-mpi
```

## 3. Compilation

Le Makefile detecte automatiquement les prefixes Homebrew de `libomp` et
`open-mpi`.

```bash
make seq        # produit ./main_seq
make openmp     # produit ./main_openmp
make mpi        # produit ./main_mpi
make clean      # supprime seulement les trois executables
```

`make all` compile les trois versions. Les variables `CC`, `MPICC`, `CFLAGS`,
`OMPFLAGS`, `OMPLIBS` et `LDFLAGS` peuvent etre surchargees :

```bash
make openmp CC=clang
make mpi MPICC=/opt/homebrew/opt/open-mpi/bin/mpicc
```

Compilation manuelle equivalente sous macOS :

```bash
cc -std=c11 -O2 -Wall -Wextra -Iinclude \
   src/main_seq.c src/robots.c src/rle_utils.c -o main_seq

cc -std=c11 -O2 -Wall -Wextra -Xpreprocessor -fopenmp \
   -I"$(brew --prefix libomp)/include" -Iinclude \
   src/main_openmp.c src/robots.c src/rle_utils.c -o main_openmp \
   -L"$(brew --prefix libomp)/lib" -lomp

mpicc -std=c11 -O2 -Wall -Wextra -DUSE_MPI -Iinclude \
   src/main_mpi.c src/robots.c src/rle_utils.c -o main_mpi
```

Sous Linux, remplacer les options OpenMP macOS par `-fopenmp`.

## 4. Execution

Toujours depuis la racine du projet :

```bash
./main_seq data/config.txt
./main_openmp 4 data/config.txt
mpirun -np 2 ./main_mpi data/config.txt
```

Le nombre de threads OpenMP est un argument. Le nombre de processus MPI est
donne par `mpirun -np`.

```bash
./main_openmp 1 data/config.txt
./main_openmp 2 data/config.txt
./main_openmp 4 data/config.txt
mpirun -np 1 ./main_mpi data/config.txt
mpirun -np 2 ./main_mpi data/config.txt
mpirun -np 4 ./main_mpi data/config.txt
```

Pour les mesures :

```bash
./main_seq data/config_perf.txt
./main_openmp data/config_perf.txt
mpirun -np 4 ./main_mpi data/config_perf.txt
```

## 5. Parametres

| Cle | Sens | Exemple |
| :--- | :--- | :--- |
| `N` | taille de la grille `N x N` | `20` |
| `NB_ROBOTS` | nombre de robots | `5` |
| `NB_ITERATIONS` | nombre maximal d'iterations | `50` |
| `NB_OBSTACLES` | nombre d'obstacles fixes | `15` |
| `SEUIL_BLOCAGE` | iterations immobiles avant `BLOQUE` | `5` |
| `GRAINE` | graine du generateur deterministe | `42` |
| `AFFICHAGE` | `1` affiche la grille des petits cas | `1` |
| `SEUIL` | seuil de conversion gris -> noir/blanc | `127` |
| `REPETITIONS` | executions mesurees par configuration | `5` |
| `TAILLE_BLOC` | lignes par bloc RLE OpenMP | `16` |
| `THREADS` | nombres de threads OpenMP | `1,2,4,8` |
| `PROCESSUS` | liste informative des processus MPI | `1,2,4,8` |
| `TAILLES_IMAGES` | cotes des images carrees | `256,512` |

Le mode d'execution est choisi par l'executable, pas par le fichier.
`data/config.txt` sert a la demonstration ; `data/config_perf.txt` contient
`N=1000`, 1000 robots et des images jusqu'a 4096 x 4096.

## 6. Choix d'implementation

### Robots

- `0` = case libre, `-1` = obstacle, identifiant positif = robot.
- Chaque iteration a deux phases : propositions en lecture seule, puis
  validation centralisee et mise a jour unique de la grille.
- Les quatre regles sont appliquees : destination partagee (plus petit
  identifiant), echange interdit (plus grand identifiant), case encore occupee,
  et revalidation jusqu'a stabilite.
- La validation utilise deux tableaux indexes par case et un numero de passe :
  elle est en `O(R)` pour R robots au lieu de `O(R^2)`.
- La grille est mise a jour en place : il n'y a plus deux copies de la grille
  `1000 x 1000` a chaque iteration, ce qui reduit fortement le temps robots.
- Un robot ne propose une case que si elle **reduit** sa distance de Manhattan
  a la cible ; sinon il reste immobile. Cela evite les allers-retours infinis.
- Le compteur `idle` est remis a zero des qu'un robot bouge ; apres plus de
  `SEUIL_BLOCAGE` iterations immobiles (6<sup>e</sup> iteration avec la valeur 5),
  le robot passe a `BLOQUE`.
- La version sequentielle et la version OpenMP partagent le meme calcul de
  proposition et la meme validation. Seule la boucle de proposition est
  parallelisee.
- Une seule region OpenMP est creee pour toute la simulation. En dessous de
  `OPENMP_MIN_ROBOTS = 128` robots, la version OpenMP reste sequentielle car le
  cout des threads serait superieur au travail utile.

### RLE

- Les pixels sont d'abord seuilles : `pixel >= SEUIL` donne `255`, sinon `0`.
- Chaque suite est stockee en deux octets : valeur et longueur entre 1 et 255.
  Une suite plus longue est coupee en plusieurs couples.
- L'image est decoupee en blocs de `TAILLE_BLOC` lignes. Apres compression
  parallele, `canonicalize_rle` fusionne les suites coupees aux frontieres et
  les redécoupe en 255 maximum.
- Le flux compresse est donc exactement le meme pour les versions
  sequentielle, OpenMP et MPI.
- Le seuillage OpenMP est parallelise. La decompression OpenMP calcule les
  positions par somme prefixe, puis chaque thread ecrit dans une zone disjointe.
- MPI utilise `MPI_Scatterv` pour distribuer les pixels ou les couples et
  `MPI_Gatherv` pour rassembler des resultats de taille variable. Le rang 0
  canonise le flux apres le rassemblement.

### Integration

Quand un robot arrive, une image `128 x 128` est generee avec la graine
`GRAINE + identifiant`, seuillee et compressee. La version OpenMP compare
`schedule(static)` et `schedule(dynamic)`. Le traitement d'image ne modifie
jamais le resultat de la simulation des robots.

### MPI et robots

La simulation des robots est executee sur le rang 0. Le sujet classe la
version MPI « robot-chef » comme un bonus facultatif ; la partie MPI
obligatoire est le RLE, qui est bien distribue sur tous les processus.

## 7. Verification

Les programmes verifient et affichent `PASS` pour :

- l'absence de collision, l'unicite des identifiants et la coherence
  grille/robots ;
- l'egalite exacte entre les resultats OpenMP et sequentiels (positions,
  grille et etats) ;
- les longueurs RLE limites : 0, 1, 254, 255, 256, 510, 511, 1024 ;
- l'egalite octet par octet entre l'image decompressee et l'image binaire
  seuillee, pour les versions sequentielle, OpenMP et MPI ;
- l'egalite exacte du flux RLE OpenMP et MPI avec le flux sequentiel ;
- la lecture et l'ecriture PGM P2/P5.

La compression RLE est appliquee apres seuillage : la comparaison exacte porte
sur l'image binaire seuillee, pas sur les intensites grises d'origine.

## 8. Mesures

Protocole : un warm-up non chronometre, puis `REPETITIONS` executions mesurees
(5 pour la demonstration, 10 pour `config_perf.txt`). Les programmes affichent
le temps moyen, l'ecart-type, le speedup `S = T_seq / T_par` et l'efficacite
`E = S / p`. L'affichage de la grille est desactive pour les mesures.

Machine : Apple M2 Max, 12 coeurs, 32 Go de RAM, Apple clang, Open MPI 5,
options `-std=c11 -O2 -Wall -Wextra`.

### Robots — montee en charge (`N=1000`, 100 000 robots, 200 iterations)

| Version | Temps moyen | Speedup |
| :--- | ---: | ---: |
| Sequentiel | 0,75050 s | 1,00 |
| OpenMP 1 thread | 0,76802 s | 0,98 |
| OpenMP 2 threads | 0,71652 s | 1,05 |
| OpenMP 4 threads | 0,63095 s | 1,19 |
| OpenMP 8 threads | 0,61156 s | 1,23 |

A 100 000 robots, le travail de proposition devient suffisant : 2 threads sont
plus rapides que le sequentiel, 4 threads plus rapides qu'un thread, et 8
threads plus rapides que 4.

Le cas a 1000 robots (39 arrives, 188 bloques, 773 en route) reste la charge de
visualisation : 5,95 ms sequentiel puis 5,51 / 8,58 / 12,51 / 15,28 ms. Elle est
trop petite pour un benchmark de scalabilite ; les 200 barrieres dominent. Ce
n'est pas une erreur de resultat, seulement une limite de charge.

Pour reproduire le test 100 000 robots : configuration temporaire avec
`N=1000`, `NB_ROBOTS=100000`, `NB_ITERATIONS=200`, `TAILLES_IMAGES=16` et
`REPETITIONS=10`.

### RLE 4096 x 4096

| Version | Temps moyen | Speedup |
| :--- | ---: | ---: |
| Sequentiel | 0,0146 s | 1,00 |
| OpenMP 4 threads (static) | 0,00670 s | 2,42 |
| OpenMP 8 threads (static) | 0,00376 s | 4,31 |
| OpenMP 8 threads (dynamic) | 0,00359 s | 4,51 |
| MPI 2 processus | 0,00591 s | 2,47 |
| MPI 4 processus | 0,00426 s | 3,69 |
| MPI 8 processus | 0,00339 s | 4,89 |

Toutes les versions produisent exactement le meme flux compresse
(`422488` octets pour 4096 x 4096) et reconstruisent la meme image binaire.
Les tailles intermediaires sont egalement identiques : `26340` octets pour
1024 x 1024 et `106500` octets pour 2048 x 2048. Chaque speedup est calcule
avec la reference sequentielle mesuree dans la meme execution ; les temps
varient donc legerement d'une execution a l'autre.

Sur les petites images de demonstration, certains speedups sont inferieurs a 1 :
le lancement des threads et les communications MPI coutent plus cher que le
travail utile. Ces valeurs sont affichees sans correction artificielle.

## 9. Limites connues

- Le bonus MPI « robot-chef » n'est pas implemente : les robots tournent sur le
  rang 0 et seul le RLE est distribue. C'est conforme au sujet, qui classe ce
  bonus comme facultatif.
- Les graphiques et le rapport PDF ne sont pas generes par le code ; les
  mesures du terminal doivent etre sauvegardees puis tracees.
- Les fichiers PGM d'exemple ne sont pas passes en argument aux executables :
  les images de test sont generees en memoire.
- Les speedups des petits cas peuvent etre inferieurs a 1 ; c'est attendu.

## 10. Rapport interactif

`rapport.html` est un diaporama autonome de 10 diapositives (aucune dependance
externe), sans defilement de diapositive :

- navigation par les boutons gauche/droite, les points ou les fleches du clavier
  (`Home` et `End` vont a la premiere/derniere diapositive) ;
- animation de la grille, avec redemarrage de la simulation a l'entree de la
  diapositive et icones de robots a la place des cercles numerotes ;
- grande simulation `N=1000`, 1000 robots, 200 iterations, sur canvas, avec ses
  propres controles et sa timeline ;
- timeline interactive avec marqueurs d'arrivees et de blocages ;
- graphiques et comparaisons reanimes a chaque passage ;
- infobulles sur la grille, la timeline, les graphiques, les metriques et les
  tableaux ;
- blocage des robots enregistre dans le journal et affiche en rouge.

Ouvrir le rapport :

```bash
open rapport.html
```
