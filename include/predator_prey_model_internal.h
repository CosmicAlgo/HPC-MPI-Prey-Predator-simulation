/*
 * predator_prey_model_internal.h
 *
 * Internal function declarations shared between the predator prey
 * source modules. Nothing outside the model layer should include this.
 */

#ifndef PREDATOR_PREY_MODEL_INTERNAL_H
#define PREDATOR_PREY_MODEL_INTERNAL_H

#include <stdio.h>
#include "predator_prey_model.h"

/* Shared utility functions */
int pp_index_for(const PredatorPreySimulation *sim, int x, int y);
double pp_rand_double(void);
int pp_wrap_coord(int value, int size);
void pp_fail_model(const PredatorPreySimulation *sim, int condition, const char *message);

/* Initialisation */
void pp_initialise_population(PredatorPreySimulation *sim, unsigned int seed);

/* Movement and occupancy */
void pp_rebuild_global_occupancy(PredatorPreySimulation *sim);
void pp_sync_detailed_occupancy(PredatorPreySimulation *sim);
void pp_enforce_local_capacity(PredatorPreySimulation *sim);
void pp_move_and_migrate(PredatorPreySimulation *sim);

/* Interactions (predation, death, reproduction) */
void pp_predation_and_predator_reproduction(PredatorPreySimulation *sim);
void pp_apply_predator_death(PredatorPreySimulation *sim);
void pp_apply_prey_reproduction(PredatorPreySimulation *sim);

/* Global counting for end of day output */
void pp_count_global_species(const PredatorPreySimulation *sim, int *globalPrey, int *globalPredators);

/* Telemetry export for visualization */
void pp_export_telemetry(PredatorPreySimulation *sim, int day, int globalPrey, int globalPredators, FILE *fp);

#endif
