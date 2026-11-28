// Runs LCW's MPI backend inside a program that initializes and finalizes MPI
// itself.
//
// Usage: lcw_caller_owned_mpi [mode] [mpi_level] [lcw_level] [rounds]
//   mode dup:   LCW runs on a duplicate of MPI_COMM_WORLD (default).
//   mode split: LCW runs separately on the even and the odd world ranks, with
//               the ranks of each half in reverse order.
//   mode world: the program calls lcw::initialize(lcw::backend_t::MPI).
//   mpi_level:  the level the program asks of MPI_Init_thread.
//   lcw_level:  the level passed to lcw::initialize_mpi.
//   Levels are single, funneled, serialized or multiple (default multiple).
//   rounds:     how many times to initialize and finalize LCW (default 2).
#include <mpi.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "lcw.hpp"
#include "lcw_mpi.hpp"

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      MPI_Abort(MPI_COMM_WORLD, 1);                                            \
    }                                                                          \
  } while (0)

static int parse_level(const char* s)
{
  if (strcmp(s, "single") == 0) return MPI_THREAD_SINGLE;
  if (strcmp(s, "funneled") == 0) return MPI_THREAD_FUNNELED;
  if (strcmp(s, "serialized") == 0) return MPI_THREAD_SERIALIZED;
  if (strcmp(s, "multiple") == 0) return MPI_THREAD_MULTIPLE;
  fprintf(stderr, "unknown thread level %s\n", s);
  exit(1);
}

static void wait_one(lcw::device_t device, lcw::comp_t cq,
                     lcw::request_t* request)
{
  while (!lcw::poll_cq(cq, request)) lcw::do_progress(device);
}

// One send/recv and one put around the ring of LCW ranks.
static void exchange(int64_t marker)
{
  const lcw::tag_t tag = 7;
  int64_t rank = lcw::get_rank();
  int64_t nranks = lcw::get_nranks();
  int64_t next = (rank + 1) % nranks;
  int64_t prev = (rank + nranks - 1) % nranks;
  lcw::comp_t put_cq = lcw::alloc_cq();
  lcw::device_t device = lcw::alloc_device(64, put_cq);
  lcw::comp_t cq = lcw::alloc_cq();
  int64_t sbuf[2] = {rank, marker};
  int64_t rbuf[2] = {-1, -1};
  lcw::request_t request;

  while (!lcw::recv(device, prev, tag, rbuf, sizeof(rbuf), cq, nullptr))
    lcw::do_progress(device);
  while (!lcw::send(device, next, tag, sbuf, sizeof(sbuf), cq, nullptr))
    lcw::do_progress(device);
  for (int i = 0; i < 2; ++i) {
    wait_one(device, cq, &request);
    if (request.op == lcw::op_t::RECV) {
      CHECK(request.rank == prev);
      CHECK(request.tag == tag);
      CHECK(request.length == sizeof(rbuf));
    } else {
      CHECK(request.op == lcw::op_t::SEND);
    }
  }
  CHECK(rbuf[0] == prev && rbuf[1] == marker);

  while (!lcw::put(device, next, sbuf, sizeof(sbuf), cq, nullptr))
    lcw::do_progress(device);
  wait_one(device, cq, &request);
  CHECK(request.op == lcw::op_t::PUT);
  wait_one(device, put_cq, &request);
  CHECK(request.op == lcw::op_t::PUT_SIGNAL);
  CHECK(request.rank == prev);
  CHECK(request.length == sizeof(sbuf));
  CHECK(static_cast<int64_t*>(request.buffer)[0] == prev);
  CHECK(static_cast<int64_t*>(request.buffer)[1] == marker);
  free(request.buffer);

  lcw::barrier(device);
  lcw::free_cq(cq);
  lcw::free_device(device);
  lcw::free_cq(put_cq);
}

int main(int argc, char** argv)
{
  const char* mode = argc > 1 ? argv[1] : "dup";
  int mpi_level = parse_level(argc > 2 ? argv[2] : "multiple");
  int lcw_level = parse_level(argc > 3 ? argv[3] : "multiple");
  int rounds = argc > 4 ? atoi(argv[4]) : 2;

  int provided, world_rank, world_size;
  MPI_Init_thread(&argc, &argv, mpi_level, &provided);
  MPI_Comm_rank(MPI_COMM_WORLD, &world_rank);
  MPI_Comm_size(MPI_COMM_WORLD, &world_size);

  // LCW must not match this wildcard receive on MPI_COMM_WORLD.
  int probe = -1;
  MPI_Request probe_req;
  MPI_Irecv(&probe, 1, MPI_INT, MPI_ANY_SOURCE, MPI_ANY_TAG, MPI_COMM_WORLD,
            &probe_req);

  for (int round = 0; round < rounds; ++round) {
    int expected_rank = world_rank, expected_size = world_size;
    // The same on all ranks of one LCW instance.
    int color = 0;
    if (strcmp(mode, "world") == 0) {
      lcw::initialize(lcw::backend_t::MPI);
    } else {
      MPI_Comm comm;
      if (strcmp(mode, "split") == 0) {
        color = world_rank % 2;
        MPI_Comm_split(MPI_COMM_WORLD, color, -world_rank, &comm);
      } else {
        CHECK(strcmp(mode, "dup") == 0);
        MPI_Comm_dup(MPI_COMM_WORLD, &comm);
      }
      MPI_Comm_rank(comm, &expected_rank);
      MPI_Comm_size(comm, &expected_size);
      lcw::initialize_mpi(comm, lcw_level);
      // LCW keeps its own duplicate.
      MPI_Comm_free(&comm);
    }
    CHECK(lcw::get_rank() == expected_rank);
    CHECK(lcw::get_nranks() == expected_size);
    exchange(round * 1000 + color);
    exchange(round * 1000 + 500 + color);
    lcw::finalize();

    int finalized, flag;
    MPI_Finalized(&finalized);
    CHECK(!finalized);
    MPI_Test(&probe_req, &flag, MPI_STATUS_IGNORE);
    CHECK(!flag);
    MPI_Barrier(MPI_COMM_WORLD);
  }

  int one = 1;
  MPI_Send(&one, 1, MPI_INT, world_rank, 0, MPI_COMM_WORLD);
  MPI_Wait(&probe_req, MPI_STATUS_IGNORE);
  CHECK(probe == 1);
  MPI_Barrier(MPI_COMM_WORLD);
  MPI_Finalize();
  if (world_rank == 0)
    printf("caller_owned_mpi %s: OK (%d ranks, %d rounds)\n", mode, world_size,
           rounds);
  return 0;
}
