#include <Block.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined(__arm64__) && !__has_feature(ptrauth_calls)

struct __cxa_range_t {
	const void *addr;
	size_t length;
};

typedef void (*test_block_invoke_t)(void *, ...);
struct test_block_layout {
	void *isa;
	int flags;
	int reserved;
	test_block_invoke_t invoke;
	void *descriptor;
};

extern int __cxa_atexit(void (*func)(void *), void *arg, void *dso);
extern void __cxa_finalize_ranges(const struct __cxa_range_t ranges[], unsigned int count);

/* Synthetic upper-bit tags matching the shapes seen on plain arm64 Darling,
 * plus bit 47 and top-byte bits. */
#define FAKE_PAC_TAG_A 0x0006000000000000ULL
#define FAKE_PAC_TAG_B 0x007a000000000000ULL
#define FAKE_PAC_TAG_C 0x0000800000000000ULL
#define FAKE_PAC_TAG_D 0x8100000000000000ULL

static void *tag_ptr(void *p, uint64_t tag)
{
	return (void *)((uintptr_t)p | tag);
}

static int cxa_called = 0;
static int cxa_exit_called = 0;
static int untouched_called = 0;
static int std_called = 0;
static int std_exit_called = 0;
static int recursive_exit_called = 0;
static int blk_called = 0;
static int blk_exit_called = 0;
static int expected_arg = 42;

static void cxa_handler(void *arg)
{
	if (*(int *)arg == expected_arg)
		cxa_called++;
}

static void untouched_handler(void *arg)
{
	(void)arg;
	untouched_called++;
}

static void recursive_exit_handler(void)
{
	recursive_exit_called++;
}

static void cxa_exit_handler(void *arg)
{
	if (*(int *)arg == expected_arg) {
		cxa_exit_called++;
		(void)atexit((void (*)(void))tag_ptr((void *)recursive_exit_handler, FAKE_PAC_TAG_D));
	}
}

static void std_handler(void)
{
	std_called++;
}

static void std_exit_handler(void)
{
	std_exit_called++;
}

static int wait_child_ok(pid_t pid, const char *name)
{
	int status = 0;
	if (waitpid(pid, &status, 0) != pid) {
		perror("waitpid");
		return 1;
	}
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		fprintf(stderr, "FAIL: %s exited abnormally (status=0x%x)\n", name, status);
		return 1;
	}
	return 0;
}

static int test_finalize_ranges(void)
{
	int fds[2];
	if (pipe(fds) != 0) {
		perror("pipe");
		return 1;
	}
	pid_t pid = fork();
	if (pid < 0) {
		perror("fork");
		return 1;
	}
	if (pid == 0) {
		close(fds[0]);
		void *tagged_cxa = tag_ptr((void *)cxa_handler, FAKE_PAC_TAG_A);
		void *tagged_dso = tag_ptr((void *)cxa_handler, FAKE_PAC_TAG_B | FAKE_PAC_TAG_C);
		void *tagged_untouched = tag_ptr((void *)untouched_handler, FAKE_PAC_TAG_D);
		void *tagged_untouched_dso = tag_ptr((void *)untouched_handler, FAKE_PAC_TAG_A);
		void *tagged_std = tag_ptr((void *)std_handler, FAKE_PAC_TAG_B | FAKE_PAC_TAG_D);
		if (__cxa_atexit((void (*)(void *))tagged_cxa, &expected_arg, tagged_dso) != 0)
			_exit(10);
		if (__cxa_atexit((void (*)(void *))tagged_untouched, NULL, tagged_untouched_dso) != 0)
			_exit(11);
		if (atexit((void (*)(void))tagged_std) != 0)
			_exit(12);

		/* Capture a local pointer so clang emits a stack block and Block_copy
		 * produces a writable heap copy instead of a read-only global block. */
		int *out = &blk_called;
		void (^raw_blk)(void) = ^{ (*out)++; };
		struct test_block_layout *heap_blk = (struct test_block_layout *)Block_copy(raw_blk);
		if (!heap_blk)
			_exit(13);
		void *orig_invoke = (void *)heap_blk->invoke;
		heap_blk->invoke = (test_block_invoke_t)tag_ptr(orig_invoke, FAKE_PAC_TAG_A | FAKE_PAC_TAG_C);
		if (atexit_b((void (^)(void))heap_blk) != 0)
			_exit(14);
		Block_release(heap_blk);

		struct __cxa_range_t ranges[3] = {
			{ (const void *)cxa_handler, 16 },
			{ (const void *)std_handler, 16 },
			{ orig_invoke, 16 },
		};
		__cxa_finalize_ranges(ranges, 3);

		unsigned char counts[4] = {
			(unsigned char)cxa_called,
			(unsigned char)std_called,
			(unsigned char)blk_called,
			(unsigned char)untouched_called,
		};
		if (write(fds[1], counts, sizeof(counts)) != (ssize_t)sizeof(counts))
			_exit(15);
		close(fds[1]);
		_exit(0);
	}
	close(fds[1]);
	int rc = wait_child_ok(pid, "finalize_ranges");
	unsigned char counts[4] = { 0, 0, 0, 0 };
	ssize_t n = read(fds[0], counts, sizeof(counts));
	close(fds[0]);
	if (rc != 0)
		return 1;
	if (n != (ssize_t)sizeof(counts) || counts[0] != 1 || counts[1] != 1 ||
	    counts[2] != 1 || counts[3] != 0) {
		fprintf(stderr, "FAIL: finalize_ranges counts=%u,%u,%u,%u (expected 1,1,1,0)\n",
			counts[0], counts[1], counts[2], counts[3]);
		return 1;
	}
	return 0;
}

static int g_report_fd = -1;
static void report_exit_counts(void)
{
	unsigned char counts[4] = {
		(unsigned char)cxa_exit_called,
		(unsigned char)std_exit_called,
		(unsigned char)blk_exit_called,
		(unsigned char)recursive_exit_called,
	};
	(void)write(g_report_fd, counts, sizeof(counts));
}

static int test_full_exit(void)
{
	int fds[2];
	if (pipe(fds) != 0) {
		perror("pipe");
		return 1;
	}
	pid_t pid = fork();
	if (pid < 0) {
		perror("fork");
		return 1;
	}
	if (pid == 0) {
		close(fds[0]);
		g_report_fd = fds[1];
		/* LIFO: registered first, runs last after all tagged handlers. */
		if (atexit(report_exit_counts) != 0)
			_exit(30);
		void *tagged_cxa = tag_ptr((void *)cxa_exit_handler, FAKE_PAC_TAG_B | FAKE_PAC_TAG_C);
		void *tagged_std = tag_ptr((void *)std_exit_handler, FAKE_PAC_TAG_A | FAKE_PAC_TAG_D);
		if (__cxa_atexit((void (*)(void *))tagged_cxa, &expected_arg, NULL) != 0)
			_exit(31);
		if (atexit((void (*)(void))tagged_std) != 0)
			_exit(32);

		/* Capture a local pointer so Block_copy returns a writable heap block. */
		int *out = &blk_exit_called;
		void (^raw_blk)(void) = ^{ (*out)++; };
		struct test_block_layout *heap_blk = (struct test_block_layout *)Block_copy(raw_blk);
		if (!heap_blk)
			_exit(33);
		heap_blk->invoke = (test_block_invoke_t)tag_ptr((void *)heap_blk->invoke, FAKE_PAC_TAG_B | FAKE_PAC_TAG_C);
		if (atexit_b((void (^)(void))heap_blk) != 0)
			_exit(34);
		Block_release(heap_blk);
		exit(0);
	}
	close(fds[1]);
	int rc = wait_child_ok(pid, "full_exit");
	unsigned char counts[4] = { 0, 0, 0, 0 };
	ssize_t n = read(fds[0], counts, sizeof(counts));
	close(fds[0]);
	if (rc != 0)
		return 1;
	if (n != (ssize_t)sizeof(counts) || counts[0] != 1 || counts[1] != 1 ||
	    counts[2] != 1 || counts[3] != 1) {
		fprintf(stderr, "FAIL: full_exit counts=%u,%u,%u,%u (expected 1,1,1,1)\n",
			counts[0], counts[1], counts[2], counts[3]);
		return 1;
	}
	return 0;
}

int main(void)
{
	if (test_finalize_ranges() != 0)
		return 1;
	if (test_full_exit() != 0)
		return 1;
	printf("PASS: atexit_ptrauth\n");
	return 0;
}

#else

int main(void)
{
	printf("SKIP: atexit_ptrauth (plain arm64 only)\n");
	return 0;
}

#endif
