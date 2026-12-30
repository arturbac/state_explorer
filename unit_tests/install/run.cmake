# Installs the component state_explorer into WORK_DIRECTORY/prefix, builds the program of this directory against it and
# runs the program. Every failed step ends the test.

# Only the directories of the test: the build of a package can have DESTDIR set.
unset(ENV{DESTDIR})
file(REMOVE_RECURSE ${WORK_DIRECTORY})
execute_process(
  COMMAND ${CMAKE_COMMAND} --install ${BUILD_DIRECTORY} --prefix ${WORK_DIRECTORY}/prefix --component state_explorer
  COMMAND_ERROR_IS_FATAL ANY)
execute_process(
  COMMAND
    ${CMAKE_COMMAND} -S ${CMAKE_CURRENT_LIST_DIR} -B ${WORK_DIRECTORY}/build -G ${GENERATOR}
    -DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM} -DCMAKE_CXX_COMPILER=${COMPILER} -DCMAKE_BUILD_TYPE=${BUILD_TYPE}
    "-DCMAKE_CXX_FLAGS=${FLAGS}" "-DCMAKE_EXE_LINKER_FLAGS=${LINKER_FLAGS}"
    -DCMAKE_PREFIX_PATH=${WORK_DIRECTORY}/prefix -DBoost_DIR=${BOOST_DIRECTORY} -DSTATE_EXPLORER_VERSION=${VERSION}
    -DSIMPLE_ENUM_INCLUDE=${SIMPLE_ENUM_INCLUDE} -DSMALL_VECTORS_DIRECTORY=${SMALL_VECTORS_DIRECTORY}
    -DGLAZE_INCLUDE=${GLAZE_INCLUDE}
  COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${CMAKE_COMMAND} --build ${WORK_DIRECTORY}/build COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${WORK_DIRECTORY}/build/install_consumer COMMAND_ERROR_IS_FATAL ANY)
