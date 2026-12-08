#include "common.h"                                               // Utilise les fonctions et les types du projet.
#include <stdio.h>                                                // Fournit printf.
#include <stdlib.h>                                               // Fournit malloc et free.
#include <string.h>                                               // Fournit memset et memcmp.

static void tester_rle_local(void) {                              // Teste les limites RLE sur chaque rang.
    const int longueurs[] = {0, 1, 254, 255, 256, 510, 511, 1024}; // Liste des longueurs.
    int nombre = (int)(sizeof(longueurs) / sizeof(longueurs[0]));  // Compte les tests.
    for (int i = 0; i < nombre; ++i) {                            // Parcourt les tests.
        int n = longueurs[i];                                     // Recupere la longueur.
        unsigned char *entree = xmalloc((size_t)n);               // Alloue l'entree.
        memset(entree, 7, (size_t)n);                             // Remplit l'entree.
        size_t compressee = 0;                                    // Prepare la taille.
        unsigned char *pairs = compress_seq(entree, (size_t)n, &compressee); // Compresse.
        unsigned char *sortie = NULL;                             // Prepare la sortie.
        size_t tailleSortie = 0;                                  // Prepare sa taille.
        if (!decompress_seq(pairs, compressee, &sortie, &tailleSortie)) fatal("Echec RLE local MPI"); // Decompresse.
        if (tailleSortie != (size_t)n || memcmp(entree, sortie, (size_t)n) != 0) fatal("Echec RLE local MPI"); // Compare.
        free(entree);                                             // Libere l'entree.
        free(pairs);                                              // Libere le flux.
        free(sortie);                                             // Libere la sortie.
    }                                                             // Fin des tests.
}                                                                 // Fin de tester_rle_local.

int main(int argc, char **argv) {                                 // Point d'entree du programme MPI.
    MPI_Init(&argc, &argv);                                       // Initialise MPI.
    int rang = 0;                                                 // Prepare le rang du processus.
    int processus = 1;                                            // Prepare le nombre de processus.
    MPI_Comm_rank(MPI_COMM_WORLD, &rang);                         // Recupere le rang.
    MPI_Comm_size(MPI_COMM_WORLD, &processus);                    // Recupere le nombre de processus.
    const char *chemin = argc > 1 ? argv[1] : "data/config.txt";  // Choisit le fichier de configuration.
    Config cfg;                                                   // Prepare la configuration.
    read_config(chemin, &cfg);                                    // Lit la configuration.
    tester_rle_local();                                           // Teste le RLE sur chaque rang.
    if (rang == 0) {                                              // Si c'est le maitre.
        printf("\n===== VERSION MPI =====\nConfiguration: %s | processus MPI=%d\n", chemin, processus); // Affiche l'en-tete.
        printf("PROCESSUS proposes dans config:");                // Prepare la liste informative.
        for (int i = 0; i < cfg.processCount; ++i) printf(" %d", cfg.processes[i]); // Affiche les processus.
        printf("\nLancement: mpirun -np P ./main_mpi [config]\n"); // Affiche l'usage.
        printf("Tests limites RLE locaux: PASS\n");               // Affiche le succes local.
    }                                                             // Fin du test du maitre.
    RobotResult robots;                                           // Prepare le resultat des robots.
    memset(&robots, 0, sizeof(robots));                           // Initialise le resultat.
    if (rang == 0) {                                              // Seul le maitre simule les robots.
        double *temps = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps.
        for (int rep = -1; rep < cfg.repetitions; ++rep) {        // Fait un warm-up puis les mesures.
            free_robot_result(&robots);                           // Libere le resultat precedent.
            double debut = MPI_Wtime();                           // Demarre le chronometre MPI.
            robots = simulate_robots(&cfg, 1, 0);                 // Simule les robots.
            double duree = MPI_Wtime() - debut;                   // Arrete le chronometre.
            if (rep >= 0) temps[rep] = duree;                     // Enregistre la mesure.
        }                                                         // Fin des executions.
        if (!verifier_grille(&robots, cfg.N)) fatal("Collision ou incoherence de la grille"); // Verifie la grille.
        printf("Verification des collisions et de la grille: PASS\n"); // Affiche le succes.
        int arrives = 0;                                          // Compteur d'arrives.
        int bloques = 0;                                          // Compteur de bloques.
        int enRoute = 0;                                          // Compteur d'en route.
        for (int i = 0; i < robots.robotCount; ++i) {             // Parcourt les robots.
            if (robots.robots[i].state == ARRIVE) ++arrives;      // Compte les arrives.
            else if (robots.robots[i].state == BLOQUE) ++bloques; // Compte les bloques.
            else ++enRoute;                                       // Compte les autres.
        }                                                         // Fin du parcours.
        Timing mesure = measure(temps, cfg.repetitions);          // Calcule les statistiques.
        printf("Robots (sequentiel rang 0; MPI parallelise le RLE): arrives=%d | bloques=%d | en route=%d | temps=%.6f s\n", // Format du bilan.
               arrives, bloques, enRoute, mesure.mean);           // Affiche le bilan.
        free(temps);                                              // Libere les temps.
    }                                                             // Fin de la simulation du maitre.
    int nombreIds = 0;                                            // Prepare le nombre d'images.
    if (rang == 0) {                                              // Si c'est le maitre.
        for (int i = 0; i < robots.robotCount; ++i) {             // Parcourt les robots.
            if (robots.robots[i].state == ARRIVE) ++nombreIds;    // Compte les arrives.
        }                                                         // Fin du parcours.
    }                                                             // Fin du comptage.
    MPI_Bcast(&nombreIds, 1, MPI_INT, 0, MPI_COMM_WORLD);         // Diffuse le nombre d'images.
    int *ids = xmalloc((size_t)(nombreIds == 0 ? 1 : nombreIds) * sizeof(int)); // Alloue les identifiants.
    if (rang == 0) {                                              // Si c'est le maitre.
        int position = 0;                                         // Position dans le tableau.
        for (int i = 0; i < robots.robotCount; ++i) {             // Parcourt les robots.
            if (robots.robots[i].state == ARRIVE) ids[position++] = robots.robots[i].id; // Copie l'identifiant.
        }                                                         // Fin du parcours.
    }                                                             // Fin du remplissage.
    MPI_Bcast(ids, nombreIds, MPI_INT, 0, MPI_COMM_WORLD);        // Diffuse les identifiants.
    for (int index = 0; index < nombreIds; ++index) {             // Parcourt les images des robots.
        int id = ids[index];                                      // Recupere l'identifiant.
        Image image;                                              // Prepare l'image.
        memset(&image, 0, sizeof(image));                         // Initialise l'image.
        if (rang == 0) image = make_image(128, 128, cfg.seed + (unsigned int)id); // Cree l'image sur le maitre.
        RLEImage code;                                            // Prepare le resultat RLE.
        memset(&code, 0, sizeof(code));                           // Initialise le resultat.
        compress_mpi(&image, cfg.threshold, rang, processus, MPI_COMM_WORLD, &code); // Compresse en MPI.
        Image decodee;                                            // Prepare l'image decodee.
        memset(&decodee, 0, sizeof(decodee));                     // Initialise l'image.
        if (!decompress_mpi(&code, rang, processus, MPI_COMM_WORLD, &decodee)) fatal("Erreur decompression MPI"); // Decompresse.
        if (rang == 0) {                                          // Si c'est le maitre.
            Image attendue = image;                               // Prepare l'image attendue.
            threshold_image(&attendue, cfg.threshold);            // Applique le seuil.
            if (!same_image(&decodee, &attendue)) fatal("Erreur RLE MPI pour image robot"); // Compare.
            printf("Robot %d capture MPI 128x128: %zu octets, PASS\n", id, code.pairCount); // Affiche le succes.
        }                                                         // Fin de la validation.
        free_rle(&code);                                          // Libere le resultat RLE.
        free_image(&decodee);                                     // Libere l'image decodee.
        free_image(&image);                                       // Libere l'image d'origine.
    }                                                             // Fin des images.
    for (int index = 0; index < cfg.imageSizeCount; ++index) {    // Parcourt les tailles d'image.
        int tailleImage = cfg.imageSizes[index];                  // Recupere la taille.
        double *tempsMPI = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps MPI.
        double *tempsSeq = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps sequentiels.
        size_t tailleCompressee = 0;                              // Prepare la taille compressee.
        for (int rep = -1; rep < cfg.repetitions; ++rep) {        // Fait un warm-up puis les mesures.
            Image image;                                          // Prepare l'image.
            memset(&image, 0, sizeof(image));                     // Initialise l'image.
            if (rang == 0) image = make_image(tailleImage, tailleImage, cfg.seed); // Cree l'image sur le maitre.
            double tempsSeqLocal = 0.0;                           // Prepare le temps sequentiel.
            if (rang == 0) {                                      // Si c'est le maitre.
                Image binaire = image;                            // Copie la structure.
                binaire.pixels = xmalloc(image.pixelCount);       // Alloue les pixels.
                memcpy(binaire.pixels, image.pixels, image.pixelCount); // Copie les pixels.
                double debutSeq = MPI_Wtime();                    // Demarre le chronometre sequentiel.
                threshold_image(&binaire, cfg.threshold);         // Applique le seuil.
                size_t taille = 0;                                // Prepare la taille compressee.
                unsigned char *pairs = compress_seq(binaire.pixels, binaire.pixelCount, &taille); // Compresse.
                unsigned char *decodee = NULL;                    // Prepare la sortie.
                size_t tailleDecodee = 0;                         // Prepare sa taille.
                if (!decompress_seq(pairs, taille, &decodee, &tailleDecodee)) fatal("Erreur reference RLE seq"); // Decompresse.
                tempsSeqLocal = MPI_Wtime() - debutSeq;           // Arrete le chronometre.
                if (tailleDecodee != binaire.pixelCount || memcmp(decodee, binaire.pixels, binaire.pixelCount) != 0) fatal("Erreur reference RLE seq"); // Compare.
                free(pairs);                                      // Libere le flux.
                free(decodee);                                    // Libere la sortie.
                free_image(&binaire);                             // Libere l'image de travail.
            }                                                     // Fin de la reference sequentielle.
            MPI_Barrier(MPI_COMM_WORLD);                          // Synchronise les processus.
            double debut = MPI_Wtime();                           // Demarre le chronometre MPI.
            RLEImage code;                                        // Prepare le resultat RLE.
            memset(&code, 0, sizeof(code));                       // Initialise le resultat.
            compress_mpi(&image, cfg.threshold, rang, processus, MPI_COMM_WORLD, &code); // Compresse en MPI.
            Image decodee;                                        // Prepare l'image decodee.
            memset(&decodee, 0, sizeof(decodee));                 // Initialise l'image.
            if (!decompress_mpi(&code, rang, processus, MPI_COMM_WORLD, &decodee)) fatal("Erreur decompression MPI"); // Decompresse.
            double tempsLocal = MPI_Wtime() - debut;              // Arrete le chronometre local.
            double tempsMax = 0.0;                                // Prepare le maximum.
            MPI_Reduce(&tempsLocal, &tempsMax, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD); // Prend le maximum.
            if (rang == 0) {                                      // Si c'est le maitre.
                Image attendue = image;                           // Prepare l'image attendue.
                threshold_image(&attendue, cfg.threshold);        // Applique le seuil.
                if (!same_image(&decodee, &attendue)) fatal("Erreur verification MPI"); // Compare les pixels.
                size_t tailleReference = 0;                       // Prepare la taille de reference.
                unsigned char *reference = compress_seq(attendue.pixels, attendue.pixelCount, &tailleReference); // Compresse en sequentiel.
                if (tailleReference != code.pairCount || memcmp(reference, code.pairs, tailleReference) != 0) fatal("Flux RLE MPI non canonique"); // Compare les flux.
                free(reference);                                  // Libere la reference.
                if (rep >= 0) {                                   // Si ce n'est pas le warm-up.
                    tempsMPI[rep] = tempsMax;                     // Enregistre le temps MPI.
                    tempsSeq[rep] = tempsSeqLocal;                // Enregistre le temps sequentiel.
                }                                                 // Fin de l'enregistrement.
                tailleCompressee = code.pairCount;                // Memorise la taille.
            }                                                     // Fin de la validation du maitre.
            free_rle(&code);                                      // Libere le resultat RLE.
            free_image(&decodee);                                 // Libere l'image decodee.
            free_image(&image);                                   // Libere l'image d'origine.
        }                                                         // Fin des executions.
        if (rang == 0) {                                          // Si c'est le maitre.
            Timing mesureMPI = measure(tempsMPI, cfg.repetitions); // Calcule les statistiques MPI.
            Timing mesureSeq = measure(tempsSeq, cfg.repetitions); // Calcule les statistiques sequentielles.
            double speedup = mesureMPI.mean > 0.0 ? mesureSeq.mean / mesureMPI.mean : 0.0; // Calcule le speedup.
            double efficacite = processus > 0 ? speedup / processus : 0.0; // Calcule l'efficacite.
            printf("RLE MPI %dx%d | processus=%d | compresse=%zu octets | temps seq=%.6f s | temps MPI max=%.6f s +/- %.6f s | speedup=%.6f | efficacite=%.6f | reconstruction + flux identique: PASS\n", // Format des mesures.
                   tailleImage, tailleImage, processus, tailleCompressee, // Taille, processus et octets.
                   mesureSeq.mean, mesureMPI.mean, mesureMPI.stddev, // Temps sequentiel et MPI.
                   speedup, efficacite);                          // Affiche les mesures.
        }                                                         // Fin de l'affichage.
        free(tempsMPI);                                           // Libere les temps MPI.
        free(tempsSeq);                                           // Libere les temps sequentiels.
    }                                                             // Fin des tailles d'image.
    free(ids);                                                    // Libere les identifiants.
    free_robot_result(&robots);                                   // Libere le resultat des robots.
    if (rang == 0) printf("===== FIN MPI =====\n");               // Affiche la fin.
    MPI_Finalize();                                               // Termine MPI.
    return 0;                                                     // Termine correctement.
}                                                                 // Fin de main.
