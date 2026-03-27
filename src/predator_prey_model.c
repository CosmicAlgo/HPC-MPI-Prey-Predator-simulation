/*
 * predator_prey_model.c
 *
 * Top level lifecycle for the predator prey simulation. This file
 * contains the init/run/free entry points and the per step sequence
 * that calls into the movement, interaction, and occupancy modules.
 */

#include "predator_prey_model_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* One simulation step within a day. The order matches the serial code:
   move everything, sync occupancy, enforce capacity, then do predation,
   predator death, and prey reproduction, with a final capacity pass. */
static void run_step(PredatorPreySimulation *sim) {
    pp_move_and_migrate(sim);
    pp_rebuild_global_occupancy(sim);
    pp_enforce_local_capacity(sim);
    pp_rebuild_global_occupancy(sim);

    pp_predation_and_predator_reproduction(sim);
    pp_apply_predator_death(sim);
    pp_apply_prey_reproduction(sim);

    pp_enforce_local_capacity(sim);

    pp_rebuild_global_occupancy(sim);
}

void pp_init(PredatorPreySimulation *sim, MPI_Comm comm, SimulationConfig cfg, unsigned int seed) {
    memset(sim, 0, sizeof(*sim));
    sim->cfg = cfg;

    af_init(&sim->runtime, comm, cfg.gridSize);

    /* Each rank gets a different seed so the random streams are not
       identical, but they are still deterministic for reproducibility. */
    srand(seed + (unsigned int)sim->runtime.rank * 101u);

    int totalCells = cfg.gridSize * cfg.gridSize;
    sim->globalOccupancy = (int *)calloc((size_t)totalCells, sizeof(int));
    sim->localPreyCounts = (int *)calloc((size_t)totalCells, sizeof(int));
    sim->localPredCounts = (int *)calloc((size_t)totalCells, sizeof(int));

    pp_fail_model(sim,
               !sim->globalOccupancy || !sim->localPreyCounts || !sim->localPredCounts,
               "Failed to allocate model buffers");

    pp_initialise_population(sim, seed);
}

void pp_free(PredatorPreySimulation *sim) {
    free(sim->globalOccupancy);
    free(sim->localPreyCounts);
    free(sim->localPredCounts);

    af_free(&sim->runtime);
    memset(sim, 0, sizeof(*sim));
}

void pp_export_telemetry(PredatorPreySimulation *sim, int day, int globalPrey, int globalPredators, FILE *fp) {
    if (sim->runtime.rank != 0 || !fp) return;

    fprintf(fp, "    {\n");
    fprintf(fp, "      \"day\": %d,\n", day);
    fprintf(fp, "      \"prey\": %d,\n", globalPrey);
    fprintf(fp, "      \"predators\": %d,\n", globalPredators);
    fprintf(fp, "      \"grid\": [\n");

    int totalCells = sim->cfg.gridSize * sim->cfg.gridSize;
    for (int i = 0; i < totalCells; i++) {
        /* Export as [preyCount, predCount] pairs to save space.
           We only show cells that have actors to keep the JSON manageable. */
        if (sim->localPreyCounts[i] > 0 || sim->localPredCounts[i] > 0) {
            fprintf(fp, "        {\"idx\": %d, \"prey\": %d, \"pred\": %d}%s\n",
                    i, sim->localPreyCounts[i], sim->localPredCounts[i],
                    (i == totalCells - 1) ? "" : ",");
        } else if (i == totalCells - 1) {
            /* Ensure the last element doesn't have a trailing comma even if empty */
            fprintf(fp, "        null\n");
        }
    }

    fprintf(fp, "      ]\n");
    fprintf(fp, "    }%s\n", (day == sim->cfg.days - 1) ? "" : ",");
}

void pp_run(PredatorPreySimulation *sim) {
    FILE *telemetryFp = NULL;
    if (sim->runtime.rank == 0) {
        printf("Day,Prey,Predators\n");
        telemetryFp = fopen("sim_telemetry.json", "w");
        if (telemetryFp) {
            fprintf(telemetryFp, "{\n  \"gridSize\": %d,\n  \"numRanks\": %d,\n  \"days\": [\n", 
                    sim->cfg.gridSize, sim->runtime.worldSize);
        }
    }

    for (int day = 0; day < sim->cfg.days; day++) {
        for (int step = 0; step < sim->cfg.stepsPerDay; step++) {
            run_step(sim);
        }

        /* Gather global population totals so rank 0 can print them. */
        int globalPrey = 0;
        int globalPred = 0;
        pp_count_global_species(sim, &globalPrey, &globalPred);

        if (sim->runtime.rank == 0) {
            printf("%d,%d,%d\n", day, globalPrey, globalPred);
        }

        /* Gather detailed occupancy for the visualizer */
        pp_sync_detailed_occupancy(sim);

        if (sim->runtime.rank == 0 && telemetryFp) {
            pp_export_telemetry(sim, day, globalPrey, globalPred, telemetryFp);
        }

        /* If both species are extinct, broadcast to all ranks and stop. */
        int extinct = (globalPrey == 0 && globalPred == 0) ? 1 : 0;
        MPI_Bcast(&extinct, 1, MPI_INT, 0, sim->runtime.comm);
        if (extinct) {
            if (sim->runtime.rank == 0) {
                printf("All animals extinct.\n");
            }
            break;
        }
    }

    if (sim->runtime.rank == 0 && telemetryFp) {
        fprintf(telemetryFp, "  ]\n}\n");
        fclose(telemetryFp);
    }
}
