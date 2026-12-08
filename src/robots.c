#include "common.h"                                               // Utilise les structures communes.
#include <stdlib.h>                                               // Fournit malloc, free, abs.
#include <string.h>                                               // Fournit memset et memcpy.
#include <limits.h>                                               // Fournit INT_MAX.
#ifdef _OPENMP                                                     // Si OpenMP est active a la compilation.
#include <omp.h>                                                  // Fournit les fonctions OpenMP.
#endif                                                             // Fin du bloc OpenMP.

typedef struct {                                                  // Contexte partage par les fonctions de simulation.
    const Config *cfg;                                            // Configuration de la simulation.
    int n;                                                        // Taille de la grille.
    int robotCount;                                               // Nombre de robots.
    int *grid;                                                    // Grille N x N.
    Robot *robots;                                                // Tableau des robots.
    int *nextX;                                                   // Prochaines colonnes proposees.
    int *nextY;                                                   // Prochaines lignes proposees.
    char *wants;                                                  // 1 si le robot propose un mouvement.
    char *cancelled;                                              // 1 si le mouvement est annule.
    int *destOwner;                                               // Robot proprietaire d'une destination.
    int *destStamp;                                               // Numero de passe pour eviter un reset.
    int stamp;                                                    // Numero de passe courant.
    int arrived;                                                  // Nombre de robots arrives.
    int performed;                                                // Nombre d'iterations executees.
} SimContext;                                                     // Fin du contexte de simulation.

static unsigned int next_random(unsigned int *state) {            // Petit generateur deterministe xorshift.
    unsigned int x = *state;                                      // Copie l'etat courant.
    x ^= x << 13;                                                 // Applique le decalage a gauche.
    x ^= x >> 17;                                                 // Applique le decalage a droite.
    x ^= x << 5;                                                  // Applique le dernier decalage.
    *state = x;                                                   // Sauvegarde le nouvel etat.
    return x;                                                     // Retourne une valeur pseudo-aleatoire.
}                                                                 // Fin du generateur.

static int distance_to_target(int x, int y, int tx, int ty) {     // Calcule la distance de Manhattan.
    return abs(x - tx) + abs(y - ty);                             // Retourne la somme des ecarts.
}                                                                 // Fin du calcul de distance.

static void proposer(SimContext *c, int i) {                      // Calcule la proposition d'un robot.
    Robot *robot = &c->robots[i];                                 // Prend le robot numero i.
    c->nextX[i] = robot->x;                                       // Par defaut, il reste sur sa colonne.
    c->nextY[i] = robot->y;                                       // Par defaut, il reste sur sa ligne.
    if (robot->state != EN_ROUTE) return;                         // Un robot arrive ou bloque ne bouge pas.
    const int dx[4] = {0, 1, 0, -1};                              // Quatre directions : droite, bas, gauche, haut.
    const int dy[4] = {-1, 0, 1, 0};                              // Les lignes correspondantes.
    int currentDistance = distance_to_target(robot->x, robot->y, robot->targetX, robot->targetY); // Distance actuelle.
    int bestDistance = currentDistance;                           // Accepte seulement une case qui rapproche.
    int bestDirection = -1;                                       // Meilleure direction trouvee.
    for (int d = 0; d < 4; ++d) {                                 // Parcourt les quatre directions.
        int x = robot->x + dx[d];                                 // Calcule la colonne voisine.
        int y = robot->y + dy[d];                                 // Calcule la ligne voisine.
        if (x < 0 || x >= c->n || y < 0 || y >= c->n) continue;   // Ignore une case hors grille.
        if (c->grid[(size_t)y * c->n + x] != 0) continue;         // Ignore une case obstacle ou occupee.
        int distance = distance_to_target(x, y, robot->targetX, robot->targetY); // Calcule la distance.
        if (distance < bestDistance) {                            // Si la case rapproche vraiment du but.
            bestDistance = distance;                              // Memorise la distance.
            bestDirection = d;                                    // Memorise la direction.
        }                                                         // Fin du test de meilleure case.
    }                                                             // Fin du parcours des directions.
    if (bestDirection != -1) {                                    // Si une case qui rapproche est libre.
        c->nextX[i] = robot->x + dx[bestDirection];               // Propose la nouvelle colonne.
        c->nextY[i] = robot->y + dy[bestDirection];               // Propose la nouvelle ligne.
        c->wants[i] = 1;                                          // Marque le robot comme candidat au mouvement.
    }                                                             // Fin de la proposition.
}                                                                 // Fin de la fonction proposer.

static void validate_update(SimContext *c, int iteration) {       // Valide les propositions et met la grille a jour.
    const int n = c->n;                                           // Copie la taille de la grille.
    const int r = c->robotCount;                                  // Copie le nombre de robots.
    c->performed = iteration + 1;                                 // Memorise l'iteration executee.
    memset(c->cancelled, 0, (size_t)r);                           // Annule tous les mouvements au depart.
    ++c->stamp;                                                    // Passe a un nouveau numero de validation.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots.
        if (!c->wants[i]) continue;                               // Ignore un robot immobile.
        int cell = c->nextY[i] * n + c->nextX[i];                 // Calcule la destination proposee.
        if (c->destStamp[cell] == c->stamp) {                     // Si la case est deja reservee.
            c->cancelled[i] = 1;                                  // Le robot d'identifiant plus grand perd.
        } else {                                                  // Sinon la case est libre.
            c->destStamp[cell] = c->stamp;                        // Marque la case comme reservee.
            c->destOwner[cell] = i;                               // Memorise le premier robot.
        }                                                         // Fin du test de destination.
    }                                                             // Fin de la regle 1.
    ++c->stamp;                                                    // Nouveau numero pour la regle 2.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots candidats.
        if (!c->wants[i] || c->cancelled[i]) continue;            // Ignore les robots annules.
        int cell = c->nextY[i] * n + c->nextX[i];                 // Calcule la destination.
        c->destStamp[cell] = c->stamp;                            // Marque la destination.
        c->destOwner[cell] = i;                                   // Memorise le robot.
    }                                                             // Fin de l'indexation des destinations.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots candidats.
        if (!c->wants[i] || c->cancelled[i]) continue;            // Ignore les robots annules.
        int oldCell = c->robots[i].y * n + c->robots[i].x;        // Calcule l'ancienne case.
        if (c->destStamp[oldCell] != c->stamp) continue;          // Personne ne vise cette ancienne case.
        int j = c->destOwner[oldCell];                            // Recupere le robot qui vise cette case.
        if (j <= i) continue;                                     // Traite chaque paire une seule fois.
        int exchange = c->nextX[i] == c->robots[j].x &&           // Verifie que i vise la case de j.
                       c->nextY[i] == c->robots[j].y &&           // Verifie aussi la ligne.
                       c->nextX[j] == c->robots[i].x &&           // Verifie que j vise la case de i.
                       c->nextY[j] == c->robots[i].y;             // Verifie aussi la ligne.
        if (exchange) c->cancelled[j] = 1;                        // Le plus grand identifiant reste.
    }                                                             // Fin de la regle 2.
    int changed = 1;                                              // Indique si une annulation a eu lieu.
    while (changed) {                                             // Repete jusqu'a stabilite.
        changed = 0;                                              // Suppose qu'aucune annulation n'aura lieu.
        for (int i = 0; i < r; ++i) {                             // Parcourt les robots candidats.
            if (!c->wants[i] || c->cancelled[i]) continue;        // Ignore les robots annules.
            int owner = c->grid[(size_t)c->nextY[i] * n + c->nextX[i]]; // Lit le proprietaire de la destination.
            if (owner > 0) {                                      // Si la case est encore occupee.
                int ownerIndex = owner - 1;                       // Convertit l'identifiant en indice.
                if (!c->wants[ownerIndex] || c->cancelled[ownerIndex]) { // Si le proprietaire ne part pas.
                    c->cancelled[i] = 1;                          // Annule le mouvement du robot i.
                    changed = 1;                                  // Une nouvelle annulation a eu lieu.
                }                                                 // Fin du test du proprietaire.
            }                                                     // Fin du test de case occupee.
        }                                                         // Fin du parcours des robots.
    }                                                             // Fin de la regle 3.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots qui partent.
        if (c->wants[i] && !c->cancelled[i]) {                    // Si le mouvement est valide.
            c->grid[(size_t)c->robots[i].y * n + c->robots[i].x] = 0; // Libere l'ancienne case.
        }                                                         // Fin du test de mouvement valide.
    }                                                             // Fin de la liberation des anciennes cases.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots qui partent.
        if (c->wants[i] && !c->cancelled[i]) {                    // Si le mouvement est valide.
            c->robots[i].x = c->nextX[i];                         // Met a jour la colonne.
            c->robots[i].y = c->nextY[i];                         // Met a jour la ligne.
        }                                                         // Fin du test de mouvement valide.
    }                                                             // Fin de la mise a jour des positions.
    for (int i = 0; i < r; ++i) {                                 // Parcourt tous les robots.
        c->grid[(size_t)c->robots[i].y * n + c->robots[i].x] = c->robots[i].id; // Ecrit le robot.
    }                                                             // Fin de l'ecriture des robots.
    int arrived = 0;                                              // Compteur de robots arrives.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots.
        Robot *robot = &c->robots[i];                             // Prend le robot numero i.
        if (robot->state == ARRIVE) {                             // S'il etait deja arrive.
            ++arrived;                                            // Compte le robot arrive.
            continue;                                             // Passe au robot suivant.
        }                                                         // Fin du test d'arrivee precedente.
        if (robot->state == BLOQUE) continue;                     // Un robot bloque reste bloque.
        if (robot->x == robot->targetX && robot->y == robot->targetY) { // S'il atteint la cible.
            robot->state = ARRIVE;                                // Passe a l'etat ARRIVE.
            robot->idle = 0;                                      // Remet le compteur d'immobilite a zero.
            ++arrived;                                            // Compte le robot arrive.
        } else if (c->wants[i] && !c->cancelled[i]) {             // S'il a vraiment bouge.
            robot->idle = 0;                                      // Remet le compteur d'immobilite a zero.
        } else {                                                  // S'il est reste sur place.
            ++robot->idle;                                        // Incremente le compteur d'immobilite.
        }                                                         // Fin du test de mouvement.
        if (robot->state == EN_ROUTE && robot->idle > c->cfg->blockLimit) { // Si le seuil est depasse.
            robot->state = BLOQUE;                                // Passe a l'etat BLOQUE.
        }                                                         // Fin du test de blocage.
    }                                                             // Fin de la mise a jour des etats.
    c->arrived = arrived;                                         // Memorise le nombre de robots arrives.
    memset(c->wants, 0, (size_t)r);                               // Prepare les intentions de l'iteration suivante.
}                                                                 // Fin de validate_update.

RobotResult simulate_robots(const Config *cfg, int threads, int use_openmp) { // Simule toute la partie robots.
#ifndef _OPENMP                                                     // Si OpenMP n'est pas disponible.
    (void)threads;                                                 // Evite un avertissement de variable inutilisee.
    (void)use_openmp;                                              // Evite un avertissement de variable inutilisee.
#endif                                                             // Fin du bloc sans OpenMP.
    RobotResult result;                                            // Prepare le resultat.
    memset(&result, 0, sizeof(result));                            // Initialise le resultat a zero.
    int n = cfg->N;                                                // Copie la taille de la grille.
    int r = cfg->robotCount;                                       // Copie le nombre de robots.
    if ((long long)n * n > INT_MAX) fatal("Grille trop grande pour les entiers"); // Verifie le debordement.
    int cellCount = n * n;                                         // Calcule le nombre de cases.
    int *cells = xmalloc((size_t)cellCount * sizeof(int));         // Alloue le tableau des cases.
    for (int i = 0; i < cellCount; ++i) cells[i] = i;              // Remplit chaque case avec son indice.
    unsigned int rng = cfg->seed;                                  // Initialise le generateur avec la graine.
    if (rng == 0) rng = 1;                                         // Evite un etat nul pour xorshift.
    for (int i = cellCount - 1; i > 0; --i) {                      // Parcourt les cases en arriere.
        int j = (int)(next_random(&rng) % (unsigned int)(i + 1));  // Choisit une case au hasard.
        int tmp = cells[i];                                        // Sauvegarde la case courante.
        cells[i] = cells[j];                                       // Echange avec la case choisie.
        cells[j] = tmp;                                            // Termine l'echange.
    }                                                             // Fin du melange Fisher-Yates.
    int *grid = xmalloc((size_t)cellCount * sizeof(int));          // Alloue la grille.
    memset(grid, 0, (size_t)cellCount * sizeof(int));              // Initialise toutes les cases a vide.
    int nextCell = 0;                                              // Indice de la prochaine case a utiliser.
    for (int i = 0; i < cfg->obstacles; ++i) {                     // Parcourt les obstacles.
        grid[cells[nextCell++]] = -1;                              // Place un obstacle.
    }                                                             // Fin du placement des obstacles.
    Robot *robots = xmalloc((size_t)r * sizeof(Robot));            // Alloue le tableau des robots.
    memset(robots, 0, (size_t)r * sizeof(Robot));                  // Initialise les robots a zero.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots.
        int position = cells[nextCell++];                          // Prend une case libre.
        robots[i].id = i + 1;                                      // Attribue un identifiant unique.
        robots[i].x = position % n;                                // Calcule la colonne.
        robots[i].y = position / n;                                // Calcule la ligne.
        robots[i].idle = 0;                                        // Initialise le compteur d'immobilite.
        robots[i].state = EN_ROUTE;                                // Initialise l'etat.
        grid[position] = robots[i].id;                             // Place le robot dans la grille.
    }                                                             // Fin du placement des robots.
    for (int i = 0; i < r; ++i) {                                 // Parcourt les robots.
        int position = cells[nextCell++];                          // Prend une case libre pour la cible.
        robots[i].targetX = position % n;                          // Calcule la colonne cible.
        robots[i].targetY = position / n;                          // Calcule la ligne cible.
    }                                                             // Fin du placement des cibles.
    free(cells);                                                   // La liste des cases n'est plus utile.
    SimContext c;                                                  // Prepare le contexte.
    memset(&c, 0, sizeof(c));                                      // Initialise le contexte a zero.
    c.cfg = cfg;                                                   // Memorise la configuration.
    c.n = n;                                                       // Memorise la taille de la grille.
    c.robotCount = r;                                              // Memorise le nombre de robots.
    c.grid = grid;                                                 // Memorise la grille.
    c.robots = robots;                                             // Memorise les robots.
    c.nextX = xmalloc((size_t)r * sizeof(int));                    // Alloue les colonnes proposees.
    c.nextY = xmalloc((size_t)r * sizeof(int));                    // Alloue les lignes proposees.
    c.wants = xmalloc((size_t)r);                                  // Alloue les intentions de mouvement.
    c.cancelled = xmalloc((size_t)r);                              // Alloue les annulations.
    c.destOwner = xmalloc((size_t)cellCount * sizeof(int));        // Alloue les proprietaires de destination.
    c.destStamp = xmalloc((size_t)cellCount * sizeof(int));        // Alloue les numeros de passe.
    memset(c.wants, 0, (size_t)r);                                 // Initialise les intentions a zero.
    memset(c.cancelled, 0, (size_t)r);                             // Initialise les annulations a zero.
    for (int i = 0; i < cellCount; ++i) c.destStamp[i] = -1;       // Initialise les numeros de passe.
    c.stamp = 0;                                                   // Initialise le numero de passe.
    c.arrived = 0;                                                 // Initialise le compteur d'arrives.
    c.performed = 0;                                               // Initialise le compteur d'iterations.
    int parallel = 0;                                              // Indique si la proposition est parallele.
#ifdef _OPENMP                                                     // Si OpenMP est disponible.
    parallel = use_openmp && threads > 1 && r >= OPENMP_MIN_ROBOTS; // Active OpenMP seulement si utile.
#endif                                                             // Fin du test OpenMP.
    if (parallel) {                                                // Si la version parallele est choisie.
#pragma omp parallel num_threads(threads)                          // Cree une seule region parallele.
        {                                                          // Debut de la region parallele.
            for (int iteration = 0; iteration < cfg->iterations; ++iteration) { // Parcourt les iterations.
                if (c.arrived >= c.robotCount) break;              // Arrete si tous les robots sont arrives.
#pragma omp for schedule(static)                                   // Repartit les propositions entre les threads.
                for (int i = 0; i < c.robotCount; ++i) {           // Parcourt les robots.
                    proposer(&c, i);                               // Calcule la proposition du robot i.
                }                                                  // Fin de la boucle parallele.
#pragma omp single                                                 // Un seul thread valide et met a jour.
                {                                                  // Debut du bloc single.
                    validate_update(&c, iteration);                // Valide les propositions.
                }                                                  // Fin du bloc single.
            }                                                      // Fin des iterations.
        }                                                          // Fin de la region parallele.
    } else {                                                       // Sinon la version sequentielle est utilisee.
        for (int iteration = 0; iteration < cfg->iterations; ++iteration) { // Parcourt les iterations.
            if (c.arrived >= c.robotCount) break;                  // Arrete si tous les robots sont arrives.
            for (int i = 0; i < r; ++i) proposer(&c, i);           // Calcule toutes les propositions.
            validate_update(&c, iteration);                        // Valide et met a jour la grille.
        }                                                          // Fin des iterations.
    }                                                              // Fin du choix sequentiel/parallele.
    result.robots = robots;                                        // Retourne le tableau des robots.
    result.robotCount = r;                                         // Retourne le nombre de robots.
    result.grid = grid;                                            // Retourne la grille.
    result.gridSize = cellCount;                                   // Retourne la taille de la grille.
    result.iterations = c.performed;                               // Retourne le nombre d'iterations executees.
    free(c.nextX);                                                 // Libere les colonnes proposees.
    free(c.nextY);                                                 // Libere les lignes proposees.
    free(c.wants);                                                 // Libere les intentions.
    free(c.cancelled);                                             // Libere les annulations.
    free(c.destOwner);                                             // Libere les proprietaires.
    free(c.destStamp);                                             // Libere les numeros de passe.
    return result;                                                 // Retourne le resultat complet.
}                                                                 // Fin de simulate_robots.

void free_robot_result(RobotResult *result) {                      // Libere un resultat de simulation.
    free(result->robots);                                          // Libere le tableau des robots.
    free(result->grid);                                            // Libere la grille.
    result->robots = NULL;                                         // Evite un pointeur invalide.
    result->grid = NULL;                                           // Evite un pointeur invalide.
    result->robotCount = 0;                                        // Remet le nombre de robots a zero.
    result->gridSize = 0;                                          // Remet la taille de grille a zero.
}                                                                 // Fin de free_robot_result.

int same_robots(const RobotResult *a, const RobotResult *b) {      // Compare deux simulations de robots.
    if (a->robotCount != b->robotCount || a->gridSize != b->gridSize) return 0; // Compare les tailles.
    if (memcmp(a->grid, b->grid, (size_t)a->gridSize * sizeof(int)) != 0) return 0; // Compare les grilles.
    for (int i = 0; i < a->robotCount; ++i) {                     // Parcourt les robots.
        if (a->robots[i].x != b->robots[i].x) return 0;           // Compare les colonnes.
        if (a->robots[i].y != b->robots[i].y) return 0;           // Compare les lignes.
        if (a->robots[i].state != b->robots[i].state) return 0;   // Compare les etats.
    }                                                             // Fin du parcours.
    return 1;                                                     // Les deux simulations sont identiques.
}                                                                 // Fin de same_robots.

int verifier_grille(const RobotResult *result, int n) {            // Verifie les collisions et la coherence.
    if (result->gridSize != n * n) return 0;                       // Verifie la taille de la grille.
    int r = result->robotCount;                                    // Recupere le nombre de robots.
    int *seen = xmalloc((size_t)n * n * sizeof(int));              // Alloue les cases deja vues.
    int *ident = xmalloc((size_t)(r + 1) * sizeof(int));           // Alloue les identifiants deja vus.
    int *count = xmalloc((size_t)(r + 1) * sizeof(int));           // Alloue le compteur d'identifiants.
    memset(seen, 0, (size_t)n * n * sizeof(int));                  // Initialise les cases vues.
    memset(ident, 0, (size_t)(r + 1) * sizeof(int));               // Initialise les identifiants vus.
    memset(count, 0, (size_t)(r + 1) * sizeof(int));               // Initialise les compteurs.
    int ok = 1;                                                    // Suppose que la grille est correcte.
    for (int i = 0; i < r; ++i) {                                  // Parcourt les robots.
        const Robot *robot = &result->robots[i];                   // Prend le robot numero i.
        if (robot->x < 0 || robot->x >= n || robot->y < 0 || robot->y >= n) ok = 0; // Verifie les bornes.
        if (robot->id < 1 || robot->id > r || ident[robot->id]) ok = 0; // Verifie l'identifiant unique.
        ident[robot->id] = 1;                                      // Marque l'identifiant comme vu.
        size_t position = (size_t)robot->y * n + robot->x;         // Calcule la position dans la grille.
        if (seen[position] || result->grid[position] != robot->id) ok = 0; // Verifie la coherence.
        seen[position] = 1;                                        // Marque la case comme occupee.
    }                                                              // Fin du parcours des robots.
    for (int i = 0; i < n * n; ++i) {                              // Parcourt toutes les cases.
        int value = result->grid[i];                               // Lit la valeur de la case.
        if (value <= 0) continue;                                  // Ignore les cases vides et obstacles.
        if (value > r) ok = 0;                                     // Verifie que l'identifiant existe.
        else ++count[value];                                       // Compte l'identifiant dans la grille.
    }                                                              // Fin du parcours de la grille.
    for (int id = 1; id <= r; ++id) {                              // Parcourt les identifiants.
        if (count[id] != 1) ok = 0;                                // Chaque identifiant doit apparaitre une fois.
    }                                                              // Fin de la verification des identifiants.
    free(seen);                                                    // Libere les cases vues.
    free(ident);                                                   // Libere les identifiants vus.
    free(count);                                                   // Libere les compteurs.
    return ok;                                                     // Retourne le resultat de la verification.
}                                                                 // Fin de verifier_grille.
