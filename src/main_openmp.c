#include "common.h"                                               // Utilise les fonctions du projet.
#include <stdio.h>                                                // Fournit printf.
#include <stdlib.h>                                               // Fournit malloc et free.
#include <string.h>                                               // Fournit memset et memcmp.
#include <ctype.h>                                                // Fournit isdigit.

static int seulement_chiffres(const char *texte) {               // Verifie si un texte ne contient que des chiffres.
    if (*texte == '\0') return 0;                                 // Un texte vide n'est pas un nombre.
    for (const char *p = texte; *p != '\0'; ++p) {                // Parcourt les caracteres.
        if (!isdigit((unsigned char)*p)) return 0;                // Refuse un caractere non numerique.
    }                                                             // Fin du parcours.
    return 1;                                                     // Le texte est un nombre.
}                                                                 // Fin de seulement_chiffres.

int main(int argc, char **argv) {                                 // Point d'entree du programme OpenMP.
    const char *chemin = "data/config.txt";                       // Chemin de configuration par defaut.
    int seulThreads = 0;                                          // Thread unique demande sur la ligne de commande.
    if (argc >= 2) {                                              // Si un premier argument existe.
        if (seulement_chiffres(argv[1])) seulThreads = atoi(argv[1]); // Lit un nombre de threads.
        else chemin = argv[1];                                    // Sinon lit un chemin de configuration.
    }                                                             // Fin du premier argument.
    if (argc >= 3) chemin = argv[2];                              // Le deuxieme argument est le chemin.
    Config cfg;                                                   // Prepare la configuration.
    read_config(chemin, &cfg);                                    // Lit la configuration.
    int unThread[1];                                              // Prepare une liste d'un seul thread.
    int *threads = cfg.threads;                                   // Utilise la liste du fichier.
    int threadCount = cfg.threadCount;                            // Recupere le nombre de valeurs.
    if (seulThreads > 0) {                                        // Si un thread unique est demande.
        unThread[0] = seulThreads;                                // Memorise ce thread.
        threads = unThread;                                       // Utilise la liste locale.
        threadCount = 1;                                          // Une seule valeur.
    }                                                             // Fin du choix des threads.
    printf("\n===== VERSION OPENMP =====\nConfiguration: %s\nThreads testes:", chemin); // Affiche l'en-tete.
    for (int i = 0; i < threadCount; ++i) printf(" %d", threads[i]); // Affiche les threads.
    printf("\n");                                                 // Termine la ligne.
    double *tempsSeq = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps sequentiels.
    RobotResult reference;                                        // Prepare la reference sequentielle.
    memset(&reference, 0, sizeof(reference));                     // Initialise la reference.
    for (int rep = -1; rep < cfg.repetitions; ++rep) {            // Fait un warm-up puis les mesures.
        free_robot_result(&reference);                            // Libere le resultat precedent.
        double debut = now_seconds();                             // Demarre le chronometre.
        reference = simulate_robots(&cfg, 1, 0);                  // Simule en sequentiel.
        double duree = now_seconds() - debut;                     // Arrete le chronometre.
        if (rep >= 0) tempsSeq[rep] = duree;                      // Enregistre la mesure.
    }                                                             // Fin des executions.
    Timing baseRobots = measure(tempsSeq, cfg.repetitions);       // Calcule les statistiques.
    printf("Robots reference seq: %.6f s\n", baseRobots.mean);    // Affiche la reference.
    if (cfg.robotCount < OPENMP_MIN_ROBOTS)                       // Si la charge est trop faible.
        printf("Note: %d robots < %d : simulation OpenMP executee en sequentiel.\n", // Format de la note.
               cfg.robotCount, OPENMP_MIN_ROBOTS);                // Explique le choix.
    for (int index = 0; index < threadCount; ++index) {           // Parcourt les nombres de threads.
        int t = threads[index];                                   // Recupere le nombre de threads.
        double *temps = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps.
        RobotResult resultat;                                     // Prepare le resultat OpenMP.
        memset(&resultat, 0, sizeof(resultat));                   // Initialise le resultat.
        for (int rep = -1; rep < cfg.repetitions; ++rep) {        // Fait un warm-up puis les mesures.
            free_robot_result(&resultat);                         // Libere le resultat precedent.
            double debut = now_seconds();                         // Demarre le chronometre.
            resultat = simulate_robots(&cfg, t, 1);               // Simule avec OpenMP.
            double duree = now_seconds() - debut;                 // Arrete le chronometre.
            if (rep >= 0) temps[rep] = duree;                     // Enregistre la mesure.
        }                                                         // Fin des executions.
        if (!verifier_grille(&resultat, cfg.N)) fatal("Collision detectee dans la grille OpenMP"); // Verifie la grille.
        if (!same_robots(&reference, &resultat)) fatal("Les resultats OpenMP different du sequentiel"); // Compare.
        Timing mesureRobots = measure(temps, cfg.repetitions);    // Calcule les statistiques.
        double speedup = mesureRobots.mean > 0.0 ? baseRobots.mean / mesureRobots.mean : 0.0; // Calcule le speedup.
        double efficacite = t > 0 ? speedup / t : 0.0;            // Calcule l'efficacite.
        printf("Robots OpenMP threads=%d | temps=%.6f s | ecart-type=%.6f s | speedup=%.6f | efficacite=%.6f | resultats identiques: PASS\n", // Format du resultat.
               t, mesureRobots.mean, mesureRobots.stddev, speedup, efficacite); // Affiche le resultat.
        free(temps);                                              // Libere les temps.
        free_robot_result(&resultat);                             // Libere le resultat.
    }                                                             // Fin des threads.
    for (int index = 0; index < cfg.imageSizeCount; ++index) {    // Parcourt les tailles d'image.
        int tailleImage = cfg.imageSizes[index];                  // Recupere la taille.
        Image originale = make_image(tailleImage, tailleImage, cfg.seed); // Cree l'image.
        double *tempsSeqRLE = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps sequentiels.
        for (int rep = -1; rep < cfg.repetitions; ++rep) {        // Fait un warm-up puis les mesures.
            Image binaire = originale;                            // Copie la structure.
            binaire.pixels = xmalloc(originale.pixelCount);       // Alloue les pixels.
            memcpy(binaire.pixels, originale.pixels, originale.pixelCount); // Copie les pixels.
            double debut = now_seconds();                         // Demarre le chronometre.
            threshold_image(&binaire, cfg.threshold);             // Applique le seuil.
            size_t taille = 0;                                    // Prepare la taille compressee.
            unsigned char *compressee = compress_seq(binaire.pixels, binaire.pixelCount, &taille); // Compresse.
            unsigned char *decodee = NULL;                        // Prepare la sortie.
            size_t tailleDecodee = 0;                             // Prepare sa taille.
            if (!decompress_seq(compressee, taille, &decodee, &tailleDecodee)) fatal("Erreur RLE sequentiel"); // Decompresse.
            double duree = now_seconds() - debut;                 // Arrete le chronometre.
            if (rep >= 0) tempsSeqRLE[rep] = duree;               // Enregistre la mesure.
            if (tailleDecodee != binaire.pixelCount || memcmp(decodee, binaire.pixels, binaire.pixelCount) != 0) fatal("Erreur RLE sequentiel"); // Compare.
            free(compressee);                                     // Libere le flux.
            free(decodee);                                        // Libere la sortie.
            free_image(&binaire);                                 // Libere l'image de travail.
        }                                                         // Fin des mesures sequentielles.
        double base = measure(tempsSeqRLE, cfg.repetitions).mean; // Calcule la reference.
        free(tempsSeqRLE);                                        // Libere les temps.
        for (int threadIndex = 0; threadIndex < threadCount; ++threadIndex) { // Parcourt les threads.
            int t = threads[threadIndex];                         // Recupere le thread.
            for (int dynamique = 0; dynamique <= 1; ++dynamique) { // Teste les deux ordonnancements.
                double *temps = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps.
                size_t tailleCompressee = 0;                      // Prepare la taille compressee.
                for (int rep = -1; rep < cfg.repetitions; ++rep) { // Fait un warm-up puis les mesures.
                    double debut = now_seconds();                 // Demarre le chronometre.
                    RLEImage code;                                // Prepare le resultat RLE.
                    memset(&code, 0, sizeof(code));               // Initialise le resultat.
                    compress_openmp(&originale, cfg.threshold, t, dynamique, cfg.blockRows, &code); // Compresse.
                    Image decodee;                                // Prepare l'image decodee.
                    memset(&decodee, 0, sizeof(decodee));         // Initialise l'image.
                    if (!decompress_openmp(&code, t, &decodee)) fatal("Erreur decompression OpenMP"); // Decompresse.
                    double duree = now_seconds() - debut;         // Arrete le chronometre.
                    if (rep >= 0) temps[rep] = duree;             // Enregistre la mesure.
                    tailleCompressee = code.pairCount;            // Memorise la taille.
                    if (decodee.pixelCount != code.binaryCount || memcmp(decodee.pixels, code.binary, code.binaryCount) != 0) fatal("Erreur reconstruction OpenMP"); // Compare.
                    size_t tailleReference = 0;                   // Prepare la taille de reference.
                    unsigned char *referencePairs = compress_seq(code.binary, code.binaryCount, &tailleReference); // Compresse en sequentiel.
                    if (tailleReference != code.pairCount || memcmp(referencePairs, code.pairs, tailleReference) != 0) fatal("Flux RLE OpenMP non canonique"); // Compare les flux.
                    free(referencePairs);                         // Libere la reference.
                    free_image(&decodee);                         // Libere l'image decodee.
                    free_rle(&code);                              // Libere le resultat RLE.
                }                                                 // Fin des mesures.
                Timing mesureRLE = measure(temps, cfg.repetitions); // Calcule les statistiques.
                double speedup = mesureRLE.mean > 0.0 ? base / mesureRLE.mean : 0.0; // Calcule le speedup.
                double efficacite = t > 0 ? speedup / t : 0.0;    // Calcule l'efficacite.
                printf("RLE OpenMP %dx%d | threads=%d | schedule=%s | bloc_lignes=%d | compresse=%zu octets | temps=%.6f s | ecart-type=%.6f s | speedup=%.6f | efficacite=%.6f | reconstruction + flux identique: PASS\n", // Format des mesures.
                       tailleImage, tailleImage, t, dynamique ? "dynamic" : "static", // Taille, threads et schedule.
                       cfg.blockRows, tailleCompressee, mesureRLE.mean, mesureRLE.stddev, // Bloc, taille et temps.
                       speedup, efficacite);                      // Affiche les mesures.
                free(temps);                                      // Libere les temps.
            }                                                     // Fin des ordonnancements.
        }                                                         // Fin des threads.
        free_image(&originale);                                   // Libere l'image.
    }                                                             // Fin des tailles d'image.
    int *ids = xmalloc((size_t)reference.robotCount * sizeof(int)); // Alloue les identifiants arrives.
    int nombreIds = 0;                                            // Compteur d'arrives.
    for (int i = 0; i < reference.robotCount; ++i) {              // Parcourt les robots.
        if (reference.robots[i].state == ARRIVE) ids[nombreIds++] = reference.robots[i].id; // Conserve l'identifiant.
    }                                                             // Fin du parcours.
    for (int threadIndex = 0; threadIndex < threadCount; ++threadIndex) { // Parcourt les threads.
        int t = threads[threadIndex];                             // Recupere le thread.
        for (int dynamique = 0; dynamique <= 1; ++dynamique) {    // Teste les deux ordonnancements.
            double *tempsIntegration = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps.
            ByteBuffer *resultats = xmalloc((size_t)nombreIds * sizeof(ByteBuffer)); // Alloue les resultats.
            memset(resultats, 0, (size_t)nombreIds * sizeof(ByteBuffer)); // Initialise les resultats.
            for (int rep = -1; rep < cfg.repetitions; ++rep) {    // Fait un warm-up puis les mesures.
                for (int i = 0; i < nombreIds; ++i) {             // Libere les resultats precedents.
                    free(resultats[i].data);                      // Libere les donnees.
                    resultats[i].data = NULL;                     // Evite un pointeur invalide.
                    resultats[i].size = 0;                        // Remet la taille a zero.
                }                                                 // Fin de la liberation.
                double debut = now_seconds();                     // Demarre le chronometre.
#ifdef _OPENMP                                                     // Si OpenMP est disponible.
                if (dynamique) {                                  // Si l'ordonnancement dynamique est choisi.
#pragma omp parallel for num_threads(t) schedule(dynamic, 1)      // Parallelise les images en dynamique.
                    for (int i = 0; i < nombreIds; ++i) {         // Parcourt les images.
                        Image im = make_image(128, 128, cfg.seed + (unsigned int)ids[i]); // Cree l'image.
                        threshold_image(&im, cfg.threshold);      // Applique le seuil.
                        resultats[i].data = compress_seq(im.pixels, im.pixelCount, &resultats[i].size); // Compresse.
                        free_image(&im);                          // Libere l'image.
                    }                                             // Fin des images.
                } else {                                          // Sinon l'ordonnancement statique est choisi.
#pragma omp parallel for num_threads(t) schedule(static)          // Parallelise les images en statique.
                    for (int i = 0; i < nombreIds; ++i) {         // Parcourt les images.
                        Image im = make_image(128, 128, cfg.seed + (unsigned int)ids[i]); // Cree l'image.
                        threshold_image(&im, cfg.threshold);      // Applique le seuil.
                        resultats[i].data = compress_seq(im.pixels, im.pixelCount, &resultats[i].size); // Compresse.
                        free_image(&im);                          // Libere l'image.
                    }                                             // Fin des images.
                }                                                 // Fin du choix d'ordonnancement.
#else                                                              // Sans OpenMP.
                (void)t;                                          // Evite un avertissement.
                (void)dynamique;                                  // Evite un avertissement.
                for (int i = 0; i < nombreIds; ++i) {             // Parcourt les images.
                    Image im = make_image(128, 128, cfg.seed + (unsigned int)ids[i]); // Cree l'image.
                    threshold_image(&im, cfg.threshold);          // Applique le seuil.
                    resultats[i].data = compress_seq(im.pixels, im.pixelCount, &resultats[i].size); // Compresse.
                    free_image(&im);                              // Libere l'image.
                }                                                 // Fin des images.
#endif                                                             // Fin du bloc OpenMP.
                double duree = now_seconds() - debut;             // Arrete le chronometre.
                if (rep >= 0) tempsIntegration[rep] = duree;      // Enregistre la mesure.
                for (int i = 0; i < nombreIds; ++i) {             // Valide chaque image.
                    Image attendue = make_image(128, 128, cfg.seed + (unsigned int)ids[i]); // Recree l'image.
                    threshold_image(&attendue, cfg.threshold);    // Applique le seuil.
                    unsigned char *decodee = NULL;                // Prepare la sortie.
                    size_t tailleDecodee = 0;                     // Prepare sa taille.
                    if (!decompress_seq(resultats[i].data, resultats[i].size, &decodee, &tailleDecodee)) fatal("Erreur integration"); // Decompresse.
                    if (tailleDecodee != attendue.pixelCount || memcmp(decodee, attendue.pixels, attendue.pixelCount) != 0) fatal("Erreur integration"); // Compare.
                    free(decodee);                                // Libere la sortie.
                    free_image(&attendue);                        // Libere l'image attendue.
                }                                                 // Fin de la validation.
            }                                                     // Fin des executions.
            for (int i = 0; i < nombreIds; ++i) free(resultats[i].data); // Libere les resultats.
            free(resultats);                                      // Libere le tableau.
            Timing integration = measure(tempsIntegration, cfg.repetitions); // Calcule les statistiques.
            printf("Integration threads=%d | schedule=%s | images=%d | temps moyen=%.6f s | ecart-type=%.6f s | repetitions=%d | verification: PASS\n", // Format du resultat.
                   t, dynamique ? "dynamic" : "static", nombreIds, // Threads, schedule et images.
                   integration.mean, integration.stddev, cfg.repetitions); // Affiche le resultat.
            free(tempsIntegration);                               // Libere les temps.
        }                                                         // Fin des ordonnancements.
    }                                                             // Fin des threads.
    free(ids);                                                    // Libere les identifiants.
    free(tempsSeq);                                               // Libere les temps sequentiels.
    free_robot_result(&reference);                                // Libere la reference.
    printf("===== FIN OPENMP =====\n");                           // Affiche la fin.
    return 0;                                                     // Termine correctement.
}                                                                 // Fin de main.
