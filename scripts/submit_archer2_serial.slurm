#!/bin/bash
set -euo pipefail
#SBATCH --job-name=predator-prey-serial
#SBATCH --time=00:05:00
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --partition=standard
#SBATCH --output=slurm-%j-archer2-serial.out

module load PrgEnv-gnu

echo "=== MACHINE: ARCHER2 (SERIAL) ==="
echo "JobID: $SLURM_JOB_ID"
echo "NodeList: $SLURM_NODELIST"
echo "StartTime: $(date)"

cc -O2 -std=c11 -Wall -Wextra -pedantic predator_prey.c -o predator_prey_serial
srun -n 1 ./predator_prey_serial
