/*
 * predator_prey_movement.c
 *
 * Handles animal movement across grid cells, migration between MPI
 * ranks when an actor moves to a row owned by someone else, global
 * occupancy synchronisation, and capacity enforcement.
 */

#include "predator_prey_model_internal.h"

#include <stdlib.h>

/* Each rank counts how many live actors it has in each cell, then we
   sum across all ranks with Allreduce to get the true global picture.
   This is needed because multiple ranks may have actors in the same
   cell (near row boundaries) and we need a consistent view for
   capacity checks. */
void pp_rebuild_global_occupancy(PredatorPreySimulation *sim) {
  int totalCells = sim->cfg.gridSize * sim->cfg.gridSize;
  int *localOcc = (int *)calloc((size_t)totalCells, sizeof(int));
  pp_fail_model(sim, !localOcc, "Failed to allocate local occupancy");

  for (int i = 0; i < sim->runtime.localActors.size; i++) {
    Actor *a = &sim->runtime.localActors.data[i];
    if (a->alive) {
      localOcc[pp_index_for(sim, a->x, a->y)]++;
    }
  }

  MPI_Allreduce(localOcc, sim->globalOccupancy, totalCells, MPI_INT, MPI_SUM,
                sim->runtime.comm);
  free(localOcc);
}

/* Gather separate Prey and Predator counts per cell across all ranks.
   This is used specifically for the spatial telemetry export. */
void pp_sync_detailed_occupancy(PredatorPreySimulation *sim) {
    int totalCells = sim->cfg.gridSize * sim->cfg.gridSize;
    int *localPrey = (int *)calloc((size_t)totalCells, sizeof(int));
    int *localPred = (int *)calloc((size_t)totalCells, sizeof(int));

    for (int i = 0; i < sim->runtime.localActors.size; i++) {
        Actor *a = &sim->runtime.localActors.data[i];
        if (!a->alive) continue;
        int idx = pp_index_for(sim, a->x, a->y);
        if (a->kind == ACTOR_PREY) localPrey[idx]++;
        else localPred[idx]++;
    }

    /* Sum everything to rank 0 for the telemetry dump */
    MPI_Reduce(localPrey, sim->localPreyCounts, totalCells, MPI_INT, MPI_SUM, 0, sim->runtime.comm);
    MPI_Reduce(localPred, sim->localPredCounts, totalCells, MPI_INT, MPI_SUM, 0, sim->runtime.comm);

    free(localPrey);
    free(localPred);
}

/* If a cell has more actors than maxPerCell allows, kill the extras.
   Walk the actor list backwards so the most recently added actors
   are removed first, which roughly matches the serial behaviour of
   rejecting late arrivals. */
void pp_enforce_local_capacity(PredatorPreySimulation *sim) {
  int totalCells = sim->cfg.gridSize * sim->cfg.gridSize;
  int *localCount = (int *)calloc((size_t)totalCells, sizeof(int));
  pp_fail_model(sim, !localCount, "Failed to allocate local capacity counts");

  for (int i = 0; i < sim->runtime.localActors.size; i++) {
    Actor *a = &sim->runtime.localActors.data[i];
    if (!a->alive) {
      continue;
    }
    int idx = pp_index_for(sim, a->x, a->y);
    localCount[idx]++;
  }

  for (int i = sim->runtime.localActors.size - 1; i >= 0; i--) {
    Actor *a = &sim->runtime.localActors.data[i];
    if (!a->alive) {
      continue;
    }
    int idx = pp_index_for(sim, a->x, a->y);
    if (localCount[idx] > sim->cfg.maxPerCell) {
      af_mark_dead(a);
      localCount[idx]--;
      if (sim->globalOccupancy[idx] > 0) {
        sim->globalOccupancy[idx]--;
      }
    }
  }

  af_compact_local(&sim->runtime);
  free(localCount);
}

/* Move every live actor by a random offset of -1, 0, or +1 in both
   x and y (8 connected neighbourhood). If the target cell is full
   the actor stays put. If the new row belongs to a different rank,
   queue a migration and mark the actor dead locally. After all
   moves are done, exchange migrations so actors arrive at their
   new owner. */
void pp_move_and_migrate(PredatorPreySimulation *sim) {
  for (int i = 0; i < sim->runtime.localActors.size; i++) {
    Actor *a = &sim->runtime.localActors.data[i];
    if (!a->alive) {
      continue;
    }

    int oldX = a->x;
    int oldY = a->y;

    int dx = (rand() % 3) - 1;
    int dy = (rand() % 3) - 1;

    int newX = pp_wrap_coord(a->x + dx, sim->cfg.gridSize);
    int newY = pp_wrap_coord(a->y + dy, sim->cfg.gridSize);

    int targetIdx = pp_index_for(sim, newX, newY);
    if (sim->globalOccupancy[targetIdx] >= sim->cfg.maxPerCell) {
      continue; /* cell is full, stay in place */
    }

    a->x = newX;
    a->y = newY;

    sim->globalOccupancy[pp_index_for(sim, oldX, oldY)]--;
    sim->globalOccupancy[targetIdx]++;

    /* If the new row is owned by another rank, send this actor
       there and remove it from the local list. */
    int owner = af_owner_rank(&sim->runtime, a->y);
    if (owner != sim->runtime.rank) {
      af_queue_migration(&sim->runtime, a, owner);
      af_mark_dead(a);
    }
  }

  af_compact_local(&sim->runtime);
  af_exchange_migrations(&sim->runtime);
}
