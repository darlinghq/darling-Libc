project(libc-stdlib)

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99 -fblocks -include \"${CMAKE_CURRENT_SOURCE_DIR}/../fbsdcompat/_fbsd_compat_.h\"")

set(stdlib_sources
	a64l.c
	grantpt.c
	l64a.c
	qsort_b.c
	# Libc-1534.100.14: the text -> float conversions (strtod, strtof, strtold and the _l
	# variants) come from the ffpp implementation instead of gdtoa's strto*.c
	strtofp.c
)

set(stdlib_sources ${stdlib_sources}
	FreeBSD/_Exit_.c
	FreeBSD/abort.c
	FreeBSD/abs.c
	FreeBSD/atexit.c
	FreeBSD/atof.c
	FreeBSD/atoi.c
	FreeBSD/atol.c
	FreeBSD/atoll.c
	FreeBSD/bsearch.c
	FreeBSD/div.c
	FreeBSD/exit.c
	FreeBSD/getenv.c
	FreeBSD/getopt_long.c
	FreeBSD/getopt.c
	FreeBSD/getsubopt.c
	FreeBSD/hcreate.c
	FreeBSD/heapsort_b.c
	FreeBSD/heapsort_r.c
	FreeBSD/heapsort.c
	FreeBSD/imaxabs.c
	FreeBSD/imaxdiv.c
	FreeBSD/insque.c
	FreeBSD/labs.c
	FreeBSD/ldiv.c
	FreeBSD/llabs.c
	FreeBSD/lldiv.c
	FreeBSD/lsearch.c
	FreeBSD/merge_b.c
	FreeBSD/merge.c
	FreeBSD/psort.c
	FreeBSD/putenv.c
	FreeBSD/qsort_r.c
	FreeBSD/qsort.c
	FreeBSD/radixsort.c
	FreeBSD/rand.c
	FreeBSD/random.c
	# Apple moved reallocf out of Libc with Libc-1669.60.4, but Darling's libmalloc
	# (src/external/libmalloc/src/malloc.c) calls reallocf, so the file stays and is built
	FreeBSD/reallocf.c
	FreeBSD/realpath.c
	FreeBSD/remque.c
	FreeBSD/setenv.c
	FreeBSD/strhash.c
	FreeBSD/strtoimax.c
	FreeBSD/strtol.c
	FreeBSD/strtoll.c
	FreeBSD/strtonum.c
	FreeBSD/strtoq.c
	FreeBSD/strtoul.c
	FreeBSD/strtoull.c
	FreeBSD/strtoumax.c
	FreeBSD/strtouq.c
	FreeBSD/system.c
	FreeBSD/tdelete.c
	FreeBSD/tfind.c
	FreeBSD/tsearch.c
	FreeBSD/twalk.c
)

set(stdlib_sources ${stdlib_sources}
	OpenBSD/ecvt.c
	OpenBSD/gcvt.c
)

set(stdlib_sources ${stdlib_sources}
	NetBSD/strfmon.c
)

SET_SOURCE_FILES_PROPERTIES(FreeBSD/system.c PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DLIBC_ALIAS_SYSTEM")
SET_SOURCE_FILES_PROPERTIES(FreeBSD/getopt.c PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DLIBC_ALIAS_GETOPT")
SET_SOURCE_FILES_PROPERTIES(FreeBSD/realpath.c PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DLIBC_ALIAS_REALPATH")
SET_SOURCE_FILES_PROPERTIES(FreeBSD/setenv.c PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DLIBC_ALIAS_SETENV -DLIBC_ALIAS_UNSETENV")
SET_SOURCE_FILES_PROPERTIES(FreeBSD/putenv.c PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DLIBC_ALIAS_PUTENV")

# The ppc slice has no Blocks, and its text -> float conversions come from gdtoa
# (strtofp.c has no long double for the pair of doubles of 32-bit PowerPC)
set(PPC_OBJECT_EXCLUDE_libc-stdlib qsort_b.c FreeBSD/heapsort_b.c FreeBSD/merge_b.c strtofp.c)
add_darling_object_library(libc-stdlib ${stdlib_sources})

# Libc-1669.60.4 merged psort_b.c and psort_r.c into psort.c, which the I_AM_PSORT_B and
# I_AM_PSORT_R defines select: the CMake build compiles psort.c once more for each of them.
add_library(libc-stdlib_psort_b OBJECT FreeBSD/psort.c)
SET_TARGET_PROPERTIES(libc-stdlib_psort_b PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DI_AM_PSORT_B")
add_library(libc-stdlib_psort_r OBJECT FreeBSD/psort.c)
SET_TARGET_PROPERTIES(libc-stdlib_psort_r PROPERTIES COMPILE_FLAGS "${CMAKE_C_FLAGS} -DI_AM_PSORT_R")
if (DARLING_PPC)
	# no Blocks in the ppc slice: psort_b is not built for it at all, psort_r is
	darling_ppc_object_library(libc-stdlib_psort_r)
endif ()

# Cancelable variant
set(stdlib-cancelable_sources FreeBSD/system.c)
add_library(libc-stdlib_cancelable OBJECT ${stdlib-cancelable_sources})
if (DARLING_PPC)
	darling_ppc_object_library(libc-stdlib_cancelable)
endif ()
SET_TARGET_PROPERTIES(libc-stdlib_cancelable PROPERTIES COMPILE_DEFINITIONS "BUILDING_VARIANT;VARIANT_CANCELABLE")

# Legacy variant
if (TARGET_i386 OR DARLING_PPC)
	set(stdlib-legacy_sources FreeBSD/getopt.c FreeBSD/realpath.c
		FreeBSD/setenv.c FreeBSD/putenv.c
		FreeBSD/system_legacy.c)
	# system() of the interface from before the UNIX 2003 change: the plain system symbol
	SET_SOURCE_FILES_PROPERTIES(FreeBSD/system_legacy.c PROPERTIES COMPILE_FLAGS "-U__DARWIN_UNIX03 -D__DARWIN_UNIX03=0")
	add_library(libc-stdlib_legacy OBJECT EXCLUDE_FROM_ALL ${stdlib-legacy_sources})
	if (DARLING_PPC)
		darling_ppc_object_library(libc-stdlib_legacy)
	endif ()
	SET_TARGET_PROPERTIES(libc-stdlib_legacy PROPERTIES COMPILE_DEFINITIONS "BUILDING_VARIANT;VARIANT_LEGACY")
endif (TARGET_i386 OR DARLING_PPC)

# DARWIN_EXTSN variant
set(stdlib-extsn_sources FreeBSD/realpath.c)
add_library(libc-stdlib_extsn OBJECT ${stdlib-extsn_sources})
SET_TARGET_PROPERTIES(libc-stdlib_extsn PROPERTIES COMPILE_DEFINITIONS "BUILDING_VARIANT;VARIANT_DARWINEXTSN")

# DYLD variant
add_library(libc-stdlib_dyld OBJECT FreeBSD/atexit.c FreeBSD/exit.c FreeBSD/heapsort.c FreeBSD/abort.c FreeBSD/merge.c FreeBSD/qsort.c FreeBSD/reallocf.c FreeBSD/realpath.c FreeBSD/strtoul.c FreeBSD/strtol.c FreeBSD/getenv.c FreeBSD/exit.c)
SET_TARGET_PROPERTIES(libc-stdlib_dyld PROPERTIES COMPILE_FLAGS "-UBUILDING_VARIANT -DVARIANT_DYLD -DVARIANT_CANCELABLE -DVARIANT_DARWINEXTSN")
if (DARLING_PPC)
	darling_ppc_object_library(libc-stdlib_dyld)
endif ()

