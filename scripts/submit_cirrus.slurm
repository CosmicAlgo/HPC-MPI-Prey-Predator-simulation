#!/bin/bash
set -euo pipefail
#SBATCH --job-name=predator-prey
#SBATCH --time=00:05:00
#SBATCH --nodes=2
#SBATCH --exclusive
#SBATCH --ntasks-per-node=4
#SBATCH --partition=standard
#SBATCH --output=slurm-%j-cirrus.out

module load PrgEnv-gnu
module load cray-mpich

echo "=== MACHINE: CIRRUS ==="
echo "JobID: $SLURM_JOB_ID"
echo "NodeList: $SLURM_NODELIST"
echo "StartTime: $(date)"
grep '^SRCS' Makefile

make clean
make CC=cc
srun ./predator_prey_sim
