cmake_minimum_required(VERSION 3.16)

# Read the version from bond/version.h, so that it is defined in a single place.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/include/bond/version.h" BOND_VERSION_LINES
  REGEX "^#define BOND_(MAJOR|MINOR|PATCH)_VERSION [0-9]+$")
foreach(part MAJOR MINOR PATCH)
  string(REGEX MATCH "BOND_${part}_VERSION ([0-9]+)" BOND_VERSION_MATCH "${BOND_VERSION_LINES}")
  set(BOND_VERSION_${part} "${CMAKE_MATCH_1}")
endforeach()

project(Bond
  VERSION ${BOND_VERSION_MAJOR}.${BOND_VERSION_MINOR}.${BOND_VERSION_PATCH}
  LANGUAGES CXX
)

# Bond is the top-level project when it is built on its own, rather than added to an application's
# build with add_subdirectory() or FetchContent. Only then do the developer targets default to on
# and does Bond choose a default build type. (PROJECT_IS_TOP_LEVEL requires CMake 3.21.)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(BOND_IS_TOP_LEVEL ON)
else()
  set(BOND_IS_TOP_LEVEL OFF)
endif()

option(BOND_BUILD_TOOLS "Build Bond command line tools" ${BOND_IS_TOP_LEVEL})
option(BOND_BUILD_TEST_FRAMEWORK "Build Bond test framework library" ${BOND_IS_TOP_LEVEL})
option(BOND_BUILD_TESTS "Build Bond unit tests" ${BOND_IS_TOP_LEVEL})
option(BOND_BUILD_UTILS "Build Bond utility programs" ${BOND_IS_TOP_LEVEL})
option(BOND_ENABLE_DEFAULT_WARNINGS "Enable default warning flags for Bond's own targets" ${BOND_IS_TOP_LEVEL})
option(BOND_INSTALL "Generate the install rules and CMake package files of the Bond library" ${BOND_IS_TOP_LEVEL})

# These settings change the code and the layout of Bond's classes, so they are applied to Bond and
# to every target that links it. See bond/conf.h.
option(BOND_RUNTIME_CHECKS "Validate the use of the VM API at run time (BOND_RUNTIME_CHECKS_ENABLED)" ON)
option(BOND_INTERRUPTS "Let applications interrupt running Bond code (BOND_INTERRUPTS_ENABLED)" OFF)
set(BOND_USER_CONFIG_HEADER "" CACHE STRING
  "Header included by bond/conf.h to configure Bond, e.g. to replace its containers. It must be found on the include path of Bond and of every target that links it, or be an absolute path.")

if(BOND_BUILD_TESTS AND NOT BOND_BUILD_TEST_FRAMEWORK)
  message(FATAL_ERROR "BOND_BUILD_TESTS requires BOND_BUILD_TEST_FRAMEWORK.")
endif()

# These apply only to the targets defined in this directory. Targets that link Bond get C++17 from
# bond_lib's compile features.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(BOND_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

# Read sources as UTF-8 on MSVC, as GCC and Clang already do.
if(MSVC)
  add_compile_options(/utf-8)
endif()

include(GNUInstallDirs)

# Paths are relative to this file, not the top-level project, so that Bond can be added to an
# application's build with add_subdirectory().
set(SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/source")
set(INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(TEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/test")
set(TOOLS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tools")
set(UTIL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/util")

file(GLOB BOND_SOURCES "${SOURCE_DIR}/*.cpp")
file(GLOB TOOL_SOURCES "${TOOLS_DIR}/*.cpp")
file(GLOB UTIL_SOURCES "${UTIL_DIR}/*.cpp")
file(GLOB TEST_SOURCES "${TEST_DIR}/*.cpp")
file(GLOB TEST_FRAMEWORK_SOURCES "${TEST_DIR}/framework/*.cpp")

# Names a tool, test or utility target after its source file, with a bond_ prefix so that it does
# not collide with the targets of an application that adds Bond to its build. Names that already
# start with bond are kept. The executable keeps the name of the source file.
function(bond_target_name out_var name)
  if(name MATCHES "^bond")
    set(${out_var} ${name} PARENT_SCOPE)
  else()
    set(${out_var} bond_${name} PARENT_SCOPE)
  endif()
endfunction()

function(bond_enable_default_warnings target)
  if(BOND_ENABLE_DEFAULT_WARNINGS)
    if(MSVC)
      target_compile_options(${target} PRIVATE /W4 /wd"4100" /permissive-)
    else()
      target_compile_options(${target} PRIVATE
        -Wall -Wextra -Wcast-qual -Wctor-dtor-privacy -Wdisabled-optimization
        -Winit-self -Wold-style-cast -Wredundant-decls -Wshadow -Wsign-promo
        -Wstrict-null-sentinel -Wundef -Wno-unused
      )
    endif()
  endif()
endfunction()

# Static by default; BUILD_SHARED_LIBS=ON builds the runtime as a shared library.
add_library(bond_lib ${BOND_SOURCES})
add_library(Bond::bond ALIAS bond_lib)
target_include_directories(bond_lib
  PUBLIC
    $<BUILD_INTERFACE:${INCLUDE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE
    ${SOURCE_DIR}
)
target_compile_features(bond_lib PUBLIC cxx_std_17)
# Debugging asserts are enabled by default in bond/conf.h; disable them in all non-Debug configs.
# PUBLIC so that header templates such as AutoStack are compiled consistently by all consumers.
target_compile_definitions(bond_lib PUBLIC $<$<NOT:$<CONFIG:Debug>>:BOND_ASSERTS_ENABLED=0>)
if(NOT BOND_RUNTIME_CHECKS)
  target_compile_definitions(bond_lib PUBLIC BOND_RUNTIME_CHECKS_ENABLED=0)
endif()
if(BOND_INTERRUPTS)
  target_compile_definitions(bond_lib PUBLIC BOND_INTERRUPTS_ENABLED=1)
endif()
if(BOND_USER_CONFIG_HEADER)
  target_compile_definitions(bond_lib PUBLIC "BOND_USER_CONFIG_HEADER=\"${BOND_USER_CONFIG_HEADER}\"")
endif()
set_target_properties(bond_lib PROPERTIES
  OUTPUT_NAME bond
  EXPORT_NAME bond
  ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib"
  LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib"
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin"
)
# Embed the debugger visualizers in the PDB of every MSVC executable or DLL that links bond_lib.
# CMake passes .natvis sources to the linker with /NATVIS. The file is a PUBLIC source so that
# targets linking the static library get it too. (A /NATVIS link option is not forwarded to the
# linker by the Visual Studio generators.) It is not part of the installed package.
if(MSVC)
  target_sources(bond_lib PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/vs/bond.natvis>")
endif()
# Align the VM's dispatch loop and opcode handlers to 32 bytes on GCC (see the comment at the top
# of source/vm.cpp). The property must be set in this directory, where bond_lib is defined.
set_source_files_properties("${SOURCE_DIR}/vm.cpp" PROPERTIES
  COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU>:-falign-labels=32>"
)
# CommandLineArgs uses CommandLineToArgvW from shell32.
if(WIN32)
  target_link_libraries(bond_lib PRIVATE shell32)
endif()
bond_enable_default_warnings(bond_lib)

if(BUILD_SHARED_LIBS)
  message(STATUS "Bond runtime library: SHARED")
  target_compile_definitions(bond_lib PRIVATE BOND_BUILD_SHARED PUBLIC BOND_SHARED)
  set_target_properties(bond_lib PROPERTIES
    # Distinct PDB name so the DLL's PDB does not collide with the bond tool's PDB in bin/.
    PDB_NAME bond_lib
    # The ABI can change with every minor version. See docs/compatibility.md.
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
  )
  if(NOT MSVC)
    # Hide everything not marked BOND_API so missing exports fail to link, as they do on Windows.
    set_target_properties(bond_lib PROPERTIES
      CXX_VISIBILITY_PRESET hidden
      VISIBILITY_INLINES_HIDDEN ON
    )
  endif()
else()
  message(STATUS "Bond runtime library: STATIC")
endif()

# Windows has no RPATH, so the DLL must sit beside every executable that loads it.
function(bond_copy_runtime_dll target)
  if(BUILD_SHARED_LIBS AND WIN32)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:bond_lib> $<TARGET_FILE_DIR:${target}>
    )
  endif()
endfunction()

if(BOND_BUILD_TOOLS)
  set(BOND_TOOL_TARGETS)
  foreach(tool_src IN LISTS TOOL_SOURCES)
    get_filename_component(tool_name ${tool_src} NAME_WE)
    bond_target_name(tool_target ${tool_name})
    add_executable(${tool_target} ${tool_src})
    target_link_libraries(${tool_target} PRIVATE bond_lib)
    set_target_properties(${tool_target} PROPERTIES
      OUTPUT_NAME ${tool_name}
      RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin"
      EXCLUDE_FROM_ALL TRUE
    )
    list(APPEND BOND_TOOL_TARGETS ${tool_target})
  endforeach()
  add_custom_target(bond_tools)
  add_dependencies(bond_tools ${BOND_TOOL_TARGETS})
endif()

if(BOND_BUILD_TEST_FRAMEWORK)
  add_library(bond_framework STATIC ${TEST_FRAMEWORK_SOURCES})
  target_include_directories(bond_framework PUBLIC ${TEST_DIR} "${TEST_DIR}/framework")
  set_target_properties(bond_framework PROPERTIES
    OUTPUT_NAME framework
    ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib"
    EXCLUDE_FROM_ALL TRUE
  )
  bond_enable_default_warnings(bond_framework)
  # Links bond_lib so framework sources get BOND_SHARED (dllimport) in shared builds.
  target_link_libraries(bond_framework PUBLIC bond_lib)
endif()

if(BOND_BUILD_TESTS)
  # The interrupt tests interrupt a VM from a second thread.
  if(BOND_INTERRUPTS)
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    set(BOND_TEST_THREAD_LIBS Threads::Threads)
  endif()
  set(BOND_TEST_TARGETS)
  foreach(test_src IN LISTS TEST_SOURCES)
    get_filename_component(test_name ${test_src} NAME_WE)
    bond_target_name(test_target ${test_name})
    add_executable(${test_target} ${test_src})
    target_link_libraries(${test_target} PRIVATE bond_lib bond_framework ${CMAKE_DL_LIBS} ${BOND_TEST_THREAD_LIBS})
    set_target_properties(${test_target} PROPERTIES
      OUTPUT_NAME ${test_name}
      RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/testbin"
      EXCLUDE_FROM_ALL TRUE
    )
    bond_copy_runtime_dll(${test_target})
    list(APPEND BOND_TEST_TARGETS ${test_target})
  endforeach()
  add_custom_target(bond_tests)
  add_dependencies(bond_tests ${BOND_TEST_TARGETS})

  # Tests open scripts/*.bond by relative path, so they must run from the source root.
  set(RUN_TEST_COMMANDS)
  foreach(test_target IN LISTS BOND_TEST_TARGETS)
    list(APPEND RUN_TEST_COMMANDS COMMAND $<TARGET_FILE:${test_target}>)
  endforeach()
  add_custom_target(bond_run_tests
    ${RUN_TEST_COMMANDS}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Running Bond unit tests"
    VERBATIM
  )
  add_dependencies(bond_run_tests ${BOND_TEST_TARGETS})
endif()

if(BOND_BUILD_UTILS)
  set(BOND_UTIL_TARGETS)
  foreach(util_src IN LISTS UTIL_SOURCES)
    get_filename_component(util_name ${util_src} NAME_WE)
    bond_target_name(util_target ${util_name})
    add_executable(${util_target} ${util_src})
    target_compile_options(${util_target} PRIVATE
      $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>
    )
    target_compile_definitions(${util_target} PRIVATE
      $<$<CXX_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>
    )
    set_target_properties(${util_target} PROPERTIES
      OUTPUT_NAME ${util_name}
      RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/util"
      EXCLUDE_FROM_ALL TRUE
    )
    list(APPEND BOND_UTIL_TARGETS ${util_target})
  endforeach()
  add_custom_target(bond_utils)
  add_dependencies(bond_utils ${BOND_UTIL_TARGETS})
endif()

# Short names for the aggregate targets when Bond is built on its own. They are not defined when
# Bond is part of an application's build, where they could collide with the application's targets
# ("test" is reserved by CMake once an application calls enable_testing()).
if(BOND_IS_TOP_LEVEL)
  foreach(alias_pair tools:bond_tools framework:bond_framework test:bond_tests run_tests:bond_run_tests utils:bond_utils)
    string(REPLACE ":" ";" alias_pair "${alias_pair}")
    list(GET alias_pair 0 alias_name)
    list(GET alias_pair 1 alias_target)
    if(TARGET ${alias_target})
      add_custom_target(${alias_name})
      add_dependencies(${alias_name} ${alias_target})
    endif()
  endforeach()
endif()

if(BOND_INSTALL)
  include(CMakePackageConfigHelpers)
  set(BOND_CMAKE_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/Bond")

  install(TARGETS bond_lib
    EXPORT BondTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  )
  install(DIRECTORY "${INCLUDE_DIR}/bond"
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING PATTERN "*.h"
  )
  install(EXPORT BondTargets
    NAMESPACE Bond::
    DESTINATION ${BOND_CMAKE_INSTALL_DIR}
  )
  configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BondConfig.cmake.in"
    "${PROJECT_BINARY_DIR}/BondConfig.cmake"
    INSTALL_DESTINATION ${BOND_CMAKE_INSTALL_DIR}
  )
  # The API can change with every minor version until Bond reaches 1.0. From then on, it only changes
  # with the major version (see docs/compatibility.md), so this becomes SameMajorVersion.
  write_basic_package_version_file(
    "${PROJECT_BINARY_DIR}/BondConfigVersion.cmake"
    COMPATIBILITY SameMinorVersion
  )
  install(FILES
    "${PROJECT_BINARY_DIR}/BondConfig.cmake"
    "${PROJECT_BINARY_DIR}/BondConfigVersion.cmake"
    DESTINATION ${BOND_CMAKE_INSTALL_DIR}
  )
endif()
