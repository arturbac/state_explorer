include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# Everything is in the component state_explorer: ut-ext brings its own installation rules, which do not belong to this
# package (cmake --install BUILD --component state_explorer).
# The public headers include simple_enum, glaze and Boost. They are dependencies of the package configuration and are not
# installed here: state_explorerConfig.cmake.in.
set(STATE_EXPLORER_CMAKEDIR ${CMAKE_INSTALL_LIBDIR}/cmake/state_explorer)

install(TARGETS state_explorer ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT state_explorer)
install(
  DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/state_explorer
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  COMPONENT state_explorer)
set(STATE_EXPLORER_LIBRARY
    ${CMAKE_INSTALL_LIBDIR}/${CMAKE_STATIC_LIBRARY_PREFIX}state_explorer${CMAKE_STATIC_LIBRARY_SUFFIX})
configure_package_config_file(
  ${CMAKE_CURRENT_LIST_DIR}/state_explorerConfig.cmake.in ${CMAKE_CURRENT_BINARY_DIR}/state_explorerConfig.cmake
  INSTALL_DESTINATION ${STATE_EXPLORER_CMAKEDIR}
  PATH_VARS CMAKE_INSTALL_INCLUDEDIR STATE_EXPLORER_LIBRARY)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/state_explorerConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMinorVersion)
install(
  FILES ${CMAKE_CURRENT_BINARY_DIR}/state_explorerConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/state_explorerConfigVersion.cmake
  DESTINATION ${STATE_EXPLORER_CMAKEDIR}
  COMPONENT state_explorer)
