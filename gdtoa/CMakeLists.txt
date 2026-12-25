project(libc-gdtoa)

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99 -include \"${CMAKE_CURRENT_SOURCE_DIR}/../fbsdcompat/_fbsd_compat_.h\"")
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

# set(gdtoa_sources _ldbl_util.c) # doesn't build

# Libc-1534.100.14 replaced the gdtoa text -> float conversions (gdtoa-gethex.c,
# gdtoa-strtod*.c, gdtoa-strtof.c, gdtoa-strtop*.c, gdtoa-strtord.c, gdtoa-hd_init.c,
# gdtoa-hexnan.c, machdep_ldis*.c) with stdlib/strtofp.c (ffpp), so what is left here for
# x86_64 and the UNIX2003 names of i386 is the float -> text side. The long double of
# 32-bit PowerPC is a pair of doubles: the printing edits for it (ppc_dd_exact.h, used by
# _hdtoa.c and _ldtoa.c) are ours and stay.
#
# Two things strtofp.c does not provide, so the gdtoa parser of Libc-1439.141.1 stays
# for them (gdtoa-gethex.c, gdtoa-hd_init.c, gdtoa-hexnan.c, gdtoa-strtod.c,
# gdtoa-strtodg.c, gdtoa-strtof.c, gdtoa-strtopdd.c, gdtoa-strtord.c and machdep_ldisdd.c
# are kept from it):
#  - strtofp.c has no long double for the pair of doubles of 32-bit PowerPC, so the ppc
#    slice keeps all of its text -> float conversions here (strtold from strtopdd), and
#    stdlib leaves strtofp.c out of that slice;
#  - the pre-UNIX2003 strtod, strtof and their _l variants of the i386 slice (and of the
#    ppc slice, which mirrors it) come from the legacy variant below, as Apple's last
#    release with an i386 slice built them.
#
# gdtoa_parse_sources are the helpers of both: they have no variant-specific code, and
# gdtoa-strtodg.c defines its tables only outside BUILDING_VARIANT, so it is always built
# as the plain variant here.
set(gdtoa_parse_sources
	FreeBSD/gdtoa-gethex.c
	FreeBSD/gdtoa-hd_init.c
	FreeBSD/gdtoa-hexnan.c
	FreeBSD/gdtoa-strtodg.c
	FreeBSD/gdtoa-strtord.c)
set_source_files_properties(FreeBSD/gdtoa-strtodg.c PROPERTIES COMPILE_FLAGS "-UBUILDING_VARIANT")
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

set(PPC_OBJECT_EXTRA_SOURCES_libc-gdtoa ${gdtoa_parse_sources}
	FreeBSD/gdtoa-strtod.c
	FreeBSD/gdtoa-strtof.c
	FreeBSD/gdtoa-strtopdd.c
	FreeBSD/machdep_ldisdd.c)

add_darling_object_library(libc-gdtoa ${gdtoa_sources})
add_library(libc-gdtoa_dyld OBJECT ${gdtoa_sources})
set_target_properties(libc-gdtoa_dyld PROPERTIES COMPILE_FLAGS "-DVARIANT_DYLD")
if (DARLING_PPC)
	darling_ppc_object_library(libc-gdtoa_dyld)
endif ()
make_fat(libc-gdtoa_dyld)

# Legacy variant (pre-UNIX2003 names)
if (TARGET_i386 OR DARLING_PPC)
	add_library(libc-gdtoa_legacy OBJECT EXCLUDE_FROM_ALL
		FreeBSD/gdtoa-strtod.c
		FreeBSD/gdtoa-strtof.c
		${gdtoa_parse_sources})
	# the ppc slice has the helpers in libc-gdtoa already
	set(PPC_OBJECT_EXCLUDE_libc-gdtoa_legacy ${gdtoa_parse_sources})
	if (DARLING_PPC)
		darling_ppc_object_library(libc-gdtoa_legacy)
	endif ()
	SET_TARGET_PROPERTIES(libc-gdtoa_legacy PROPERTIES COMPILE_FLAGS
		"-DBUILDING_VARIANT -DVARIANT_LEGACY -U__DARWIN_UNIX03 -D__DARWIN_UNIX03=0")
endif (TARGET_i386 OR DARLING_PPC)
