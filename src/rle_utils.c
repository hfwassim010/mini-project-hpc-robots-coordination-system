#define _POSIX_C_SOURCE 199309L                                   // Active clock_gettime sous Linux.
#include "common.h"                                               // Utilise les structures et prototypes communs.
#include <stdio.h>                                                // Fournit FILE, fopen, fprintf, fread.
#include <stdlib.h>                                               // Fournit malloc, free, exit, strtol.
#include <string.h>                                               // Fournit strlen, strcmp, memcpy, memset.
#include <stdint.h>                                               // Fournit uint32_t pour make_image.
#include <ctype.h>                                                // Fournit isspace pour le parsing PGM.
#include <math.h>                                                 // Fournit sqrt pour les mesures.
#include <time.h>                                                 // Fournit clock_gettime.
#include <limits.h>                                               // Fournit INT_MAX.
#ifdef _OPENMP                                                     // Si OpenMP est active.
#include <omp.h>                                                  // Fournit omp_get_wtime.
#endif                                                             // Fin du bloc OpenMP.

void fatal(const char *message) {                                 // Arrete le programme avec un message clair.
    fprintf(stderr, "ERREUR: %s\n", message);                     // Ecrit le message sur la sortie d'erreur.
#ifdef USE_MPI                                                     // Si le programme est compile avec MPI.
    MPI_Abort(MPI_COMM_WORLD, 1);                                  // Demande a tous les rangs de s'arreter.
#endif                                                             // Fin du bloc MPI.
    exit(1);                                                      // Termine le processus avec un code d'erreur.
}                                                                 // Fin de fatal.

void *xmalloc(size_t size) {                                      // Alloue de la memoire avec verification.
    void *pointer = malloc(size == 0 ? 1 : size);                 // Alloue au moins un octet.
    if (pointer == NULL) fatal("Memoire insuffisante");           // Arrete si l'allocation echoue.
    return pointer;                                               // Retourne le pointeur alloue.
}                                                                 // Fin de xmalloc.

static char *trim(char *text) {                                   // Supprime les espaces autour d'un texte.
    while (*text != '\0' && isspace((unsigned char)*text)) ++text; // Saute les espaces au debut.
    char *end = text + strlen(text);                              // Place la fin du texte.
    while (end > text && isspace((unsigned char)end[-1])) --end;  // Recule sur les espaces de fin.
    *end = '\0';                                                  // Termine la chaine proprement.
    return text;                                                  // Retourne le debut du texte.
}                                                                 // Fin de trim.

static void parse_int_list(const char *text, int *values, int *count) { // Lit une liste separee par des virgules.
    *count = 0;                                                   // Initialise le nombre de valeurs.
    const char *position = text;                                  // Place le curseur au debut.
    while (*position != '\0' && *count < MAX_LIST) {              // Parcourt le texte.
        char *end = NULL;                                         // Prepare la fin du nombre.
        long value = strtol(position, &end, 10);                  // Lit un entier.
        if (end == position) break;                               // Arrete si aucun nombre n'est lu.
        if (value > 0) values[(*count)++] = (int)value;           // Conserve seulement les valeurs positives.
        position = end;                                           // Avance apres le nombre.
        if (*position == ',') ++position;                         // Saute la virgule.
    }                                                             // Fin du parcours.
}                                                                 // Fin de parse_int_list.

Config default_config(void) {                                     // Construit la configuration par defaut.
    Config cfg;                                                   // Declare la configuration.
    memset(&cfg, 0, sizeof(cfg));                                 // Initialise tous les champs a zero.
    cfg.N = 20;                                                   // Taille de grille par defaut.
    cfg.robotCount = 5;                                           // Cinq robots par defaut.
    cfg.iterations = 50;                                          // Cinquante iterations par defaut.
    cfg.obstacles = 15;                                           // Quinze obstacles par defaut.
    cfg.blockLimit = 5;                                           // Seuil de blocage par defaut.
    cfg.seed = 42;                                                // Graine par defaut.
    cfg.display = 1;                                              // Affichage active par defaut.
    cfg.threshold = 127;                                          // Seuil noir/blanc par defaut.
    cfg.repetitions = 5;                                          // Cinq repetitions par defaut.
    cfg.blockRows = 16;                                           // Seize lignes par bloc RLE.
    cfg.threads[0] = 1; cfg.threads[1] = 2; cfg.threads[2] = 4; cfg.threads[3] = 8; // Liste des threads.
    cfg.threadCount = 4;                                          // Quatre valeurs de threads.
    cfg.processes[0] = 1; cfg.processes[1] = 2; cfg.processes[2] = 4; cfg.processes[3] = 8; // Liste MPI informative.
    cfg.processCount = 4;                                         // Quatre valeurs de processus.
    cfg.imageSizes[0] = 512; cfg.imageSizes[1] = 1024;            // Deux tailles d'image par defaut.
    cfg.imageSizeCount = 2;                                       // Deux tailles d'image.
    return cfg;                                                   // Retourne la configuration.
}                                                                 // Fin de default_config.

void read_config(const char *path, Config *cfg) {                 // Lit le fichier de configuration.
    *cfg = default_config();                                      // Part des valeurs par defaut.
    FILE *file = fopen(path, "r");                                // Ouvre le fichier en lecture.
    if (file == NULL) fatal("Fichier de configuration introuvable"); // Verifie l'ouverture.
    char line[512];                                               // Tampon pour une ligne.
    while (fgets(line, sizeof(line), file) != NULL) {             // Parcourt les lignes.
        char *comment = strchr(line, '#');                        // Cherche un commentaire.
        if (comment != NULL) *comment = '\0';                     // Supprime le commentaire.
        char *equal = strchr(line, '=');                          // Cherche le signe egal.
        if (equal == NULL) continue;                              // Ignore une ligne sans egal.
        *equal = '\0';                                            // Separe la cle et la valeur.
        char *key = trim(line);                                   // Nettoie la cle.
        char *value = trim(equal + 1);                            // Nettoie la valeur.
        if (*key == '\0' || *value == '\0') continue;             // Ignore une ligne vide.
        if (strcmp(key, "N") == 0) cfg->N = atoi(value);          // Lit la taille de la grille.
        else if (strcmp(key, "NB_ROBOTS") == 0) cfg->robotCount = atoi(value); // Lit le nombre de robots.
        else if (strcmp(key, "NB_ITERATIONS") == 0) cfg->iterations = atoi(value); // Lit les iterations.
        else if (strcmp(key, "NB_OBSTACLES") == 0) cfg->obstacles = atoi(value); // Lit les obstacles.
        else if (strcmp(key, "SEUIL_BLOCAGE") == 0) cfg->blockLimit = atoi(value); // Lit le seuil de blocage.
        else if (strcmp(key, "GRAINE") == 0) cfg->seed = (unsigned int)strtoul(value, NULL, 10); // Lit la graine.
        else if (strcmp(key, "AFFICHAGE") == 0) cfg->display = (atoi(value) != 0); // Lit l'affichage.
        else if (strcmp(key, "SEUIL") == 0) cfg->threshold = atoi(value); // Lit le seuil noir/blanc.
        else if (strcmp(key, "REPETITIONS") == 0) cfg->repetitions = atoi(value); // Lit les repetitions.
        else if (strcmp(key, "TAILLE_BLOC") == 0) cfg->blockRows = atoi(value); // Lit la taille de bloc.
        else if (strcmp(key, "THREADS") == 0) parse_int_list(value, cfg->threads, &cfg->threadCount); // Lit les threads.
        else if (strcmp(key, "PROCESSUS") == 0) parse_int_list(value, cfg->processes, &cfg->processCount); // Lit les processus.
        else if (strcmp(key, "TAILLES_IMAGES") == 0) parse_int_list(value, cfg->imageSizes, &cfg->imageSizeCount); // Lit les images.
    }                                                             // Fin du parcours des lignes.
    fclose(file);                                                 // Ferme le fichier.
    if (cfg->N < 2 || cfg->N > 10000) fatal("Valeur N invalide"); // Verifie la taille de grille.
    if ((long long)cfg->N * cfg->N > INT_MAX) fatal("Grille trop grande"); // Verifie le debordement.
    if (cfg->robotCount < 1 || cfg->iterations < 1 || cfg->obstacles < 0) fatal("Parametres de simulation invalides"); // Verifie les entiers.
    if (cfg->blockLimit < 0 || cfg->threshold < 0 || cfg->threshold > 255) fatal("Seuils invalides"); // Verifie les seuils.
    if (cfg->repetitions < 1 || cfg->blockRows < 1) fatal("Repetitions ou taille de bloc invalide"); // Verifie les mesures.
    if (cfg->threadCount < 1 || cfg->processCount < 1 || cfg->imageSizeCount < 1) fatal("Listes de configuration vides"); // Verifie les listes.
    if ((long long)cfg->obstacles + 2LL * cfg->robotCount > (long long)cfg->N * cfg->N) fatal("Pas assez de cases libres"); // Verifie la place.
}                                                                 // Fin de read_config.

void show_grid(const RobotResult *result, int n) {                // Affiche la grille dans le terminal.
    for (int y = 0; y < n; ++y) {                                 // Parcourt les lignes.
        for (int x = 0; x < n; ++x) {                             // Parcourt les colonnes.
            int value = result->grid[(size_t)y * n + x];          // Lit la case.
            if (value == -1) printf("## ");                       // Affiche un obstacle.
            else if (value > 0) printf("%d ", value);             // Affiche un robot.
            else printf(".  ");                                   // Affiche une case vide.
        }                                                         // Fin des colonnes.
        printf("\n");                                             // Passe a la ligne suivante.
    }                                                             // Fin des lignes.
}                                                                 // Fin de show_grid.

Image make_image(int width, int height, unsigned int seed) {      // Genere une image de test reproductible.
    if (width < 1 || height < 1) fatal("Dimensions d'image invalides"); // Verifie les dimensions.
    Image image;                                                  // Prepare l'image.
    memset(&image, 0, sizeof(image));                             // Initialise l'image.
    image.width = width;                                          // Memorise la largeur.
    image.height = height;                                        // Memorise la hauteur.
    image.maxValue = 255;                                         // Utilise une valeur maximale de 255.
    image.pixelCount = (size_t)width * height;                    // Calcule le nombre de pixels.
    image.pixels = xmalloc(image.pixelCount);                     // Alloue les pixels.
    for (int y = 0; y < height; ++y) {                            // Parcourt les lignes.
        for (int x = 0; x < width; ++x) {                         // Parcourt les colonnes.
            int tileX = x / 32;                                   // Calcule la colonne de tuile.
            int tileY = y / 24;                                   // Calcule la ligne de tuile.
            int zone = (tileX + tileY + (int)(seed % 7)) % 5;     // Choisit une zone parmi cinq.
            int base = zone == 0 ? 0 : zone == 1 ? 40 : zone == 2 ? 128 : zone == 3 ? 210 : 255; // Choisit la teinte.
            uint32_t tileSeed = (seed == 0 ? 1u : seed) ^         // Initialise la graine de tuile.
                                ((uint32_t)tileX * 73856093u) ^   // Melange la colonne.
                                ((uint32_t)tileY * 19349663u);    // Melange la ligne.
            tileSeed = 1664525u * tileSeed + 1013904223u;         // Applique un generateur lineaire.
            int noise = (int)((tileSeed >> 28) & 7) - 3;          // Calcule un petit bruit.
            int value = base + noise;                             // Ajoute le bruit.
            if (value < 0) value = 0;                             // Borne la valeur minimale.
            if (value > 255) value = 255;                         // Borne la valeur maximale.
            image.pixels[(size_t)y * width + x] = (unsigned char)value; // Ecrit le pixel.
        }                                                         // Fin des colonnes.
    }                                                             // Fin des lignes.
    return image;                                                 // Retourne l'image.
}                                                                 // Fin de make_image.

void free_image(Image *image) {                                   // Libere une image.
    free(image->pixels);                                          // Libere le tableau de pixels.
    image->pixels = NULL;                                         // Evite un pointeur invalide.
    image->pixelCount = 0;                                        // Remet le compteur a zero.
}                                                                 // Fin de free_image.

static int next_token(FILE *file, char *buffer, int size) {       // Lit le prochain mot du fichier PGM.
    int c;                                                        // Stocke le caractere courant.
    for (;;) {                                                    // Saute les espaces et commentaires.
        c = fgetc(file);                                          // Lit un caractere.
        if (c == EOF) return 0;                                   // Arrete a la fin du fichier.
        if (c == '#') {                                           // Si c'est un commentaire.
            while (c != EOF && c != '\n') c = fgetc(file);        // Saute jusqu'a la fin de ligne.
            continue;                                             // Recommence la lecture.
        }                                                         // Fin du test de commentaire.
        if (!isspace((unsigned char)c)) break;                    // Sort si le caractere est utile.
    }                                                             // Fin du saut des espaces.
    int index = 0;                                                // Position dans le tampon.
    while (c != EOF && !isspace((unsigned char)c)) {              // Lit le mot.
        if (index < size - 1) buffer[index++] = (char)c;          // Copie le caractere.
        c = fgetc(file);                                          // Lit le suivant.
    }                                                             // Fin de la lecture du mot.
    buffer[index] = '\0';                                         // Termine le mot.
    if (c == '\r') {                                              // Si la fin est un retour chariot.
        int next = fgetc(file);                                   // Lit le caractere suivant.
        if (next != '\n' && next != EOF) ungetc(next, file);      // Remet le caractere si necessaire.
    }                                                             // Fin du traitement CRLF.
    return 1;                                                     // Signale un mot lu.
}                                                                 // Fin de next_token.

Image read_pgm(const char *path) {                                // Lit une image PGM P2 ou P5.
    FILE *file = fopen(path, "rb");                               // Ouvre le fichier en binaire.
    if (file == NULL) fatal("Impossible d'ouvrir le fichier PGM"); // Verifie l'ouverture.
    char token[64];                                               // Tampon pour les mots.
    if (!next_token(file, token, sizeof(token))) fatal("En-tete PGM incomplet"); // Lit le magic.
    int isP2 = strcmp(token, "P2") == 0;                          // Verifie le format ASCII.
    int isP5 = strcmp(token, "P5") == 0;                          // Verifie le format binaire.
    if (!isP2 && !isP5) fatal("Seuls les formats PGM P2 et P5 sont acceptes"); // Refuse les autres formats.
    if (!next_token(file, token, sizeof(token))) fatal("Largeur PGM manquante"); // Lit la largeur.
    int width = atoi(token);                                      // Convertit la largeur.
    if (!next_token(file, token, sizeof(token))) fatal("Hauteur PGM manquante"); // Lit la hauteur.
    int height = atoi(token);                                     // Convertit la hauteur.
    if (!next_token(file, token, sizeof(token))) fatal("Valeur maximale PGM manquante"); // Lit la valeur max.
    int maxValue = atoi(token);                                   // Convertit la valeur max.
    if (width < 1 || height < 1 || maxValue < 1 || maxValue > 255) fatal("Dimensions ou valeur maximale PGM invalides"); // Verifie l'en-tete.
    Image image;                                                  // Prepare l'image.
    memset(&image, 0, sizeof(image));                             // Initialise l'image.
    image.width = width;                                          // Memorise la largeur.
    image.height = height;                                        // Memorise la hauteur.
    image.maxValue = 255;                                         // Normalise la valeur maximale.
    image.pixelCount = (size_t)width * height;                    // Calcule le nombre de pixels.
    image.pixels = xmalloc(image.pixelCount);                     // Alloue les pixels.
    if (isP2) {                                                   // Si le format est ASCII.
        for (size_t i = 0; i < image.pixelCount; ++i) {           // Parcourt les pixels.
            if (!next_token(file, token, sizeof(token))) fatal("Donnees PGM P2 incompletes"); // Lit une valeur.
            int value = atoi(token);                              // Convertit la valeur.
            if (value < 0 || value > maxValue) fatal("Pixel PGM P2 invalide"); // Verifie la valeur.
            image.pixels[i] = (unsigned char)((value * 255 + maxValue / 2) / maxValue); // Normalise sur 255.
        }                                                         // Fin des pixels P2.
    } else {                                                      // Si le format est binaire.
        size_t readCount = fread(image.pixels, 1, image.pixelCount, file); // Lit les octets.
        if (readCount != image.pixelCount) fatal("Donnees PGM P5 incompletes"); // Verifie la lecture.
        if (maxValue != 255) {                                    // Si la valeur maximale n'est pas 255.
            for (size_t i = 0; i < image.pixelCount; ++i) {       // Parcourt les pixels.
                image.pixels[i] = (unsigned char)((image.pixels[i] * 255 + maxValue / 2) / maxValue); // Normalise.
            }                                                     // Fin de la normalisation.
        }                                                         // Fin du test de valeur maximale.
    }                                                             // Fin du choix P2/P5.
    fclose(file);                                                 // Ferme le fichier.
    return image;                                                 // Retourne l'image.
}                                                                 // Fin de read_pgm.

void write_pgm(const Image *image, const char *path) {            // Ecrit une image PGM P5.
    FILE *file = fopen(path, "wb");                               // Ouvre le fichier en binaire.
    if (file == NULL) fatal("Impossible d'ecrire le fichier PGM"); // Verifie l'ouverture.
    fprintf(file, "P5\n%d %d\n255\n", image->width, image->height); // Ecrit l'en-tete.
    size_t written = fwrite(image->pixels, 1, image->pixelCount, file); // Ecrit les pixels.
    if (written != image->pixelCount) fatal("Ecriture PGM incomplete"); // Verifie l'ecriture.
    fclose(file);                                                 // Ferme le fichier.
}                                                                 // Fin de write_pgm.

void threshold_image(Image *image, int threshold) {               // Convertit les gris en noir/blanc.
    for (size_t i = 0; i < image->pixelCount; ++i) {              // Parcourt les pixels.
        image->pixels[i] = image->pixels[i] >= threshold ? 255 : 0; // Applique le seuil.
    }                                                             // Fin du parcours.
    image->maxValue = 255;                                        // Memorise la valeur maximale.
}                                                                 // Fin de threshold_image.

int same_image(const Image *a, const Image *b) {                  // Compare deux images.
    if (a->width != b->width || a->height != b->height) return 0; // Compare les dimensions.
    if (a->pixelCount != b->pixelCount) return 0;                 // Compare le nombre de pixels.
    return memcmp(a->pixels, b->pixels, a->pixelCount) == 0;      // Compare les octets.
}                                                                 // Fin de same_image.

static unsigned char *compress_range(const unsigned char *input, size_t size, size_t *outSize) { // RLE sur un tableau.
    unsigned char *output = xmalloc(2 * size + 2);                // Alloue le pire cas.
    size_t written = 0;                                           // Position d'ecriture.
    size_t position = 0;                                          // Position de lecture.
    while (position < size) {                                     // Parcourt les pixels.
        unsigned char value = input[position];                    // Lit la valeur courante.
        size_t run = 1;                                           // Compte une premiere repetition.
        while (position + run < size && input[position + run] == value && run < 255) ++run; // Compte la suite.
        output[written++] = value;                                // Ecrit la valeur.
        output[written++] = (unsigned char)run;                   // Ecrit la longueur.
        position += run;                                          // Avance apres la suite.
    }                                                             // Fin du parcours.
    *outSize = written;                                           // Retourne la taille ecrite.
    return output;                                                // Retourne le flux compresse.
}                                                                 // Fin de compress_range.

unsigned char *compress_seq(const unsigned char *input, size_t size, size_t *outSize) { // RLE sequentiel public.
    return compress_range(input, size, outSize);                  // Appelle la fonction de compression.
}                                                                 // Fin de compress_seq.

int decompress_seq(const unsigned char *pairs, size_t pairCount, // Flux RLE a decoder.
                   unsigned char **outData, size_t *outSize) {    // Decompresse un flux RLE.
    if (pairCount % 2 != 0) return 0;                             // Refuse un flux de taille impaire.
    size_t total = 0;                                             // Compte le nombre de pixels.
    for (size_t i = 0; i < pairCount; i += 2) {                   // Parcourt les couples.
        if (pairs[i + 1] == 0) return 0;                          // Refuse une longueur nulle.
        total += pairs[i + 1];                                    // Ajoute la longueur.
    }                                                             // Fin du comptage.
    unsigned char *output = xmalloc(total);                       // Alloue les pixels.
    size_t position = 0;                                          // Position d'ecriture.
    for (size_t i = 0; i < pairCount; i += 2) {                   // Parcourt les couples.
        memset(output + position, pairs[i], pairs[i + 1]);        // Ecrit la suite de pixels.
        position += pairs[i + 1];                                 // Avance dans la sortie.
    }                                                             // Fin de la decompression.
    *outData = output;                                            // Retourne le tableau.
    *outSize = total;                                             // Retourne la taille.
    return 1;                                                     // Signale le succes.
}                                                                 // Fin de decompress_seq.

unsigned char *canonicalize_rle(const unsigned char *pairs, size_t pairCount, size_t *outSize) { // Rend le flux canonique.
    if (pairCount % 2 != 0) fatal("Flux RLE de taille impaire");  // Verifie la taille du flux.
    unsigned char *output = xmalloc(pairCount);                   // Alloue la taille maximale.
    size_t readPosition = 0;                                      // Position de lecture.
    size_t writePosition = 0;                                     // Position d'ecriture.
    while (readPosition < pairCount) {                            // Parcourt les couples.
        unsigned char value = pairs[readPosition];                // Lit la valeur de la suite.
        size_t total = 0;                                         // Compte la longueur totale.
        while (readPosition < pairCount && pairs[readPosition] == value) { // Regroupe les memes valeurs.
            unsigned char length = pairs[readPosition + 1];       // Lit la longueur.
            if (length == 0) fatal("Longueur RLE nulle");         // Refuse une longueur nulle.
            total += length;                                      // Ajoute la longueur.
            readPosition += 2;                                    // Avance de deux octets.
        }                                                         // Fin du regroupement.
        while (total > 0) {                                       // Redecoupe en morceaux de 255.
            unsigned char chunk = total > 255 ? 255 : (unsigned char)total; // Choisit la longueur.
            output[writePosition++] = value;                      // Ecrit la valeur.
            output[writePosition++] = chunk;                      // Ecrit la longueur.
            total -= chunk;                                       // Retire la longueur ecrite.
        }                                                         // Fin du redecoupage.
    }                                                             // Fin du parcours.
    *outSize = writePosition;                                     // Retourne la taille canonique.
    return output;                                                // Retourne le flux canonique.
}                                                                 // Fin de canonicalize_rle.

void compress_openmp(const Image *image, int threshold, int threads, // Image et threads.
                     int dynamicSchedule, int blockRows, RLEImage *out) { // Compression RLE OpenMP.
    if (image->width < 1 || image->height < 1 || image->pixelCount != (size_t)image->width * image->height || blockRows < 1) fatal("Image ou bloc invalide"); // Verifie les parametres.
    if (threads < 1) threads = 1;                                 // Corrige un nombre de threads invalide.
    memset(out, 0, sizeof(*out));                                 // Initialise la sortie.
    unsigned char *binary = xmalloc(image->pixelCount);           // Alloue l'image binaire.
    memcpy(binary, image->pixels, image->pixelCount);             // Copie l'image originale.
#ifdef _OPENMP                                                     // Si OpenMP est disponible.
#pragma omp parallel for num_threads(threads) schedule(static) if(threads > 1) // Parallelise le seuillage.
#endif                                                             // Fin de la directive OpenMP.
    for (size_t i = 0; i < image->pixelCount; ++i) {              // Parcourt les pixels.
        binary[i] = binary[i] >= threshold ? 255 : 0;             // Applique le seuil.
    }                                                             // Fin du seuillage.
    int blockCount = (image->height + blockRows - 1) / blockRows; // Calcule le nombre de blocs.
    unsigned char **blocks = xmalloc((size_t)blockCount * sizeof(unsigned char *)); // Alloue les blocs.
    size_t *sizes = xmalloc((size_t)blockCount * sizeof(size_t)); // Alloue les tailles.
    if (dynamicSchedule) {                                        // Si l'ordonnancement dynamique est choisi.
#ifdef _OPENMP                                                     // Si OpenMP est disponible.
#pragma omp parallel for num_threads(threads) schedule(dynamic, 1) // Parallelise les blocs en dynamique.
#endif                                                             // Fin de la directive OpenMP.
        for (int block = 0; block < blockCount; ++block) {        // Parcourt les blocs.
            int firstRow = block * blockRows;                     // Calcule la premiere ligne.
            int lastRow = firstRow + blockRows;                   // Calcule la derniere ligne.
            if (lastRow > image->height) lastRow = image->height; // Borne la derniere ligne.
            size_t firstPixel = (size_t)firstRow * image->width;  // Calcule le premier pixel.
            size_t lastPixel = (size_t)lastRow * image->width;    // Calcule le dernier pixel.
            blocks[block] = compress_range(binary + firstPixel, lastPixel - firstPixel, &sizes[block]); // Compresse le bloc.
        }                                                         // Fin des blocs.
    } else {                                                      // Sinon l'ordonnancement statique est utilise.
#ifdef _OPENMP                                                     // Si OpenMP est disponible.
#pragma omp parallel for num_threads(threads) schedule(static)    // Parallelise les blocs en statique.
#endif                                                             // Fin de la directive OpenMP.
        for (int block = 0; block < blockCount; ++block) {        // Parcourt les blocs.
            int firstRow = block * blockRows;                     // Calcule la premiere ligne.
            int lastRow = firstRow + blockRows;                   // Calcule la derniere ligne.
            if (lastRow > image->height) lastRow = image->height; // Borne la derniere ligne.
            size_t firstPixel = (size_t)firstRow * image->width;  // Calcule le premier pixel.
            size_t lastPixel = (size_t)lastRow * image->width;    // Calcule le dernier pixel.
            blocks[block] = compress_range(binary + firstPixel, lastPixel - firstPixel, &sizes[block]); // Compresse le bloc.
        }                                                         // Fin des blocs.
    }                                                             // Fin du choix d'ordonnancement.
    size_t total = 0;                                             // Compte la taille concatenee.
    for (int block = 0; block < blockCount; ++block) total += sizes[block]; // Additionne les tailles.
    unsigned char *pairs = xmalloc(total);                        // Alloue le flux concatene.
    size_t position = 0;                                          // Position d'ecriture.
    for (int block = 0; block < blockCount; ++block) {            // Parcourt les blocs.
        if (sizes[block] > 0) memcpy(pairs + position, blocks[block], sizes[block]); // Copie le bloc.
        position += sizes[block];                                 // Avance dans le flux.
        free(blocks[block]);                                      // Libere le bloc.
    }                                                             // Fin de la concatenation.
    free(blocks);                                                 // Libere le tableau de blocs.
    free(sizes);                                                  // Libere les tailles.
    size_t canonicalSize = 0;                                     // Prepare la taille canonique.
    unsigned char *canonical = canonicalize_rle(pairs, total, &canonicalSize); // Fusionne les frontieres.
    free(pairs);                                                  // Libere le flux non canonique.
    out->width = image->width;                                    // Memorise la largeur.
    out->height = image->height;                                  // Memorise la hauteur.
    out->pairs = canonical;                                       // Memorise le flux canonique.
    out->pairCount = canonicalSize;                               // Memorise la taille du flux.
    out->binary = binary;                                         // Memorise l'image binaire.
    out->binaryCount = image->pixelCount;                         // Memorise le nombre de pixels binaires.
}                                                                 // Fin de compress_openmp.

int decompress_openmp(const RLEImage *encoded, int threads, Image *out) { // Decompression RLE OpenMP.
    if (encoded->width < 1 || encoded->height < 1 || encoded->pairCount % 2 != 0) return 0; // Verifie le flux.
    if (threads < 1) threads = 1;                                 // Corrige un nombre de threads invalide.
    size_t runCount = encoded->pairCount / 2;                     // Compte les suites.
    size_t *offsets = xmalloc((runCount + 1) * sizeof(size_t));   // Alloue les positions de sortie.
    offsets[0] = 0;                                               // La premiere suite commence a zero.
    for (size_t i = 0; i < runCount; ++i) {                       // Parcourt les suites.
        unsigned char length = encoded->pairs[2 * i + 1];         // Lit la longueur.
        if (length == 0) { free(offsets); return 0; }             // Refuse une longueur nulle.
        offsets[i + 1] = offsets[i] + length;                     // Calcule la position suivante.
    }                                                             // Fin du calcul des positions.
    size_t total = offsets[runCount];                             // Recupere la taille totale.
    unsigned char *pixels = xmalloc(total);                       // Alloue l'image decodee.
#ifdef _OPENMP                                                     // Si OpenMP est disponible.
#pragma omp parallel for num_threads(threads) schedule(static)    // Parallelise l'ecriture des suites.
#endif                                                             // Fin de la directive OpenMP.
    for (long long i = 0; i < (long long)runCount; ++i) {         // Parcourt les suites.
        size_t start = offsets[(size_t)i];                        // Position de depart.
        size_t length = offsets[(size_t)i + 1] - start;           // Longueur de la suite.
        memset(pixels + start, encoded->pairs[2 * (size_t)i], length); // Ecrit la suite.
    }                                                             // Fin de l'ecriture des suites.
    free(offsets);                                                // Libere les positions.
    if (total != (size_t)encoded->width * encoded->height) {      // Verifie la taille decodee.
        free(pixels);                                             // Libere l'image incorrecte.
        return 0;                                                 // Signale l'echec.
    }                                                             // Fin du test de taille.
    memset(out, 0, sizeof(*out));                                 // Initialise l'image.
    out->width = encoded->width;                                  // Memorise la largeur.
    out->height = encoded->height;                                // Memorise la hauteur.
    out->maxValue = 255;                                          // Memorise la valeur maximale.
    out->pixels = pixels;                                         // Memorise les pixels.
    out->pixelCount = total;                                      // Memorise le nombre de pixels.
    return 1;                                                     // Signale le succes.
}                                                                 // Fin de decompress_openmp.

int decompress_rle(const RLEImage *encoded, Image *out) {         // Decompression RLE simple.
    unsigned char *pixels = NULL;                                 // Prepare le tableau de pixels.
    size_t size = 0;                                              // Prepare la taille.
    if (!decompress_seq(encoded->pairs, encoded->pairCount, &pixels, &size)) return 0; // Decompresse.
    size_t expected = (size_t)encoded->width * encoded->height;   // Calcule la taille attendue.
    if (size != expected) { free(pixels); return 0; }             // Verifie la taille.
    memset(out, 0, sizeof(*out));                                 // Initialise l'image.
    out->width = encoded->width;                                  // Memorise la largeur.
    out->height = encoded->height;                                // Memorise la hauteur.
    out->maxValue = 255;                                          // Memorise la valeur maximale.
    out->pixels = pixels;                                         // Memorise les pixels.
    out->pixelCount = size;                                       // Memorise le nombre de pixels.
    return 1;                                                     // Signale le succes.
}                                                                 // Fin de decompress_rle.

void free_rle(RLEImage *rle) {                                    // Libere une structure RLEImage.
    free(rle->pairs);                                             // Libere le flux compresse.
    free(rle->binary);                                            // Libere l'image binaire.
    rle->pairs = NULL;                                            // Evite un pointeur invalide.
    rle->binary = NULL;                                           // Evite un pointeur invalide.
    rle->pairCount = 0;                                           // Remet la taille a zero.
    rle->binaryCount = 0;                                         // Remet le compteur a zero.
}                                                                 // Fin de free_rle.

Timing measure(const double *values, int count) {                 // Calcule moyenne et ecart-type.
    Timing timing;                                                // Prepare le resultat.
    timing.mean = 0.0;                                            // Initialise la moyenne.
    timing.stddev = 0.0;                                          // Initialise l'ecart-type.
    if (count <= 0) return timing;                                // Evite une division par zero.
    for (int i = 0; i < count; ++i) timing.mean += values[i];     // Additionne les temps.
    timing.mean /= count;                                         // Calcule la moyenne.
    for (int i = 0; i < count; ++i) {                             // Parcourt les temps.
        double difference = values[i] - timing.mean;              // Calcule l'ecart a la moyenne.
        timing.stddev += difference * difference;                 // Ajoute le carre de l'ecart.
    }                                                             // Fin du calcul de variance.
    timing.stddev = sqrt(timing.stddev / count);                  // Calcule l'ecart-type.
    return timing;                                                // Retourne le resultat.
}                                                                 // Fin de measure.

double now_seconds(void) {                                        // Retourne le temps courant.
#ifdef _OPENMP                                                     // Si OpenMP est disponible.
    return omp_get_wtime();                                       // Utilise l'horloge OpenMP.
#else                                                              // Sinon.
    struct timespec timeValue;                                    // Prepare une structure de temps.
    clock_gettime(CLOCK_MONOTONIC, &timeValue);                   // Lit l'horloge monotone.
    return (double)timeValue.tv_sec + (double)timeValue.tv_nsec / 1e9; // Convertit en secondes.
#endif                                                             // Fin du choix d'horloge.
}                                                                 // Fin de now_seconds.

#ifdef USE_MPI                                                     // Debut des fonctions MPI.
static void split_counts(int total, int processes, int unit, int *counts, int *displacements) { // Repartit un total.
    int units = total / unit;                                     // Compte les unites completes.
    int base = units / processes;                                 // Calcule la part de base.
    int extra = units % processes;                                // Calcule le reste.
    int offset = 0;                                               // Position de depart.
    for (int rank = 0; rank < processes; ++rank) {                // Parcourt les processus.
        counts[rank] = (base + (rank < extra ? 1 : 0)) * unit;    // Calcule le nombre d'elements.
        displacements[rank] = offset;                             // Memorise la position.
        offset += counts[rank];                                   // Avance dans le total.
    }                                                             // Fin du parcours.
}                                                                 // Fin de split_counts.

void compress_mpi(const Image *image, int threshold, int rank, int processes, // Image et processus.
                  MPI_Comm comm, RLEImage *out) {                 // Compression RLE distribuee.
    int dimensions[2] = {0, 0};                                   // Prepare les dimensions.
    if (rank == 0) {                                              // Si c'est le maitre.
        dimensions[0] = image->width;                             // Memorise la largeur.
        dimensions[1] = image->height;                            // Memorise la hauteur.
    }                                                             // Fin du test du maitre.
    MPI_Bcast(dimensions, 2, MPI_INT, 0, comm);                   // Diffuse les dimensions.
    long long totalPixels = (long long)dimensions[0] * dimensions[1]; // Calcule le nombre de pixels.
    if (totalPixels > INT_MAX) fatal("Image MPI trop grande");    // Verifie la taille.
    int total = (int)totalPixels;                                 // Convertit en entier.
    int *counts = xmalloc((size_t)processes * sizeof(int));       // Alloue les nombres.
    int *displacements = xmalloc((size_t)processes * sizeof(int)); // Alloue les positions.
    split_counts(total, processes, 1, counts, displacements);     // Repartit les pixels.
    unsigned char *local = xmalloc((size_t)counts[rank]);         // Alloue la partie locale.
    const unsigned char *send = rank == 0 ? image->pixels : NULL; // Prepare l'envoi.
    MPI_Scatterv(send, counts, displacements, MPI_UNSIGNED_CHAR,   // Distribue les pixels.
                 local, counts[rank], MPI_UNSIGNED_CHAR, 0, comm); // Termine le Scatterv.
    for (int i = 0; i < counts[rank]; ++i) local[i] = local[i] >= threshold ? 255 : 0; // Seuille la partie locale.
    size_t localSize = 0;                                         // Prepare la taille locale.
    unsigned char *localPairs = compress_seq(local, (size_t)counts[rank], &localSize); // Compresse localement.
    if (localSize > INT_MAX) fatal("Bloc RLE MPI trop grand");    // Verifie la taille.
    int localBytes = (int)localSize;                              // Convertit en entier.
    int *sizes = rank == 0 ? xmalloc((size_t)processes * sizeof(int)) : NULL; // Alloue les tailles.
    MPI_Gather(&localBytes, 1, MPI_INT, sizes, 1, MPI_INT, 0, comm); // Rassemble les tailles.
    int *receiveCounts = NULL;                                    // Prepare les nombres de reception.
    int *receiveDisplacements = NULL;                             // Prepare les positions de reception.
    unsigned char *allPairs = NULL;                               // Prepare le flux complet.
    int totalBytes = 0;                                           // Prepare la taille totale.
    if (rank == 0) {                                              // Si c'est le maitre.
        receiveCounts = xmalloc((size_t)processes * sizeof(int)); // Alloue les nombres.
        receiveDisplacements = xmalloc((size_t)processes * sizeof(int)); // Alloue les positions.
        for (int i = 0; i < processes; ++i) {                     // Parcourt les processus.
            receiveCounts[i] = sizes[i];                          // Copie la taille.
            receiveDisplacements[i] = totalBytes;                 // Memorise la position.
            totalBytes += sizes[i];                               // Avance dans le total.
        }                                                         // Fin du parcours.
        allPairs = xmalloc((size_t)totalBytes);                   // Alloue le flux complet.
    }                                                             // Fin du test du maitre.
    MPI_Gatherv(localPairs, localBytes, MPI_UNSIGNED_CHAR,        // Rassemble les flux.
                allPairs, receiveCounts, receiveDisplacements,    // Buffers du maitre.
                MPI_UNSIGNED_CHAR, 0, comm);                      // Termine le Gatherv.
    if (rank == 0) {                                              // Si c'est le maitre.
        size_t canonicalSize = 0;                                 // Prepare la taille canonique.
        unsigned char *canonical = canonicalize_rle(allPairs, (size_t)totalBytes, &canonicalSize); // Fusionne.
        free(allPairs);                                           // Libere le flux non canonique.
        free(receiveCounts);                                      // Libere les nombres.
        free(receiveDisplacements);                               // Libere les positions.
        out->width = dimensions[0];                               // Memorise la largeur.
        out->height = dimensions[1];                              // Memorise la hauteur.
        out->pairs = canonical;                                   // Memorise le flux.
        out->pairCount = canonicalSize;                           // Memorise la taille.
        out->binary = NULL;                                       // Pas d'image binaire MPI.
        out->binaryCount = 0;                                     // Aucun pixel binaire.
    } else {                                                      // Si ce n'est pas le maitre.
        memset(out, 0, sizeof(*out));                             // Initialise la sortie.
    }                                                             // Fin du test du maitre.
    free(sizes);                                                  // Libere les tailles.
    free(local);                                                  // Libere la partie locale.
    free(localPairs);                                             // Libere le flux local.
    free(counts);                                                  // Libere les nombres.
    free(displacements);                                          // Libere les positions.
}                                                                 // Fin de compress_mpi.

int decompress_mpi(const RLEImage *encoded, int rank, int processes, // Flux et processus.
                   MPI_Comm comm, Image *out) {                   // Decompression distribuee.
    int dimensions[2] = {0, 0};                                   // Prepare les dimensions.
    int compressedSize = 0;                                       // Prepare la taille compressee.
    if (rank == 0) {                                              // Si c'est le maitre.
        dimensions[0] = encoded->width;                           // Memorise la largeur.
        dimensions[1] = encoded->height;                          // Memorise la hauteur.
        if (encoded->pairCount % 2 != 0) fatal("Flux RLE MPI invalide"); // Verifie la taille.
        if (encoded->pairCount > INT_MAX) fatal("Flux RLE MPI trop grand"); // Verifie la taille.
        compressedSize = (int)encoded->pairCount;                 // Convertit la taille.
    }                                                             // Fin du test du maitre.
    MPI_Bcast(dimensions, 2, MPI_INT, 0, comm);                   // Diffuse les dimensions.
    MPI_Bcast(&compressedSize, 1, MPI_INT, 0, comm);              // Diffuse la taille.
    int *counts = xmalloc((size_t)processes * sizeof(int));       // Alloue les nombres.
    int *displacements = xmalloc((size_t)processes * sizeof(int)); // Alloue les positions.
    split_counts(compressedSize, processes, 2, counts, displacements); // Repartit les couples.
    unsigned char *localPairs = xmalloc((size_t)counts[rank]);    // Alloue la partie locale.
    MPI_Scatterv(rank == 0 ? encoded->pairs : NULL,               // Prepare l'envoi.
                 counts, displacements, MPI_UNSIGNED_CHAR,        // Decrit la distribution.
                 localPairs, counts[rank], MPI_UNSIGNED_CHAR, 0, comm); // Distribue les couples.
    unsigned char *localPixels = NULL;                            // Prepare les pixels locaux.
    size_t localSize = 0;                                         // Prepare la taille locale.
    if (!decompress_seq(localPairs, (size_t)counts[rank], &localPixels, &localSize)) fatal("Flux RLE MPI local invalide"); // Decompresse.
    if (localSize > INT_MAX) fatal("Bloc decode MPI trop grand"); // Verifie la taille.
    int localBytes = (int)localSize;                              // Convertit en entier.
    int *sizes = rank == 0 ? xmalloc((size_t)processes * sizeof(int)) : NULL; // Alloue les tailles.
    MPI_Gather(&localBytes, 1, MPI_INT, sizes, 1, MPI_INT, 0, comm); // Rassemble les tailles.
    int *receiveCounts = NULL;                                    // Prepare les nombres.
    int *receiveDisplacements = NULL;                             // Prepare les positions.
    unsigned char *pixels = NULL;                                 // Prepare l'image complete.
    int totalDecoded = 0;                                         // Prepare la taille totale.
    if (rank == 0) {                                              // Si c'est le maitre.
        receiveCounts = xmalloc((size_t)processes * sizeof(int)); // Alloue les nombres.
        receiveDisplacements = xmalloc((size_t)processes * sizeof(int)); // Alloue les positions.
        for (int i = 0; i < processes; ++i) {                     // Parcourt les processus.
            receiveCounts[i] = sizes[i];                          // Copie la taille.
            receiveDisplacements[i] = totalDecoded;               // Memorise la position.
            totalDecoded += sizes[i];                             // Avance dans le total.
        }                                                         // Fin du parcours.
        pixels = xmalloc((size_t)totalDecoded);                   // Alloue l'image.
    }                                                             // Fin du test du maitre.
    MPI_Gatherv(localPixels, localBytes, MPI_UNSIGNED_CHAR,       // Rassemble les pixels.
                pixels, receiveCounts, receiveDisplacements,      // Buffers du maitre.
                MPI_UNSIGNED_CHAR, 0, comm);                      // Termine le Gatherv.
    int ok = 1;                                                   // Suppose le succes.
    if (rank == 0) {                                              // Si c'est le maitre.
        if (totalDecoded != dimensions[0] * dimensions[1]) ok = 0; // Verifie la taille decodee.
        if (ok) {                                                 // Si la taille est correcte.
            memset(out, 0, sizeof(*out));                         // Initialise l'image.
            out->width = dimensions[0];                           // Memorise la largeur.
            out->height = dimensions[1];                          // Memorise la hauteur.
            out->maxValue = 255;                                  // Memorise la valeur maximale.
            out->pixels = pixels;                                 // Memorise les pixels.
            out->pixelCount = (size_t)totalDecoded;               // Memorise le nombre de pixels.
        } else {                                                  // Si la taille est incorrecte.
            free(pixels);                                         // Libere l'image.
        }                                                         // Fin du test de taille.
        free(receiveCounts);                                      // Libere les nombres.
        free(receiveDisplacements);                               // Libere les positions.
    }                                                             // Fin du test du maitre.
    free(sizes);                                                  // Libere les tailles.
    free(counts);                                                 // Libere les nombres.
    free(displacements);                                          // Libere les positions.
    free(localPairs);                                             // Libere les couples locaux.
    free(localPixels);                                            // Libere les pixels locaux.
    return ok;                                                    // Retourne le resultat.
}                                                                 // Fin de decompress_mpi.
#endif                                                             // Fin des fonctions MPI.
