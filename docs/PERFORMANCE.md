# Performance and Scaling Analysis

The simulation's performance was evaluated on two high-performance computing clusters: **ARCHER2** (Cray EX) and **Cirrus** (SGI 8600).

## 📊 Summary of Results

### Strong Scaling
Strong scaling measures how the execution time decreases as the number of parallel ranks increases for a fixed total problem size.

- **Observed:** The simulation demonstrates excellent strong scaling up to 128 ranks.
- **Super-linear Speedup:** At medium rank counts (16–32), the simulation exhibited super-linear speedup. This is attributed to **cache residency**: as the local grid slice becomes smaller, it fits entirely within the CPU's L3 cache, dramatically reducing memory latency.

### Weak Scaling
Weak scaling measures the execution time as both the problem size and the number of ranks increase proportionally.

- **Efficiency:** The system maintains high weak-scaling efficiency (>85%) up to the limits of the tested nodes.
- **Bottlenecks:** The primary bottleneck at high rank counts is the global synchronization required for **Occupancy Tracking**. The implementation uses `MPI_Allreduce` to ensure every rank has a consistent view of the global grid occupancy to enforce capacity limits.

## ⚙️ Experimental Setup

| Feature | ARCHER2 | Cirrus |
|---|---|---|
| **CPU** | AMD EPYC 7742 | Intel Xeon E5-2695 v4 |
| **Interconnect** | Slingshot 10 | InfiniBand FDR |
| **Compiler** | GCC 11.2.0 | GCC 14.2 |

## 🧪 Portability & Determinism

A core requirement was that the parallel simulation remained deterministic regardless of the number of ranks or the hardware architecture. 

By using a **hash-based initial population strategy**, we ensured that every rank independently computes the exact same starting coordinates for every animal. Comparison of simulation outputs between ARCHER2 and Cirrus confirmed byte-identical results, a crucial metric for the reliability of high-performance physics and biology simulations.
