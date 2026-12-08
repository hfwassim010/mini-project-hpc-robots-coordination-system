# Mini-projet HPC en C : robots + compression RLE.
# Cibles demandees : seq, openmp, mpi et clean.

# Compilateur C pour les versions sequentielle et OpenMP.
CC      ?= cc
# Compilateur MPI pour la version distribuee.
MPICC   ?= mpicc
# Options communes de compilation.
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra
# Options de liaison supplementaires.
LDFLAGS ?=
# Dossier des fichiers d'en-tete.
INCLUDES = -Iinclude

# Detecte le systeme d'exploitation.
UNAME_S := $(strip $(shell uname -s))

ifeq ($(UNAME_S),Darwin)
  # Cherche libomp avec Homebrew.
  OMP_PREFIX := $(strip $(shell brew --prefix libomp 2>/dev/null))
  # Cherche Open MPI avec Homebrew.
  MPI_PREFIX := $(strip $(shell brew --prefix open-mpi 2>/dev/null))
  # Active OpenMP avec Apple clang.
  OMPFLAGS = -Xpreprocessor -fopenmp
  # Prepare les bibliotheques OpenMP.
  OMPLIBS =
  ifneq ($(OMP_PREFIX),)
    # Ajoute le dossier des en-tetes OpenMP.
    OMPFLAGS += -I$(OMP_PREFIX)/include
    # Ajoute la bibliotheque libomp.
    OMPLIBS = -L$(OMP_PREFIX)/lib -lomp
  endif
  ifneq ($(MPI_PREFIX),)
    # Utilise le compilateur MPI de Homebrew.
    MPICC = $(MPI_PREFIX)/bin/mpicc
  endif
else
  # Active OpenMP avec GCC sous Linux.
  OMPFLAGS = -fopenmp
  # Aucune bibliotheque OpenMP supplementaire sous Linux.
  OMPLIBS =
endif

# Fichiers communs aux trois programmes.
COMMON  = src/robots.c src/rle_utils.c
# En-tete commun.
HEADERS = include/common.h
# Executables produits.
TARGETS = main_seq main_openmp main_mpi

# Cibles qui ne sont pas des fichiers.
.PHONY: all seq openmp mpi clean

# Compile les trois programmes.
all: $(TARGETS)

# Compile la version sequentielle.
seq: main_seq

# Compile la version OpenMP.
openmp: main_openmp

# Compile la version MPI.
mpi: main_mpi

# Regle de la version sequentielle.
main_seq: src/main_seq.c $(COMMON) $(HEADERS)
	$(CC) $(CFLAGS) $(INCLUDES) src/main_seq.c $(COMMON) -o $@ $(LDFLAGS)

# Regle de la version OpenMP.
main_openmp: src/main_openmp.c $(COMMON) $(HEADERS)
	$(CC) $(CFLAGS) $(OMPFLAGS) $(INCLUDES) src/main_openmp.c $(COMMON) -o $@ $(LDFLAGS) $(OMPLIBS)

# Regle de la version MPI.
main_mpi: src/main_mpi.c $(COMMON) $(HEADERS)
	$(MPICC) $(CFLAGS) -DUSE_MPI $(INCLUDES) src/main_mpi.c $(COMMON) -o $@ $(LDFLAGS)

# Supprime les executables.
clean:
	rm -f $(TARGETS)
