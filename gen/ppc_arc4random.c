/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The arc4random family for the ppc slice. The general implementation (FreeBSD/arc4random.c) takes its
 * random numbers from corecrypto, which the ppc slice does not have; here they come straight from the
 * kernel generator, getentropy(2), which is the source that implementation seeds from as well.
 */
#include <sys/types.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>

/* getentropy() gives at most 256 bytes per call */
#define ENTROPY_CHUNK 256

static void
_arc4random_fill(void *buf, size_t size)
{
	uint8_t *p = buf;

	while (size > 0) {
		size_t n = size < ENTROPY_CHUNK ? size : ENTROPY_CHUNK;
		if (getentropy(p, n) != 0) {
			if (errno == EINTR)
				continue;
			abort(); /* no random numbers at all: better to stop than to return predictable ones */
		}
		p += n;
		size -= n;
	}
}

uint32_t
arc4random(void)
{
	uint32_t value;

	_arc4random_fill(&value, sizeof(value));
	return value;
}

void
arc4random_buf(void *buf, size_t nbytes)
{
	_arc4random_fill(buf, nbytes);
}

uint32_t
arc4random_uniform(uint32_t upper_bound)
{
	uint32_t value, min;

	if (upper_bound < 2)
		return 0;

	/* Rejection sampling: drop the values of the first, incomplete, cycle so that every residue is equally likely */
	min = (uint32_t)(-upper_bound) % upper_bound;
	do {
		value = arc4random();
	} while (value < min);

	return value % upper_bound;
}

/* The generator is seeded by the kernel; these remain only for the programs that still call them */
void
arc4random_stir(void)
{
}

void
arc4random_addrandom(unsigned char *dat, int datlen)
{
	(void) dat;
	(void) datlen;
}

/* There is no state to restart in a child after fork(): the kernel generator is used on every call */
void
_arc4_fork_child(void)
{
}
