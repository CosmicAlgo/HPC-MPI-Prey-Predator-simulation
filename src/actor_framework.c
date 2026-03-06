/*
 * actor_framework.c
 *
 * Generic runtime for actor based grid simulations over MPI.
 * All the code in this file deals with storing actors in a dynamic list,
 * splitting grid rows across MPI ranks, and migrating actors between
 * ranks using collective communication. Nothing here knows about
 * predators, prey, or any other domain specific concept.
 */

#include "actor_framework.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Print an error message and abort if the condition is true. */
static void fail_if(int condition, const char *message, MPI_Comm comm) {
  if (condition) {
    int rank = -1;
    MPI_Comm_rank(comm, &rank);
    fprintf(stderr, "Rank %d error: %s\n", rank, message);
    MPI_Abort(comm, 1);
  }
}

/* ----------------------------------------------------------------
   Dynamic list helpers
   ---------------------------------------------------------------- */

/* Grow the list capacity using a doubling strategy. Starting at 64
   if the list is empty, then doubling each time it fills up. */
static void actor_list_reserve(ActorList *list, int minCapacity) {
  if (list->capacity >= minCapacity) {
    return;
  }
  int newCapacity = list->capacity == 0 ? 64 : list->capacity;
  while (newCapacity < minCapacity) {
    newCapacity *= 2;
  }
  Actor *newData =
      (Actor *)realloc(list->data, (size_t)newCapacity * sizeof(Actor));
  if (!newData) {
    return;
  }
  list->data = newData;
  list->capacity = newCapacity;
}

/* Append one actor to the end of the list, growing if needed. */
static void actor_list_push(ActorList *list, Actor a, MPI_Comm comm) {
  if (list->size == list->capacity) {
    int oldCapacity = list->capacity;
    actor_list_reserve(list, oldCapacity == 0 ? 64 : oldCapacity * 2);
    fail_if(list->size == list->capacity,
            "Out of memory while growing actor list", comm);
  }
  list->data[list->size++] = a;
}

/* Grow the outgoing migration buffer for a specific destination rank. */
static void packet_buffer_reserve(ActorRuntime *rt, int rank, int minCapacity) {
  if (rt->outgoingCapacity[rank] >= minCapacity) {
    return;
  }
  int newCapacity =
      rt->outgoingCapacity[rank] == 0 ? 16 : rt->outgoingCapacity[rank];
  while (newCapacity < minCapacity) {
    newCapacity *= 2;
  }
  ActorPacket *newData = (ActorPacket *)realloc(
      rt->outgoing[rank], (size_t)newCapacity * sizeof(ActorPacket));
  fail_if(!newData, "Out of memory while growing migration buffer", rt->comm);
  rt->outgoing[rank] = newData;
  rt->outgoingCapacity[rank] = newCapacity;
}

/* ----------------------------------------------------------------
   Row partition
   ---------------------------------------------------------------- */

/* Work out which rows belong to a given rank. We divide gridSize rows
   as evenly as possible: the first 'remainder' ranks each get one extra
   row. For example, 20 rows across 8 ranks gives sizes [3,3,3,3,2,2,2,2]. */
static void compute_row_partition(int gridSize, int worldSize, int rank,
                                  int *rowStart, int *rowEnd) {
  const int baseRows = gridSize / worldSize;
  const int remainder = gridSize % worldSize;

  const int extra = rank < remainder ? 1 : 0;
  const int priorExtra = rank < remainder ? rank : remainder;

  *rowStart = rank * baseRows + priorExtra;
  *rowEnd = *rowStart + baseRows + extra;
}

void af_init(ActorRuntime *rt, MPI_Comm comm, int gridSize) {
  memset(rt, 0, sizeof(*rt));
  rt->comm = comm;
  rt->gridSize = gridSize;

  MPI_Comm_rank(comm, &rt->rank);
  MPI_Comm_size(comm, &rt->worldSize);

  fail_if(gridSize <= 0, "Grid size must be positive", comm);
  fail_if(rt->worldSize <= 0, "Invalid MPI world size", comm);

  compute_row_partition(gridSize, rt->worldSize, rt->rank, &rt->rowStart,
                        &rt->rowEnd);

  /* Each rank generates IDs that are unique across the whole job by
     starting at its own rank number and stepping by worldSize. */
  rt->nextIdSeed = (ActorId)rt->rank;

  /* One outgoing buffer per rank for migration packets. */
  rt->outgoing =
      (ActorPacket **)calloc((size_t)rt->worldSize, sizeof(ActorPacket *));
  rt->outgoingSize = (int *)calloc((size_t)rt->worldSize, sizeof(int));
  rt->outgoingCapacity = (int *)calloc((size_t)rt->worldSize, sizeof(int));

  fail_if(!rt->outgoing || !rt->outgoingSize || !rt->outgoingCapacity,
          "Failed to allocate runtime communication buffers", comm);
}

void af_free(ActorRuntime *rt) {
  free(rt->localActors.data);
  free(rt->pendingIncoming.data);

  if (rt->outgoing) {
    for (int r = 0; r < rt->worldSize; r++) {
      free(rt->outgoing[r]);
    }
  }

  free(rt->outgoing);
  free(rt->outgoingSize);
  free(rt->outgoingCapacity);

  memset(rt, 0, sizeof(*rt));
}

/* ----------------------------------------------------------------
   Ownership queries
   ---------------------------------------------------------------- */

/* Given a row y, compute which rank owns it in O(1) using the same
   formula as compute_row_partition. The idea is to invert the partition:
   each of the first 'remainder' ranks owns (baseRows+1) rows, and the
   rest own baseRows rows. We check which region y falls into and
   compute the rank directly rather than looping through all ranks. */
int af_owner_rank(const ActorRuntime *rt, int y) {
  int wrappedY = y % rt->gridSize;
  if (wrappedY < 0) {
    wrappedY += rt->gridSize;
  }

  const int baseRows = rt->gridSize / rt->worldSize;
  const int remainder = rt->gridSize % rt->worldSize;

  /* The first 'remainder' ranks each own (baseRows + 1) rows.
     The boundary between those ranks and the rest sits at
     remainder * (baseRows + 1). */
  int boundary = remainder * (baseRows + 1);

  if (wrappedY < boundary) {
    /* Falls in the region of ranks that got an extra row. */
    return wrappedY / (baseRows + 1);
  } else {
    /* Falls in the region of ranks with exactly baseRows rows. */
    if (baseRows == 0) {
      return rt->worldSize - 1;
    }
    return remainder + (wrappedY - boundary) / baseRows;
  }
}

bool af_row_is_local(const ActorRuntime *rt, int y) {
  int wrappedY = y % rt->gridSize;
  if (wrappedY < 0) {
    wrappedY += rt->gridSize;
  }
  return wrappedY >= rt->rowStart && wrappedY < rt->rowEnd;
}

/* ----------------------------------------------------------------
   Actor lifecycle
   ---------------------------------------------------------------- */

Actor *af_add_local_actor(ActorRuntime *rt, int kind, int x, int y) {
  fail_if(!af_row_is_local(rt, y), "Attempted to add non-local actor as local",
          rt->comm);

  Actor a;
  a.id = rt->nextIdSeed;
  rt->nextIdSeed +=
      rt->worldSize; /* stride by worldSize so IDs never collide */
  a.kind = kind;
  a.x = x;
  a.y = y;
  a.alive = true;

  actor_list_push(&rt->localActors, a, rt->comm);
  return &rt->localActors.data[rt->localActors.size - 1];
}

void af_mark_dead(Actor *a) { a->alive = false; }

/* ----------------------------------------------------------------
   Migration
   ---------------------------------------------------------------- */

/* Save a copy of the actor into the outgoing buffer for a given rank.
   The actual send happens later in af_exchange_migrations. */
void af_queue_migration(ActorRuntime *rt, const Actor *a, int destinationRank) {
  fail_if(destinationRank < 0 || destinationRank >= rt->worldSize,
          "Invalid destination rank", rt->comm);

  const int size = rt->outgoingSize[destinationRank];
  packet_buffer_reserve(rt, destinationRank, size + 1);

  ActorPacket p;
  p.id = a->id;
  p.kind = a->kind;
  p.x = a->x;
  p.y = a->y;

  rt->outgoing[destinationRank][size] = p;
  rt->outgoingSize[destinationRank] = size + 1;
}

/* Remove all dead actors from the local list by shifting live ones
   forward. This keeps the list compact without wasting memory. */
void af_compact_local(ActorRuntime *rt) {
  int writeIndex = 0;
  for (int readIndex = 0; readIndex < rt->localActors.size; readIndex++) {
    Actor a = rt->localActors.data[readIndex];
    if (a.alive) {
      rt->localActors.data[writeIndex++] = a;
    }
  }
  rt->localActors.size = writeIndex;
}

/* Exchange all queued migration packets between all ranks.
   The protocol is:
     1. Pack outgoing buffers into one flat send array.
     2. Use Alltoall to tell every rank how many packets to expect.
     3. Use Alltoallv to send the actual packet data.
     4. Unpack received packets into the local actor list.
     5. Clear outgoing buffers for the next round. */
void af_exchange_migrations(ActorRuntime *rt) {
  int *sendCounts = (int *)calloc((size_t)rt->worldSize, sizeof(int));
  int *recvCounts = (int *)calloc((size_t)rt->worldSize, sizeof(int));
  int *sendDispls = (int *)calloc((size_t)rt->worldSize, sizeof(int));
  int *recvDispls = (int *)calloc((size_t)rt->worldSize, sizeof(int));

  fail_if(!sendCounts || !recvCounts || !sendDispls || !recvDispls,
          "Failed to allocate migration metadata", rt->comm);

  /* Step 1: pack outgoing packets into a flat array. */
  int totalSendPackets = 0;
  for (int r = 0; r < rt->worldSize; r++) {
    sendCounts[r] = rt->outgoingSize[r];
    sendDispls[r] = totalSendPackets;
    totalSendPackets += sendCounts[r];
  }

  ActorPacket *packedSend = NULL;
  if (totalSendPackets > 0) {
    packedSend =
        (ActorPacket *)malloc((size_t)totalSendPackets * sizeof(ActorPacket));
    fail_if(!packedSend, "Failed to allocate packed send buffer", rt->comm);

    for (int r = 0; r < rt->worldSize; r++) {
      if (sendCounts[r] > 0) {
        memcpy(packedSend + sendDispls[r], rt->outgoing[r],
               (size_t)sendCounts[r] * sizeof(ActorPacket));
      }
    }
  }

  /* Step 2: exchange counts so each rank knows how much data to expect. */
  MPI_Alltoall(sendCounts, 1, MPI_INT, recvCounts, 1, MPI_INT, rt->comm);

  int totalRecvPackets = 0;
  for (int r = 0; r < rt->worldSize; r++) {
    recvDispls[r] = totalRecvPackets;
    totalRecvPackets += recvCounts[r];
  }

  ActorPacket *packedRecv = NULL;
  if (totalRecvPackets > 0) {
    packedRecv =
        (ActorPacket *)malloc((size_t)totalRecvPackets * sizeof(ActorPacket));
    fail_if(!packedRecv, "Failed to allocate packed recv buffer", rt->comm);
  }

  /* Step 3: send the actual packet data using byte counts because
     we are sending the raw struct bytes with MPI_BYTE. */
  int *sendBytes = (int *)calloc((size_t)rt->worldSize, sizeof(int));
  int *recvBytes = (int *)calloc((size_t)rt->worldSize, sizeof(int));
  int *sendByteDispls = (int *)calloc((size_t)rt->worldSize, sizeof(int));
  int *recvByteDispls = (int *)calloc((size_t)rt->worldSize, sizeof(int));

  fail_if(!sendBytes || !recvBytes || !sendByteDispls || !recvByteDispls,
          "Failed to allocate byte metadata", rt->comm);

  for (int r = 0; r < rt->worldSize; r++) {
    sendBytes[r] = sendCounts[r] * (int)sizeof(ActorPacket);
    recvBytes[r] = recvCounts[r] * (int)sizeof(ActorPacket);
    sendByteDispls[r] = sendDispls[r] * (int)sizeof(ActorPacket);
    recvByteDispls[r] = recvDispls[r] * (int)sizeof(ActorPacket);
  }

  MPI_Alltoallv((void *)packedSend, sendBytes, sendByteDispls, MPI_BYTE,
                (void *)packedRecv, recvBytes, recvByteDispls, MPI_BYTE,
                rt->comm);

  /* Step 4: unpack received packets into the local actor list. */
  for (int i = 0; i < totalRecvPackets; i++) {
    ActorPacket p = packedRecv[i];
    Actor a;
    a.id = p.id;
    a.kind = p.kind;
    a.x = p.x;
    a.y = p.y;
    a.alive = true;
    actor_list_push(&rt->pendingIncoming, a, rt->comm);
  }

  for (int i = 0; i < rt->pendingIncoming.size; i++) {
    actor_list_push(&rt->localActors, rt->pendingIncoming.data[i], rt->comm);
  }
  rt->pendingIncoming.size = 0;

  /* Step 5: clear outgoing buffers ready for next round. */
  for (int r = 0; r < rt->worldSize; r++) {
    rt->outgoingSize[r] = 0;
  }

  free(sendCounts);
  free(recvCounts);
  free(sendDispls);
  free(recvDispls);
  free(sendBytes);
  free(recvBytes);
  free(sendByteDispls);
  free(recvByteDispls);
  free(packedSend);
  free(packedRecv);
}
