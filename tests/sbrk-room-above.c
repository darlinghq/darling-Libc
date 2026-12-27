/*
 * There is room above sbrk(0). Squeak 5.2 looks for its heap there: it asks mmap
 * for an address, moves on by 1 MB until the result is at most 1 MB above the
 * address it asked for (sqAllocateMemorySegmentOfSizeAboveAllocatedSizeInto).
 *
 * In Darling on an arm64 host the search did not end for Squeak (x86_64). On
 * other hosts this test may pass without the low address in emulated/brk.c.
 */
#define _DARWIN_C_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

#define MB ((uintptr_t)1 << 20)

int main(void)
{
	const size_t size = 72 * MB;
	char *start = sbrk(0);
	if (start == (char *)-1) {
		printf("FAIL: sbrk(0)\n");
		return 1;
	}
	char *old = sbrk(4096);
	if (old != start || sbrk(0) != start + 4096) {
		printf("FAIL: sbrk(4096) does not move the break by 4096\n");
		return 1;
	}
	old[0] = old[4095] = 1;

	uintptr_t want = ((uintptr_t)start + MB - 1) & ~(MB - 1);
	for (int i = 0; i < 1024; i++, want += MB) {
		char *got = mmap((void *)want, size, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
		if (got == MAP_FAILED)
			continue;
		munmap(got, size);
		if ((uintptr_t)got >= want && (uintptr_t)got <= want + MB) {
			printf("sbrk(0) = %p, 72 MB free at %p\n", (void *)start, (void *)got);
			printf("PASS\n");
			return 0;
		}
	}
	printf("FAIL: no 72 MB free within 1 GB above sbrk(0) = %p\n", (void *)start);
	return 1;
}
