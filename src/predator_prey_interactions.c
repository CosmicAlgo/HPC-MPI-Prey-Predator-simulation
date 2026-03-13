/*
 * predator_prey_interactions.c
 *
 * Predation, predator death, and prey reproduction logic. Each function
 * iterates over the local actor list and applies the relevant
 * probability checks.
 */

#include "predator_prey_model_internal.h"

#include <string.h>

/* Build per cell counts of prey and predators on this rank. This is
   used by the predation function to skip cells that have no prey,
   avoiding a wasted inner loop scan. */
static void rebuild_local_species_counts(PredatorPreySimulation *sim) {
  int totalCells = sim->cfg.gridSize * sim->cfg.gridSize;
  memset(sim->localPreyCounts, 0, (size_t)totalCells * sizeof(int));
  memset(sim->localPredCounts, 0, (size_t)totalCells * sizeof(int));

  for (int i = 0; i < sim->runtime.localActors.size; i++) {
    Actor *a = &sim->runtime.localActors.data[i];
    if (!a->alive) {
      continue;
    }
    int idx = pp_index_for(sim, a->x, a->y);
    if (a->kind == ACTOR_PREY) {
      sim->localPreyCounts[idx]++;
    } else {
      sim->localPredCounts[idx]++;
    }
  }
}

/* For each predator, look for a prey in the same cell. If the random
   check passes, the prey dies and the predator may
   reproduce. Each predator can eat at most one
   prey per step, matching the serial behaviour. This is O(N^2) in the
   worst case when all actors share a cell, which is a known limitation
   that could be improved with per cell indexing. */
void pp_predation_and_predator_reproduction(PredatorPreySimulation *sim) {
  rebuild_local_species_counts(sim);

  for (int i = 0; i < sim->runtime.localActors.size; i++) {
    Actor *pred = &sim->runtime.localActors.data[i];
    if (!pred->alive || pred->kind != ACTOR_PREDATOR) {
      continue;
    }

    int idx = pp_index_for(sim, pred->x, pred->y);
    if (sim->localPreyCounts[idx] <= 0) {
      continue; /* no prey here, skip */
    }

    for (int j = 0; j < sim->runtime.localActors.size; j++) {
      Actor *candidate = &sim->runtime.localActors.data[j];
      if (!candidate->alive || candidate->kind != ACTOR_PREY) {
        continue;
      }
      if (candidate->x != pred->x || candidate->y != pred->y) {
        continue;
      }

      if (pp_rand_double() < sim->cfg.beta) {
        af_mark_dead(candidate);
        sim->localPreyCounts[idx]--;
        sim->globalOccupancy[idx]--;

        /* Predator reproduces with probability delta. */
        if (pp_rand_double() < sim->cfg.delta &&
            sim->globalOccupancy[idx] < sim->cfg.maxPerCell) {
          af_add_local_actor(&sim->runtime, ACTOR_PREDATOR, pred->x, pred->y);
          sim->localPredCounts[idx]++;
          sim->globalOccupancy[idx]++;
        }
        break; /* one kill per predator per step */
      }
    }
  }

  af_compact_local(&sim->runtime);
}

// Each predator has a chance of dying from natural causes each step
void pp_apply_predator_death(PredatorPreySimulation *sim) {
  for (int i = 0; i < sim->runtime.localActors.size; i++) {
    Actor *a = &sim->runtime.localActors.data[i];
    if (!a->alive || a->kind != ACTOR_PREDATOR) {
      continue;
    }
    if (pp_rand_double() < sim->cfg.gamma) {
      af_mark_dead(a);
      sim->globalOccupancy[pp_index_for(sim, a->x, a->y)]--;
    }
  }
  af_compact_local(&sim->runtime);
}

// Each prey has a chance of reproducing each step.
// We snapshot the current list size so we do not iterate over newly
// born prey during the same step.
void pp_apply_prey_reproduction(PredatorPreySimulation *sim) {
  int originalSize = sim->runtime.localActors.size;
  for (int i = 0; i < originalSize; i++) {
    Actor *a = &sim->runtime.localActors.data[i];
    if (!a->alive || a->kind != ACTOR_PREY) {
      continue;
    }

    int idx = pp_index_for(sim, a->x, a->y);
    if (pp_rand_double() < sim->cfg.alpha &&
        sim->globalOccupancy[idx] < sim->cfg.maxPerCell) {
      af_add_local_actor(&sim->runtime, ACTOR_PREY, a->x, a->y);
      sim->globalOccupancy[idx]++;
    }
  }
}
