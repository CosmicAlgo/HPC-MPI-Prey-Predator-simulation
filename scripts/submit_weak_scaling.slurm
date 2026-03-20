#!/bin/bash
#SBATCH --job-name=pdp-weak-scale
#SBATCH --time=00:05:00
#SBATCH --nodes=1
#SBATCH --ntasks-per-node=128
#SBATCH --partition=standard
#SBATCH --qos=short
#SBATCH --output=slurm-%j-weak-scaling.out

# Weak scaling: keep work per rank roughly constant by running the same
# binary with more ranks. True weak scaling would grow the grid too, but
# since main.c uses fixed config we just vary ranks and observe the overhead.

module load PrgEnv-gnu
module load cray-mpich

echo "======== WEAK SCALING EXPERIMENT ========"
echo "Machine: ARCHER2"
echo "JobID: $SLURM_JOB_ID"
echo "Nodes: $SLURM_NODELIST"
echo "StartTime: $(date)"
echo ""

make clean
make CC=cc

echo "Config: grid=20, prey=400, preds=100, days=20, steps=50"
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
