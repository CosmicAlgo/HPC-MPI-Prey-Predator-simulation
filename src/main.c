/*
 * main.c
 *
 * Entry point for the parallel predator prey simulation.
 * Sets up the parameters and grid size, then
 * hands everything over to the predator prey model layer.
 */

#include "predator_prey_model.h"

#include <mpi.h>
#include <stdio.h>

int main(int argc, char **argv) {
  MPI_Init(&argc, &argv);

  SimulationConfig cfg;
  cfg.gridSize = 60;
  cfg.maxPerCell = 100;
  cfg.initialPrey = 2000;
  cfg.initialPredators = 500;
  cfg.stepsPerDay = 50;
  cfg.days = 30;

  cfg.alpha = 0.06; /* prey birth rate */
  cfg.beta = 0.01;  /* predation rate */
  cfg.delta = 0.10; /* predator reproduction after eating */
  cfg.gamma = 0.04; /* predator natural death rate */

  PredatorPreySimulation sim;
  pp_init(&sim, MPI_COMM_WORLD, cfg, 123456u);
  pp_run(&sim);
  pp_free(&sim);

  MPI_Finalize();
  return 0;
}
