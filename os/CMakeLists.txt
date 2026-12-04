project(libc-os)

cmake_minimum_required(VERSION 3.13)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)
set(os_sources assumes.c assumes_ppc.c debug_private.c)

# assumes.c logs through os_log, which the ppc slice does not have
set(PPC_OBJECT_EXCLUDE_libc-os assumes.c)
add_darling_object_library(libc-os ${os_sources})
