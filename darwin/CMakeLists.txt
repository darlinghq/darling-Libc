project(libc-darwin)

cmake_minimum_required(VERSION 3.13)

set(darwin_sources
	atexit_receipt.c
	compatibility_hacks.c
	forceLibcToBuild.c
	kvm.c
	libc_hooks.c
	subsystem.c
)

set(PPC_OBJECT_EXCLUDE_libc-darwin compatibility_hacks.c) # ELF-specific
add_darling_object_library(libc-darwin ${darwin_sources})
