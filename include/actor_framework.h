/*
 * actor_framework.h
 *
 * Generic actor runtime for grid based distributed simulations.
 * This file only contains the mechanism for storing actors, figuring out
 * which MPI rank owns which rows of the grid, and moving actors between
 * ranks when they cross row boundaries. There is no problem specific
 * logic here (predator/prey rules live elsewhere).
 */

#ifndef ACTOR_FRAMEWORK_H
#define ACTOR_FRAMEWORK_H

#include <mpi.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef long long ActorId;

/* A single actor sitting on the grid. 'kind' is an integer tag that the
   problem layer can interpret however it wants (e.g. 0 = prey, 1 = predator). */
typedef struct {
    ActorId id;
    int kind;
    int x;
    int y;
    bool alive;
} Actor;

/* Lightweight struct used when sending an actor to another rank.
   We leave out the 'alive' flag because migrated actors are always alive. */
typedef struct {
    ActorId id;
    int kind;
    int x;
    int y;
} ActorPacket;

/* Growable array of actors. Works like a simple dynamic vector. */
typedef struct {
    Actor *data;
    int size;
    int capacity;
} ActorList;

/* The main runtime state for the actor framework on one MPI rank.
   Rows of the grid are split across ranks: this rank owns rows
   [rowStart, rowEnd). outgoing buffers hold actors that need to
   be sent to other ranks at the next exchange step. */
typedef struct {
    MPI_Comm comm;
    int rank;
    int worldSize;
    int gridSize;
    int rowStart;       /* first row this rank owns (inclusive) */
    int rowEnd;         /* one past the last row this rank owns */
    ActorId nextIdSeed; /* used to generate unique IDs across all ranks */
    ActorList localActors;
    ActorList pendingIncoming;

    /* per rank outgoing migration buffers */
    ActorPacket **outgoing;
    int *outgoingSize;
    int *outgoingCapacity;
} ActorRuntime;

/* Set up the runtime: compute row partition, allocate buffers. */
void af_init(ActorRuntime *rt, MPI_Comm comm, int gridSize);

/* Free all memory owned by the runtime. */
void af_free(ActorRuntime *rt);

/* Return which rank owns the given row (handles wrapping). */
int af_owner_rank(const ActorRuntime *rt, int y);

/* Check whether the given row belongs to this rank. */
bool af_row_is_local(const ActorRuntime *rt, int y);

/* Create a new actor on this rank and return a pointer to it. */
Actor *af_add_local_actor(ActorRuntime *rt, int kind, int x, int y);

/* Flag an actor as dead so it gets removed at the next compact. */
void af_mark_dead(Actor *a);

/* Queue an actor for migration to another rank. */
void af_queue_migration(ActorRuntime *rt, const Actor *a, int destinationRank);

/* Send all queued actors to their destination ranks and receive
   incoming actors from other ranks. Uses MPI_Alltoallv. */
void af_exchange_migrations(ActorRuntime *rt);

/* Remove dead actors from the local list (compaction). */
void af_compact_local(ActorRuntime *rt);

#ifdef __cplusplus
}
#endif

#endif
