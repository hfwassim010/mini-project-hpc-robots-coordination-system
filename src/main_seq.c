#include "common.h"                                               // Utilise les fonctions du projet.
#include <stdio.h>                                                // Fournit printf et fopen.
#include <stdlib.h>                                               // Fournit malloc et free.
#include <string.h>                                               // Fournit memcpy et memset.

static void afficher_bilan(const RobotResult *result) {            // Affiche le bilan des robots.
    int arrives = 0;                                              // Compteur de robots arrives.
    int bloques = 0;                                              // Compteur de robots bloques.
    int enRoute = 0;                                              // Compteur de robots en route.
    for (int i = 0; i < result->robotCount; ++i) {                // Parcourt les robots.
        if (result->robots[i].state == ARRIVE) ++arrives;         // Compte les arrives.
        else if (result->robots[i].state == BLOQUE) ++bloques;    // Compte les bloques.
        else ++enRoute;                                           // Compte les autres.
    }                                                             // Fin du parcours.
    printf("Robots: %d | Arrives: %d | Bloques: %d | En route: %d | Iterations: %d\n", // Format du bilan.
           result->robotCount, arrives, bloques, enRoute, result->iterations); // Affiche le bilan.
}                                                                 // Fin de afficher_bilan.

static void tester_rle(void) {                                    // Teste les limites du RLE.
    const int longueurs[] = {0, 1, 2, 254, 255, 256, 510, 511, 1024}; // Liste des longueurs a tester.
    int nombre = (int)(sizeof(longueurs) / sizeof(longueurs[0]));  // Calcule le nombre de tests.
    for (int i = 0; i < nombre; ++i) {                            // Parcourt les tests.
        int n = longueurs[i];                                     // Recupere la longueur.
        unsigned char *entree = xmalloc((size_t)n);               // Alloue l'entree.
        memset(entree, 7, (size_t)n);                             // Remplit avec une valeur constante.
        size_t compressee = 0;                                    // Prepare la taille compressee.
        unsigned char *pairs = compress_seq(entree, (size_t)n, &compressee); // Compresse.
        unsigned char *sortie = NULL;                             // Prepare la sortie.
        size_t tailleSortie = 0;                                  // Prepare sa taille.
        if (!decompress_seq(pairs, compressee, &sortie, &tailleSortie)) fatal("Echec decompression RLE"); // Decompresse.
        if (tailleSortie != (size_t)n || memcmp(entree, sortie, (size_t)n) != 0) fatal("Echec test RLE"); // Compare.
        free(entree);                                             // Libere l'entree.
        free(pairs);                                              // Libere le flux.
        free(sortie);                                             // Libere la sortie.
    }                                                             // Fin des tests.
    printf("Tests RLE (0, 1, 254, 255, 256, 510, 511, 1024): PASS\n"); // Affiche le succes.
}                                                                 // Fin de tester_rle.

static void tester_pgm(const Config *cfg) {                       // Teste la lecture et l'ecriture PGM.
    Image exemple = make_image(16, 12, cfg->seed);                // Cree une petite image.
    write_pgm(&exemple, "data/test_seq.pgm");                     // Ecrit l'image P5.
    Image relue = read_pgm("data/test_seq.pgm");                  // Relit l'image P5.
    if (!same_image(&exemple, &relue)) fatal("Erreur PGM P5");    // Verifie l'egalite P5.
    remove("data/test_seq.pgm");                                  // Supprime le fichier temporaire.
    free_image(&exemple);                                         // Libere l'image d'origine.
    free_image(&relue);                                           // Libere l'image relue.
    FILE *p2 = fopen("data/test_p2.pgm", "w");                    // Cree un fichier P2.
    if (p2 == NULL) fatal("Impossible de creer le PGM P2");       // Verifie l'ouverture.
    fprintf(p2, "P2\n# commentaire\n4 2\n15\n0 1 7 15\n15 7 1 0\n"); // Ecrit un PGM ASCII.
    fclose(p2);                                                   // Ferme le fichier.
    Image lueP2 = read_pgm("data/test_p2.pgm");                   // Relit le PGM P2.
    if (lueP2.pixelCount != 8 || lueP2.pixels[3] != 255) fatal("Erreur PGM P2"); // Verifie la lecture.
    remove("data/test_p2.pgm");                                   // Supprime le fichier temporaire.
    free_image(&lueP2);                                           // Libere l'image P2.
    printf("Tests lecture/ecriture PGM P2/P5: PASS\n");           // Affiche le succes.
}                                                                 // Fin de tester_pgm.

int main(int argc, char **argv) {                                 // Point d'entree du programme sequentiel.
    const char *chemin = argc > 1 ? argv[1] : "data/config.txt";  // Choisit le fichier de configuration.
    Config cfg;                                                   // Prepare la configuration.
    read_config(chemin, &cfg);                                    // Lit la configuration.
    printf("\n===== VERSION SEQUENTIELLE =====\nConfiguration: %s\n", chemin); // Affiche l'en-tete.
    double *tempsRobots = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps robots.
    RobotResult robots;                                           // Prepare le resultat des robots.
    memset(&robots, 0, sizeof(robots));                           // Initialise le resultat.
    for (int rep = -1; rep < cfg.repetitions; ++rep) {            // Fait un warm-up puis les mesures.
        free_robot_result(&robots);                               // Libere le resultat precedent.
        double debut = now_seconds();                             // Demarre le chronometre.
        robots = simulate_robots(&cfg, 1, 0);                     // Simule les robots en sequentiel.
        double duree = now_seconds() - debut;                     // Arrete le chronometre.
        if (rep >= 0) tempsRobots[rep] = duree;                   // Enregistre une mesure reelle.
    }                                                             // Fin des executions.
    if (!verifier_grille(&robots, cfg.N)) fatal("Collision ou incoherence de la grille"); // Verifie la grille.
    printf("Verification des collisions et de la grille: PASS\n"); // Affiche le succes.
    afficher_bilan(&robots);                                      // Affiche le bilan.
    Timing temps = measure(tempsRobots, cfg.repetitions);         // Calcule moyenne et ecart-type.
    printf("Temps robots seq: %.6f s +/- %.6f s (%d repetitions)\n", // Format du temps.
           temps.mean, temps.stddev, cfg.repetitions);            // Affiche le temps.
    if (cfg.display && cfg.N <= 40) show_grid(&robots, cfg.N);    // Affiche la grille si demande.
    int captures = 0;                                             // Compteur d'images traitees.
    for (int i = 0; i < robots.robotCount; ++i) {                 // Parcourt les robots.
        if (robots.robots[i].state != ARRIVE) continue;           // Traite seulement les arrives.
        Image image = make_image(128, 128, cfg.seed + (unsigned int)robots.robots[i].id); // Cree l'image.
        threshold_image(&image, cfg.threshold);                   // Applique le seuil.
        size_t taille = 0;                                        // Prepare la taille compressee.
        unsigned char *compressee = compress_seq(image.pixels, image.pixelCount, &taille); // Compresse.
        unsigned char *decodee = NULL;                            // Prepare l'image decodee.
        size_t tailleDecodee = 0;                                 // Prepare sa taille.
        if (!decompress_seq(compressee, taille, &decodee, &tailleDecodee)) fatal("Erreur integration"); // Decompresse.
        if (tailleDecodee != image.pixelCount || memcmp(decodee, image.pixels, image.pixelCount) != 0) fatal("Erreur integration"); // Compare.
        printf("Robot %d image 128x128: %zu octets, PASS\n", robots.robots[i].id, taille); // Affiche le resultat.
        ++captures;                                               // Compte l'image.
        free(compressee);                                         // Libere le flux.
        free(decodee);                                            // Libere l'image decodee.
        free_image(&image);                                       // Libere l'image.
    }                                                             // Fin de l'integration.
    printf("Integration sequentielle: %d images traitees\n", captures); // Affiche le bilan.
    tester_rle();                                                 // Lance les tests RLE.
    for (int index = 0; index < cfg.imageSizeCount; ++index) {    // Parcourt les tailles d'image.
        int tailleImage = cfg.imageSizes[index];                  // Recupere la taille.
        Image originale = make_image(tailleImage, tailleImage, cfg.seed); // Cree l'image.
        double *tempsImage = xmalloc((size_t)cfg.repetitions * sizeof(double)); // Alloue les temps.
        unsigned char *compressee = NULL;                         // Prepare le dernier flux.
        size_t tailleCompressee = 0;                              // Prepare sa taille.
        for (int rep = -1; rep < cfg.repetitions; ++rep) {        // Fait un warm-up puis les mesures.
            free(compressee);                                     // Libere le flux precedent.
            Image binaire = originale;                            // Copie la structure de l'image.
            binaire.pixels = xmalloc(originale.pixelCount);       // Alloue les pixels de travail.
            memcpy(binaire.pixels, originale.pixels, originale.pixelCount); // Copie les pixels.
            double debut = now_seconds();                         // Demarre le chronometre.
            threshold_image(&binaire, cfg.threshold);             // Applique le seuil.
            compressee = compress_seq(binaire.pixels, binaire.pixelCount, &tailleCompressee); // Compresse.
            unsigned char *decodee = NULL;                        // Prepare la sortie.
            size_t tailleDecodee = 0;                             // Prepare sa taille.
            if (!decompress_seq(compressee, tailleCompressee, &decodee, &tailleDecodee)) fatal("Echec decompression"); // Decompresse.
            double duree = now_seconds() - debut;                 // Arrete le chronometre.
            if (rep >= 0) tempsImage[rep] = duree;                // Enregistre la mesure.
            if (tailleDecodee != binaire.pixelCount || memcmp(decodee, binaire.pixels, binaire.pixelCount) != 0) fatal("Echec verification RLE"); // Compare.
            free(decodee);                                        // Libere la sortie.
            free_image(&binaire);                                 // Libere l'image de travail.
        }                                                         // Fin des executions.
        Timing mesureImage = measure(tempsImage, cfg.repetitions); // Calcule les statistiques.
        double ratio = (double)originale.pixelCount / (double)(tailleCompressee == 0 ? 1 : tailleCompressee); // Calcule le ratio.
        printf("RLE seq %dx%d | original=%zu octets | compresse=%zu octets | ratio=%.2f | temps=%.6f s +/- %.6f s | PASS\n", // Format des mesures.
               tailleImage, tailleImage, originale.pixelCount, tailleCompressee, // Taille et octets.
               ratio, mesureImage.mean, mesureImage.stddev);       // Affiche les mesures.
        free(compressee);                                         // Libere le flux.
        free(tempsImage);                                         // Libere les temps.
        free_image(&originale);                                   // Libere l'image.
    }                                                             // Fin des tailles d'image.
    tester_pgm(&cfg);                                             // Lance les tests PGM.
    free(tempsRobots);                                            // Libere les temps robots.
    free_robot_result(&robots);                                   // Libere le resultat des robots.
    printf("===== FIN SEQUENTIEL =====\n");                       // Affiche la fin.
    return 0;                                                     // Termine correctement.
}                                                                 // Fin de main.
