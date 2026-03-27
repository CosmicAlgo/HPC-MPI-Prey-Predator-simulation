cmake_minimum_required(VERSION 3.10)
project(mpi-actor-sim C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(MSVC)
    add_definitions(-D_CRT_SECURE_NO_WARNINGS)
endif()

# Find MPI
find_package(MPI REQUIRED)

# Include directories
include_directories(include)

# Define source files
set(SOURCES
    src/actor_framework.c
    src/predator_prey_model.c
    src/predator_prey_init.c
    src/predator_prey_interactions.c
    src/predator_prey_movement.c
    src/predator_prey_utils.c
    src/main.c
)

# Create executable
add_executable(predator_prey_sim ${SOURCES})

# Link MPI
target_link_libraries(predator_prey_sim MPI::MPI_C)

# Optional: Add the serial code as a separate executable for comparison
add_executable(predator_prey_serial src/predator_prey.c)
