project(libc-gdtoa)

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99 -include ${CMAKE_CURRENT_SOURCE_DIR}/../fbsdcompat/_fbsd_compat_.h")
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

# set(gdtoa_sources _ldbl_util.c) # doesn't build

# Libc-1534.100.14 replaced the gdtoa text -> float conversions (gdtoa-gethex.c,
# gdtoa-strtod*.c, gdtoa-strtof.c, gdtoa-strtop*.c, gdtoa-strtord.c, gdtoa-hd_init.c,
# gdtoa-hexnan.c, machdep_ldis*.c) with stdlib/strtofp.c (ffpp), so what is left here is
# the float -> text side. The long double of 32-bit PowerPC is a pair of doubles: the
# printing edits for it (ppc_dd_exact.h, used by _hdtoa.c and _ldtoa.c) are ours and stay.
set(gdtoa_sources ${gdtoa_sources}
	FreeBSD/gdtoa-dmisc.c
	FreeBSD/gdtoa-dtoa.c
	FreeBSD/gdtoa-gdtoa.c
	FreeBSD/gdtoa-gmisc.c
	FreeBSD/gdtoa-misc.c
	FreeBSD/gdtoa-smisc.c
	FreeBSD/gdtoa-sum.c
	FreeBSD/gdtoa-ulp.c
	FreeBSD/glue.c
	FreeBSD/_hdtoa.c
	FreeBSD/_ldtoa.c)

#SET_SOURCE_FILES_PROPERTIES(FreeBSD/gdtoa-strtod.c PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DLIBC_ALIAS_STRTOD -DLIBC_ALIAS_STRTOD_L")
#SET_SOURCE_FILES_PROPERTIES(FreeBSD/gdtoa-strtof.c PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DLIBC_ALIAS_STRTOF -DLIBC_ALIAS_STRTOF_L")

add_darling_object_library(libc-gdtoa ${gdtoa_sources})
add_library(libc-gdtoa_dyld OBJECT ${gdtoa_sources})
set_target_properties(libc-gdtoa_dyld PROPERTIES COMPILE_FLAGS "-DVARIANT_DYLD")
if (DARLING_PPC)
	darling_ppc_object_library(libc-gdtoa_dyld)
endif ()
make_fat(libc-gdtoa_dyld)
