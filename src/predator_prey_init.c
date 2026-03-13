/*
 * predator_prey_init.c
 *
 * Deterministic initial population placement. Every rank computes
 * the same global set of starting positions using a hash function,
 * but each rank only actually creates the actors that fall within
 * its own row range. This avoids the bug where each rank would
 * create the full population and multiply the count by the number
 * of ranks.
 */

#include "predator_prey_model_internal.h"

#include <stdint.h>
#include <stdlib.h>

/* Simple integer hash (splitmix64 style). Used to turn the seed,
   animal index, species tag, and axis into a pseudo random coordinate
   that is the same on every rank. */
static uint64_t mix_u64(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

/* Generate one coordinate (x or y) for the i-th animal of a given
   species. The result is deterministic and the same across all ranks. */
static int init_coord(unsigned int seed, int index, int speciesTag, int axis, int gridSize) {
    uint64_t key = (uint64_t)seed;
    key ^= ((uint64_t)(index + 1) * 0x9e3779b97f4a7c15ULL);
    key ^= ((uint64_t)(speciesTag + 17) * 0xbf58476d1ce4e5b9ULL);
    key ^= ((uint64_t)(axis + 29) * 0x94d049bb133111ebULL);
    return (int)(mix_u64(key) % (uint64_t)gridSize);
}

/* Only add the actor if the cell is not already full. */
static void add_local_if_possible(PredatorPreySimulation *sim, int kind, int x, int y) {
    const int idx = pp_index_for(sim, x, y);
    if (sim->globalOccupancy[idx] >= sim->cfg.maxPerCell) {
        return;
    }

    af_add_local_actor(&sim->runtime, kind, x, y);
    sim->globalOccupancy[idx]++;
}

void pp_initialise_population(PredatorPreySimulation *sim, unsigned int seed) {
    /* Place prey: every rank computes all positions but only creates
       the ones that belong to its row range. */
    for (int i = 0; i < sim->cfg.initialPrey; i++) {
        int x = init_coord(seed, i, ACTOR_PREY, 0, sim->cfg.gridSize);
        int y = init_coord(seed, i, ACTOR_PREY, 1, sim->cfg.gridSize);
        if (af_owner_rank(&sim->runtime, y) == sim->runtime.rank) {
            add_local_if_possible(sim, ACTOR_PREY, x, y);
        }
    }

    /* Same for predators. */
    for (int i = 0; i < sim->cfg.initialPredators; i++) {
        int x = init_coord(seed, i, ACTOR_PREDATOR, 0, sim->cfg.gridSize);
        int y = init_coord(seed, i, ACTOR_PREDATOR, 1, sim->cfg.gridSize);
        if (af_owner_rank(&sim->runtime, y) == sim->runtime.rank) {
            add_local_if_possible(sim, ACTOR_PREDATOR, x, y);
        }
    }

    /* Sync occupancy across all ranks so everyone has a consistent
       view of how many actors are in each cell globally. */
    int totalCells = sim->cfg.gridSize * sim->cfg.gridSize;
    int *localOcc = (int *)calloc((size_t)totalCells, sizeof(int));
    pp_fail_model(sim, !localOcc, "Failed to allocate occupancy buffer");

    for (int i = 0; i < sim->runtime.localActors.size; i++) {
        Actor *a = &sim->runtime.localActors.data[i];
        localOcc[pp_index_for(sim, a->x, a->y)]++;
    }

    MPI_Allreduce(localOcc, sim->globalOccupancy, totalCells, MPI_INT, MPI_SUM, sim->runtime.comm);
    free(localOcc);
}
