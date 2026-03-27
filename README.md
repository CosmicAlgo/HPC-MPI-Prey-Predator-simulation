# Distributed Actor Simulation (MPI)

A high-performance, parallel predator-prey simulation built on a generic 2D actor framework using C and MPI. Designed with a strict separation of **Mechanism** (the distributed runtime) and **Policy** (the simulation rules) to ensure modularity and scalability.

---

## 🚀 Key Features

- **Architectural Separation:** A reusable `actor_framework` mechanism that handles grid partitioning, actor migration, and state synchronization, independent of the model logic.
- **O(1) Owner Resolution:** Optimized rank lookup using arithmetic partitioning instead of linear scans ($O(N)$), enabling efficient scaling to large numbers of MPI ranks.
- **Deterministic Parallelism:** Uses a hash-based coordinate generation strategy ensuring byte-identical initial populations across arbitrary rank counts and different HPC hardware (AMD EPYC vs. Intel Xeon).
- **Automated Migration:** Seamlessly handles actor movement across rank boundaries using non-blocking MPI communication and `MPI_Alltoallv`.
- **Memory Efficiency:** Implements in-place memory compaction to mitigate heap fragmentation during high-churn simulation phases.

---

## 🏗️ Architecture

The simulation follows a **Mechanism/Policy** design pattern:

- **The Mechanism (`src/actor_framework.c`):** Manages the distributed runtime. It partitions the 2D grid into horizontal row slices and provides a generic API for adding, moving, and syncing "actors" across nodes.
- **The Policy (`src/predator_prey_*.c`):** Implements the specific Lotka-Volterra dynamics (predation, reproduction, death). This layer sits on top of the framework, making it trivial to swap the predator-prey model for any other grid-based simulation (e.g., Ising model, Conway's Life).

---

## 📊 Performance & Scaling

Validated on enterprise HPC clusters (**ARCHER2** and **Cirrus**):
- **Super-linear Speedup:** Observed during strong scaling tests due to L3 cache residency effects as the local problem size fits into the CPU cache.
- **Cross-Platform Portability:** Verified byte-identical results between AMD (Cray) and Intel (SGI) environments.

For a deep dive into the performance analysis, see [PERFORMANCE.md](docs/PERFORMANCE.md) or the [Technical Whitepaper](docs/technical-whitepaper.pdf).

---

## 🛠️ Getting Started

### Prerequisites

- MPI implementation (e.g., OpenMPI, MPICH, or Cray-MPICH)
- C11 compliant compiler (GCC 11+ recommended)
- `make`

### Building

```bash
make
```

### Running

To run a simulation with 4 ranks:

```bash
mpirun -np 4 ./predator_prey_sim
```

---

## 📂 Project Structure

- `src/`: Implementation files (.c)
- `include/`: Header files (.h)
- `scripts/`: SLURM deployment scripts and Python utilities
- `docs/`: Technical documentation and performance reports
- `visualizer/`: Web-based simulation playback dashboard (open `index.html` in a browser)

---

## 🎨 Visualization

Two ways to visualize results:

1. **Web Dashboard:** Open `visualizer/index.html` for population charts.
2. **GPU Grid Viewer:** Open `visualizer/grid.html` for high-performance WebGL-based spatial visualization.
3. **Python Animation:**
   ```bash
   python scripts/visualize_sim.py
   ```

---

## 💻 Local Development (CMake)

While the project is optimized for HPC clusters using `Make`, you can also build it locally using **CMake**:

```bash
mkdir build && cd build
cmake ..
make
```

> [!NOTE]
> Local builds require an MPI implementation (like OpenMPI or MS-MPI) to be installed on your systems.

---

## 🛠️ Getting Started & Deployment

For detailed instructions on running the simulation locally (Windows/macOS), deploying to HPC clusters (ARCHER2/Cirrus), and hosting the visualizer on GitHub Pages, see the [Deployment Guide](docs/DEPLOYMENT.md).

---

## 🎓 Academic History

This project originated as a submission for the *Parallel Design Patterns* course at the University of Edinburgh (EPCC). It was refactored for the portfolio to demonstrate production-grade C/MPI engineering and distributed systems design.
