# System Architecture: Mechanism vs Policy

The core design philosophy of this simulation is the strict separation between the **Mechanism** (the distributed actor framework) and the **Policy** (the predator-prey model logic).

## 1. The Actor Framework (Mechanism)

Located in `src/actor_framework.c` and `include/actor_framework.h`, this layer provides the infrastructure for any grid-based distributed simulation. It handles the "heavy lifting" of MPI-based parallelism:

- **Row Partitioning:** The 2D grid is partitioned into horizontal slices. Each MPI rank is responsible for a continuous range of rows.
- **Actor Management:** Actors are stored in a compact, growable dynamic list (`ActorList`). This allows for efficient iteration and memory usage.
- **Migration Logic:** When an actor moves across a row boundary, the framework detects the "owner rank" and queues the actor for migration.
- **Synchronization:** Uses `MPI_Alltoallv` for efficient, bulk-exchange of actor data between nodes.
- **ID Generation:** Generates globally unique 64-bit IDs for every actor without requiring centralized coordination.

## 2. The Simulation Model (Policy)

The predator-prey logic resides in `src/predator_prey_*.c`. This layer treats the framework as a black box. It simply:
- Defines what an actor "is" (Prey or Predator).
- Defines how actors move (Random Walk).
- Implements interaction rules (Predation, Reproduction, Death).
- Enforces local cell capacity.

By keeping the simulation logic separate, the underlying framework can be reused for other grid simulations (e.g., forest fire models, disease spreads, or cellular automata) by simply swapping out the policy layer.

## 3. Optimizations

### O(1) Rank Lookup
In many distributed grid simulations, finding which rank owns a specific coordinate involves a linear search or a lookup table. This implementation uses a deterministic arithmetic formula based on the grid size and rank count to resolve owners in $O(1)$ time, significantly reducing overhead as the system scales to hundreds of ranks.

### In-place Compaction
To minimize memory allocation overhead, the framework uses an in-place compaction algorithm to remove "dead" actors. This keeps the actor lists dense, improving cache locality during the simulation's computation phases.
