// backtrace_async() of <execinfo.h> outside a Swift async context: it returns the frames backtrace() returns, sets *task_id to
// 0 when given, honours the length, and accepts a NULL task_id.
//   clang -o /tmp/backtrace-async darling/tests/backtrace-async.c   (run inside Darling; any arch)
// Exits non-zero on failure.
#include <execinfo.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int fail;

static void check(bool ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

__attribute__((noinline)) static void level2(void)
{
	void* plain[32];
	void* async[32];
	uint32_t task_id = 0xdeadbeef;
	int n = backtrace(plain, 32);
	size_t m = backtrace_async(async, 32, &task_id);

	check(n >= 3 && m >= 3, "at least level2, level1 and main are reported");
	check(task_id == 0, "task id is 0 outside an async context");
	// the first frame is a return address inside this function for both calls
	check((uintptr_t) async[0] - (uintptr_t) plain[0] < 512 || (uintptr_t) plain[0] - (uintptr_t) async[0] < 512, "first frame is in the caller");
	check(m == (size_t) n, "same number of frames as backtrace()");
	bool same = m == (size_t) n;
	for (size_t i = 1; same && i < m; i++)
		same = async[i] == plain[i];
	check(same, "the callers' frames match backtrace()");

	void* two[2] = { (void*) 1, (void*) 1 };
	check(backtrace_async(two, 2, NULL) == 2, "length limits the frames and a NULL task id is accepted");
	check(backtrace_async(two, 0, NULL) == 0, "length 0 reports nothing");
}

__attribute__((noinline)) static void level1(void)
{
	level2();
	__asm__ volatile("");
}

int main(void)
{
	level1();
	return fail;
}
