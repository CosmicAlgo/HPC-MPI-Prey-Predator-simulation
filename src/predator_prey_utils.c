/*
 * predator_prey_utils.c
 *
 * Small shared helpers used across the predator prey modules.
 * Grid indexing, random number generation, coordinate wrapping,
 * error handling, and global species counting live here.
 */

#include "predator_prey_model_internal.h"

#include <stdio.h>
#include <stdlib.h>

/* Convert (x, y) grid coordinates into a flat array index. */
int pp_index_for(const PredatorPreySimulation *sim, int x, int y) {
    return y * sim->cfg.gridSize + x;
}

/* Return a random double in [0, 1]. Wraps stdlib rand(). */
double pp_rand_double(void) {
    return rand() / (double)RAND_MAX;
}

/* Wrap a coordinate so it stays inside [0, size). Handles negative
   values from movements that go past the grid boundary. */
int pp_wrap_coord(int value, int size) {
    int v = value % size;
    if (v < 0) {
        v += size;
    }
    return v;
}

/* Print an error and abort the MPI job if the condition is true. */
void pp_fail_model(const PredatorPreySimulation *sim, int condition, const char *message) {
    if (condition) {
        fprintf(stderr, "Rank %d error: %s\n", sim->runtime.rank, message);
        MPI_Abort(sim->runtime.comm, 1);
    }
}

/* Count living prey and predators on this rank, then sum across
   all ranks with Allreduce so every rank gets the global totals. */
void pp_count_global_species(const PredatorPreySimulation *sim, int *globalPrey, int *globalPredators) {
    int localPrey = 0;
    int localPred = 0;
    for (int i = 0; i < sim->runtime.localActors.size; i++) {
        const Actor *a = &sim->runtime.localActors.data[i];
        if (!a->alive) {
            continue;
        }
        if (a->kind == ACTOR_PREY) {
            localPrey++;
        } else {
            localPred++;
        }
    }

    MPI_Allreduce(&localPrey, globalPrey, 1, MPI_INT, MPI_SUM, sim->runtime.comm);
    MPI_Allreduce(&localPred, globalPredators, 1, MPI_INT, MPI_SUM, sim->runtime.comm);
}
