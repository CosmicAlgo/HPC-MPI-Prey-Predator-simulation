# 🌊 MPI-Parallelized Actor Framework

## *High-Performance Predator-Prey Simulation (60x60 Grid)*

[![HPC Dashboard](https://img.shields.io/badge/Live_Demo-HPC_Dashboard-38bdf8?style=for-the-badge&logo=visual-studio-code)](visualizer/grid.html)
[![MPI](https://img.shields.io/badge/Parallel-MPI-blue?style=for-the-badge)](https://www.mpi-forum.org/)

A distributed, high-scalability Predator-Prey simulation built with a custom **C/MPI Actor Framework**. Optimized for large-scale clusters (validated on ARCHER2/Cirrus), this project demonstrates advanced concepts in distributed state synchronization, domain decomposition, and performance engineering.

---

## ⚡ Quick Links

- **[Live Interactive Simulation](visualizer/grid.html)**: Zero-friction WebGL dashboard for real-time visualization.
- **[Population Analytics](visualizer/index.html)**: Statistical breakdown of distributed population stable cycles.
- **[Architecture Deep-Dive](#architecture-deep-dive)**: Technical breakdown of ghost cells and domain-decomposition.

---

## Architecture Deep-Dive

This project solves the "N-body" complexity of spatial simulations in a distributed environment using several advanced HPC strategies:

### 1. Domain Decomposition (1D Row Slicing)

To minimize the communication-to-computation ratio, the 2D grid is partitioned into horizontal slices distributed across MPI ranks. This ensures that each rank only needs to communicate with its immediate neighbors (North/South), significantly reducing the overhead of global synchronization.

### 2. Halo Exchange & Ghost Cells

Cross-rank actor migration is handled via a **Ghost Cell** mechanism. When an actor moves across a boundary, it is buffered into a "migration sector" and dispatched via asynchronous `MPI_Isend` patterns, ensuring that the network overhead is overlapped with local simulation logic.

### 3. Mechanism vs. Policy Pattern

The engine is split into two distinct layers:

- **Mechanism (`actor_framework`)**: Handles grid partitioning, rank lookup ($O(1)$ arithmetic resolution), and MPI communication.
- **Policy (`predator_prey_model`)**: Defines the Lotka-Volterra movement and interaction rules.

This separation allows the core engine to be reused for any grid-based physical simulation (e.g., fluid dynamics, forest fires) without touching the MPI synchronization code.

### 4. Deterministic Parallelism

The simulation uses a hash-based coordinate seeding strategy. This ensures that a 60x60 simulation produces **byte-identical** results whether it is run on 1 rank or 128 ranks, a critical requirement for HPC validation.

---

## 🛠️ Build & Execution

### Local Development (Windows/Linux/macOS)
The simulation can be built using **CMake** or the provided **Makefile**. Standard MPI implementations (MS-MPI, OpenMPI, MPICH) are supported.

```powershell
mkdir build && cd build
cmake ..
cmake --build . --config Release
# Run with 4 ranks (Windows/MSVC)
mpiexec -n 4 Debug\predator_prey_sim.exe
# Run with 4 ranks (Linux/macOS)
mpiexec -n 4 predator_prey_sim
```

### Telemetry Export

The simulation exports a detailed JSON trace (`sim_telemetry.json`) which can be auto-loaded into the provided web visualizers for post-hoc analysis.

---

## 📊 Visualisation

The project includes a premium **WebGL-based dashboard** located in `/visualizer`. 

- **Auto-loading**: The dashboard is configured to automatically fetch `demo_telemetry.json` for immediate recruiter review.
- **Emoji Rendering**: Professional use of iconography (🐇/🐺) to make complex population dynamics immediately intuitive.
- **Responsive Analytics**: Real-time Chart.js integration for population curve analysis.

---

### HPC Deployment
For enterprise clusters (ARCHER2/Cirrus), use the provided SLURM scripts in `/scripts`. The framework is optimized for Cray-MPICH and SGI-MPT environments.

---

## 📂 Project Structure

- `src/`: Core implementation of the Distributed Actor Runtime and Physics Models.
- `include/`: API definitions for the Framework and Model layers.
- `visualizer/`: WebGL-based spatial dashboard and Chart.js analytics engine.
- `scripts/`: Batch job scripts, Python post-processing, and performance measurement tools.
- `docs/`: Technical whitepapers, performance scaling reports, and deployment guides.

---

## 🎓 Academic Context

This project originated at the **University of Edinburgh (EPCC)** as a research submission for *Parallel Design Patterns*. It has been refactored into a production-grade portfolio piece to demonstrate expertise in C11, MPI collective operations, and high-scalability distributed systems.

---

*Built for the High-Performance Computing Portfolio.*
