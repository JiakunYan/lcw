# Lightweight Communication Wrapper (LCW)
A flexible communication wrapper layer.

## Authors

- \@JiakunYan (jiakunyan1998@gmail.com)

## Overview

The Lightweight Communication Wrapper (LCW) is designed to be a common denominator of multiple communication 
libraries. It is originated as a minimum communication interface to efficiently support 
Asynchronous Many-Task Systems (AMTs) while with the expectation to also be applicable to a broad array of
applications. It can also be viewed as a testbed to evaluate different communication libraries in the contexts
of multithreaded, irregular, fine-grained communications. The major features of its API includes
- Communication backend selection during runtime.
- The communication device abstraction.
- One-sided dynamic put primitives.
- Two-sided send/recv primitives.
- Queue-based completion notification mechanisms.
- Explicit progress functions.

The actual API and (some) documentation are located in [lcw.hpp](src/api/lcw.hpp).

Currently, it has the following communication backend implementation
- [MPI](https://www.mpi-forum.org/)
- [LCI](https://github.com/uiuc-hpc/LC) 

Currently, it supports the following clients
- [HPX](https://github.com/STEllAR-GROUP/hpx) (The HPX/LCW backend sits in a 
  [special fork branch](https://github.com/uiuc-hpc/hpx/tree/lcw-pp). It has 
  not been merged to the HPX master branch.)

## Installation
LCW depends on LCT (The Lightweight Communication Tools), which is co-located with 
[LCI](https://github.com/uiuc-hpc/LC) (Check LCI's `LCI_WITH_LCT_ONLY` cmake variable).
LCT does not have any special dependents and should be easy to install.

After that,
```
cmake .
make
make install
```

### Important CMake variables
- `CMAKE_INSTALL_PREFIX=/path/to/install`: Where to install LCW
  - This is the same across all the cmake projects.
- `LCW_DEBUG=ON/OFF`: Enable/disable the debug mode (more assertions and logs).
  The default value is `OFF`.
- `LCW_TRY_ENABLE_BACKEND_LCI`: whether to try to find LCI and, if found, enable the LCI backend.
  The default value is `ON`.
- `LCW_TRY_ENABLE_BACKEND_MPI`: whether to try to find MPI and, if found, enable the MPI backend.
  The default value is `ON`.

## Run LCI applications

We use the same mechanisms as MPI to launch LCW processes, so you can use the same way
you run MPI applications to run LCW applications. Typically, it would be `mpirun` or
`srun`. For example,
```
mpirun -n 2 ./hello_world
```
or
```
srun -n 2 ./hello_world
```

## Use LCW in a program that owns MPI

With the MPI backend, `lcw::initialize()` calls `MPI_Init_thread` (asking for
`MPI_THREAD_MULTIPLE`) only if MPI is not initialized yet, and `lcw::finalize()`
calls `MPI_Finalize` only in that case. If the program has initialized MPI,
LCW checks the thread level with `MPI_Query_thread`, communicates on duplicates
of `MPI_COMM_WORLD`, and leaves `MPI_Finalize` to the program.

To run LCW on another communicator, include `lcw_mpi.hpp` (it needs `mpi.h`;
`lcw.hpp` does not) and call
```
lcw::initialize_mpi(comm);                          // needs MPI_THREAD_MULTIPLE
lcw::initialize_mpi(comm, MPI_THREAD_SERIALIZED);   // see below
```
The program must initialize MPI first. LCW duplicates `comm`, so the program
may free `comm` afterwards; LCW ranks are ranks in `comm`. `lcw::finalize()`
frees all communicators LCW created and does not call `MPI_Finalize`, after
which the program may keep using MPI and may initialize LCW again.

LCW makes MPI calls only from the threads that call LCW functions, and it does
not serialize them. Pass `MPI_THREAD_SERIALIZED` only if the program calls LCW
and MPI from one thread at a time, or `MPI_THREAD_FUNNELED` only if it calls
them only from the thread that initialized MPI.

See [caller_owned_mpi.cpp](examples/mpi/caller_owned_mpi.cpp) for an example.

## Write an LCI program

See [examples](examples) for some example code.

See [lcw.hpp](src/api/lcw.hpp) for public APIs.