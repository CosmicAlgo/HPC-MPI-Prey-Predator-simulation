/*
 * predator_prey_model.h
 *
 * Public interface for the predator prey simulation. This is the
 * "policy" layer that sits on top of the generic actor framework.
 * It defines the simulation config, the main simulation struct,
 * and the three entry points: init, run, free.
 */

#ifndef PREDATOR_PREY_MODEL_H
#define PREDATOR_PREY_MODEL_H

#include "actor_framework.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Actor kind tags used by the simulation. */
enum {
    ACTOR_PREY = 0,
    ACTOR_PREDATOR = 1
};

/* All tuneable parameters for a single simulation run.
   The Lotka Volterra coefficients control birth/death/predation rates. */
typedef struct {
    int gridSize;
    int maxPerCell;
    int initialPrey;
    int initialPredators;
    int stepsPerDay;
    int days;

    double alpha;   /* prey birth rate per step */
    double beta;    /* predation probability when predator meets prey */
    double delta;   /* predator reproduction probability after eating */
    double gamma;   /* predator natural death probability per step */
} SimulationConfig;

/* Top level simulation state. Wraps the actor runtime together
   with the grid occupancy tracking arrays used by the model. */
typedef struct {
    ActorRuntime runtime;
    SimulationConfig cfg;

    int *globalOccupancy;   /* total actors in each cell (all ranks combined) */
    int *localPreyCounts;   /* per cell prey count on this rank only */
    int *localPredCounts;   /* per cell predator count on this rank only */
} PredatorPreySimulation;

/* Set up the simulation: partition grid, seed RNG, place initial animals. */
void pp_init(PredatorPreySimulation *sim, MPI_Comm comm, SimulationConfig cfg, unsigned int seed);

/* Clean up all memory used by the simulation. */
void pp_free(PredatorPreySimulation *sim);

/* Run the full simulation loop for cfg.days days. */
void pp_run(PredatorPreySimulation *sim);

#ifdef __cplusplus
}
#endif

#endif
