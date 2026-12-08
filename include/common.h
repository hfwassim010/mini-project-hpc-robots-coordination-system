#ifndef HPC_COMMON_H                                              // Evite les inclusions multiples du fichier.
#define HPC_COMMON_H                                              // Definit le symbole de garde.
#include <stddef.h>                                               // Fournit size_t pour les tailles.
#include <stdint.h>                                               // Fournit uint32_t pour le generateur.

#define MAX_LIST 16                                               // Taille maximale des listes de threads/processus.
#define OPENMP_MIN_ROBOTS 128                                     // Seuil minimal pour paralleliser les robots.

typedef struct {                                                  // Structure de la configuration.
    int N;                                                        // Taille de la grille N x N.
    int robotCount;                                               // Nombre de robots.
    int iterations;                                               // Nombre maximal d'iterations.
    int obstacles;                                                // Nombre d'obstacles fixes.
    int blockLimit;                                               // Seuil d'immobilite avant l'etat BLOQUE.
    unsigned int seed;                                            // Graine du generateur aleatoire.
    int display;                                                  // Affichage de la grille (1) ou non (0).
    int threshold;                                                // Seuil de conversion gris -> noir/blanc.
    int repetitions;                                              // Nombre d'executions mesurees.
    int blockRows;                                                // Nombre de lignes par bloc RLE.
    int threads[MAX_LIST];                                        // Liste des nombres de threads OpenMP.
    int threadCount;                                              // Nombre d'elements dans threads.
    int processes[MAX_LIST];                                      // Liste informative des processus MPI.
    int processCount;                                             // Nombre d'elements dans processes.
    int imageSizes[MAX_LIST];                                     // Liste des cotes d'images a tester.
    int imageSizeCount;                                           // Nombre d'elements dans imageSizes.
} Config;                                                         // Fin de la structure Config.

typedef enum {                                                    // Etats possibles d'un robot.
    EN_ROUTE,                                                     // Le robot se deplace encore.
    ARRIVE,                                                       // Le robot a atteint sa cible.
    BLOQUE                                                        // Le robot est immobile depuis trop longtemps.
} RobotState;                                                     // Fin de l'enumeration.

typedef struct {                                                  // Structure d'un robot.
    int id;                                                       // Identifiant unique positif.
    int x;                                                        // Colonne actuelle.
    int y;                                                        // Ligne actuelle.
    int targetX;                                                  // Colonne de la cible.
    int targetY;                                                  // Ligne de la cible.
    int idle;                                                     // Nombre d'iterations consecutives sans mouvement.
    RobotState state;                                             // Etat courant du robot.
} Robot;                                                          // Fin de la structure Robot.

typedef struct {                                                  // Resultat complet d'une simulation.
    Robot *robots;                                                // Tableau dynamique des robots.
    int robotCount;                                               // Nombre de robots dans le tableau.
    int *grid;                                                    // Grille de taille N x N.
    int gridSize;                                                 // Nombre de cases de la grille.
    int iterations;                                               // Nombre d'iterations reellement executees.
} RobotResult;                                                    // Fin de la structure RobotResult.

typedef struct {                                                  // Image en niveaux de gris.
    int width;                                                    // Largeur de l'image.
    int height;                                                   // Hauteur de l'image.
    int maxValue;                                                 // Valeur maximale (toujours 255 apres lecture).
    unsigned char *pixels;                                        // Tableau des pixels.
    size_t pixelCount;                                            // Nombre total de pixels.
} Image;                                                          // Fin de la structure Image.

typedef struct {                                                  // Image compressee en RLE.
    int width;                                                    // Largeur de l'image d'origine.
    int height;                                                   // Hauteur de l'image d'origine.
    unsigned char *pairs;                                         // Flux des couples (valeur, longueur).
    size_t pairCount;                                             // Nombre d'octets du flux compresse.
    unsigned char *binary;                                        // Image binaire apres seuillage.
    size_t binaryCount;                                           // Nombre de pixels binaires.
} RLEImage;                                                       // Fin de la structure RLEImage.

typedef struct {                                                  // Resultat compresse d'une image d'integration.
    unsigned char *data;                                          // Donnees RLE du robot.
    size_t size;                                                  // Taille des donnees RLE.
} ByteBuffer;                                                     // Fin de la structure ByteBuffer.

typedef struct {                                                  // Resultat des mesures de temps.
    double mean;                                                  // Temps moyen.
    double stddev;                                                // Ecart-type des temps.
} Timing;                                                         // Fin de la structure Timing.

void fatal(const char *message);                                  // Affiche une erreur et arrete le programme.
void *xmalloc(size_t size);                                       // Alloue de la memoire ou arrete le programme.
Config default_config(void);                                      // Retourne la configuration par defaut.
void read_config(const char *path, Config *cfg);                  // Lit et valide un fichier de configuration.
void show_grid(const RobotResult *result, int n);                 // Affiche la grille sur la sortie standard.

RobotResult simulate_robots(const Config *cfg, int threads, int use_openmp); // Simule les robots.
void free_robot_result(RobotResult *result);                      // Libere la memoire d'un resultat de simulation.
int verifier_grille(const RobotResult *result, int n);            // Verifie les collisions et la grille.
int same_robots(const RobotResult *a, const RobotResult *b);      // Compare deux resultats de robots.

Image make_image(int width, int height, unsigned int seed);       // Genere une image de test reproductible.
void free_image(Image *image);                                    // Libere une image.
Image read_pgm(const char *path);                                 // Lit une image PGM P2 ou P5.
void write_pgm(const Image *image, const char *path);             // Ecrit une image PGM P5.
void threshold_image(Image *image, int threshold);                // Convertit les gris en noir/blanc.
int same_image(const Image *a, const Image *b);                   // Compare deux images octet par octet.

unsigned char *compress_seq(const unsigned char *input, size_t size, size_t *outSize); // RLE sequentiel.
int decompress_seq(const unsigned char *pairs, size_t pairCount, // Nombre de couples a decoder.
                   unsigned char **outData, size_t *outSize);     // Decompression RLE sequentielle.
unsigned char *canonicalize_rle(const unsigned char *pairs, size_t pairCount, // Flux a canoniser.
                                size_t *outSize);                 // Rend le flux RLE canonique.
void compress_openmp(const Image *image, int threshold, int threads, // Image et threads.
                     int dynamicSchedule, int blockRows, RLEImage *out); // RLE OpenMP.
int decompress_openmp(const RLEImage *encoded, int threads, Image *out); // Decompression OpenMP.
int decompress_rle(const RLEImage *encoded, Image *out);          // Decompression RLE simple.
void free_rle(RLEImage *rle);                                     // Libere une structure RLEImage.

Timing measure(const double *values, int count);                  // Calcule moyenne et ecart-type.
double now_seconds(void);                                         // Retourne le temps courant en secondes.

#ifdef USE_MPI                                                    // Prototypes visibles seulement pour MPI.
#include <mpi.h>                                                  // Fournit les types et fonctions MPI.
void compress_mpi(const Image *image, int threshold, int rank,   // Image et rang MPI.
                  int processes, MPI_Comm comm, RLEImage *out);   // RLE distribue avec MPI.
int decompress_mpi(const RLEImage *encoded, int rank,             // Flux et rang MPI.
                   int processes, MPI_Comm comm, Image *out);     // Decompression distribuee MPI.
#endif                                                            // Fin du bloc conditionnel MPI.

#endif                                                            // Fin de la garde d'inclusion.
