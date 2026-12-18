CMAKE_MINIMUM_REQUIRED(VERSION 3.10)
SET(PROJ "distributed4scgms")

set(DISTRIBUTED_SOLVER_RUNTIME_OUTPUT_DIR "${CMAKE_BINARY_DIR}/compiled/")

add_subdirectory(src/external/Pagmo-solver-distributed)

file(GLOB SRC_FILES "src/*.cpp" "src/*.c" "src/*.h")

IF(WIN32)
    FILE(GLOB SRC_WIN_FILES "src/win/*.cpp" "src/win/*.h" "src/win/*.def")
    SET(SRC_FILES "${SRC_FILES};${SRC_WIN_FILES}")
ENDIF()

SCGMS_ADD_LIBRARY(${PROJ} SHARED ${SRC_FILES})

target_link_libraries(${PROJ} distributed pagmo)

SCGMS_LINK_COMMON_LIBRARIES(${PROJ})
APPLY_SCGMS_LIBRARY_BUILD_SETTINGS(${PROJ})
CONFIGURE_FILTER_OUTPUT(${PROJ})


# Call CMake file in the UDP directory
add_subdirectory(./src/udp)

# UDP that evaluates a SmartCGMS filter chain on the worker
add_subdirectory(./src/udp_chain)

# Add UDA
add_subdirectory(./src/uda)

# SmartCGMS solvers travel to workers as uda_wrapper, so both ends must know the type before a unit
# is deserialized. The worker calls nothing in it, which --as-needed would take for unused.
cmake_policy(SET CMP0079 NEW)
target_link_libraries(${PROJ} uda_wrapper)
target_link_libraries(distributed-main-example uda_wrapper)
if(UNIX AND NOT APPLE)
    target_link_options(distributed-main-example PRIVATE "LINKER:--no-as-needed")
elseif(MSVC)
    # MSVC drops the import of a DLL nothing references, so the type would never be registered
    target_link_options(distributed-main-example PRIVATE "/INCLUDE:uda_wrapper_link_anchor")
endif()
# uda_wrapper pulls in SmartCGMS, which loads this filter with its own udp_registry; exporting the
# worker's symbols lets the filter bind to the worker's configured registry instead
set_target_properties(distributed-main-example PROPERTIES ENABLE_EXPORTS ON)