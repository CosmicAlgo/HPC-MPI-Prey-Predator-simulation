#!/bin/bash
#SBATCH --job-name=pdp-strong-scale
#SBATCH --time=00:05:00
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=128
#SBATCH --partition=standard
#SBATCH --qos=short
#SBATCH --output=slurm-%j-strong-scaling.out

# Strong scaling: fixed problem size, increasing MPI ranks.
# 1 node with 128 cores covers all rank counts we need.

module load PrgEnv-gnu
module load cray-mpich

echo "======== STRONG SCALING EXPERIMENT ========"
echo "Machine: ARCHER2"
echo "JobID: $SLURM_JOB_ID"
echo "Nodes: $SLURM_NODELIST"
echo "StartTime: $(date)"
echo ""

make clean
make CC=cc

echo "Config: grid=40, prey=2000, preds=500, days=10, steps=50"
echo ""

for NRANKS in 1 2 4 8 16 32 64 128; do
    echo "--- ranks=$NRANKS ---"
    START=$(date +%s%N)
    srun --ntasks=$NRANKS ./predator_prey_mpi 2>&1 | tail -1
    END=$(date +%s%N)
    ELAPSED=$(( (END - START) / 1000000 ))
    echo "time_ms=$ELAPSED"
    echo ""
done

echo "======== DONE ========"
echo "EndTime: $(date)"
