find_package(MPI)
if(MPI_FOUND)
  add_executable(mpi_hello_world mpi_hello_world.cpp)
  target_link_libraries(mpi_hello_world PRIVATE MPI::MPI_CXX)
  set_target_properties(mpi_hello_world PROPERTIES OUTPUT_NAME
                                                   "lcw_mpi_hello_world")
  install(TARGETS mpi_hello_world RUNTIME)
endif()

if(MPI_FOUND AND LCW_TRY_ENABLE_BACKEND_MPI)
  add_lcw_executable(caller_owned_mpi caller_owned_mpi.cpp)
  target_link_libraries(caller_owned_mpi PRIVATE MPI::MPI_CXX)
  add_lcw_test(
    caller_owned_mpi
    LABELS
    mpi
    COMMANDS
    "${LCW_USE_CTEST_LAUNCHER} -n 2 ${LCW_USE_CTEST_ARGS} [TARGET] dup"
    "${LCW_USE_CTEST_LAUNCHER} -n 2 ${LCW_USE_CTEST_ARGS} [TARGET] split"
    "${LCW_USE_CTEST_LAUNCHER} -n 2 ${LCW_USE_CTEST_ARGS} [TARGET] world"
    "${LCW_USE_CTEST_LAUNCHER} -n 2 ${LCW_USE_CTEST_ARGS} [TARGET] dup serialized serialized"
  )
endif()
