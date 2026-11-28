#ifndef LCW_LCW_MPI_HPP
#define LCW_LCW_MPI_HPP

/**
 * @file lcw_mpi.hpp
 * @brief LCW calls that take MPI types. Include it only in programs that use
 * MPI themselves; lcw.hpp does not need mpi.h.
 */

#include <mpi.h>
#include "lcw.hpp"

#ifndef LCW_ENABLE_BACKEND_MPI
#error "LCW was built without the MPI backend"
#endif

namespace lcw
{
/**
 * @ingroup LCW_SETUP
 * @brief Initialize the LCW runtime with the MPI backend on a communicator
 * owned by the caller.
 *
 * The caller must have initialized MPI. LCW checks the thread level with
 * MPI_Query_thread and fails if it is below @p thread_level. LCW duplicates
 * @p comm, so the caller may free @p comm after this call, and LCW ranks are
 * ranks in @p comm. lcw::finalize frees LCW's communicators and does not call
 * MPI_Finalize.
 *
 * @param comm the communicator LCW runs on.
 * @param thread_level the MPI thread level LCW needs. LCW calls MPI only from
 * the threads that call LCW functions, without a lock of its own, so a lower
 * level than MPI_THREAD_MULTIPLE is correct only if the program calls LCW and
 * MPI from one thread at a time (MPI_THREAD_SERIALIZED) or only from the
 * thread that initialized MPI (MPI_THREAD_FUNNELED).
 */
LCW_API void initialize_mpi(MPI_Comm comm,
                            int thread_level = MPI_THREAD_MULTIPLE);
}  // namespace lcw

#endif  // LCW_LCW_MPI_HPP
