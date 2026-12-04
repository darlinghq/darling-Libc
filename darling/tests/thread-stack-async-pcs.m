// Verifies thread_stack_async_pcs() in libsystem_c and Foundation's
// +[NSThread callStackReturnAddresses], +[NSThread callStackSymbols], and
// [NSException raise:format:] on main, pthread_create, and dispatch_async threads.
//   clang -framework Foundation -fno-objc-arc -o /tmp/thread-stack-async-pcs darling/tests/thread-stack-async-pcs.m
// Exits non-zero on failure.

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach/vm_types.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void thread_stack_async_pcs(vm_address_t *buffer, unsigned max, unsigned *nb);

static volatile int fail = 0;

static void
expect_true(bool ok, const char *label, const char *what)
{
	printf("%s: [%s] %s\n", ok ? "PASS" : "FAIL", label, what);
	if (!ok)
		__atomic_store_n(&fail, 1, __ATOMIC_RELAXED);
}

static bool
contains_any(NSString *s, const char *const *needles, size_t count)
{
	const char *utf8 = [s UTF8String];
	if (!utf8)
		return false;
	for (size_t i = 0; i < count; i++) {
		if (strstr(utf8, needles[i]) != NULL)
			return true;
	}
	return false;
}

static bool
all_macho_frames(const vm_address_t *pcs, unsigned count)
{
	if (count == 0)
		return false;
	for (unsigned i = 0; i < count; i++) {
		Dl_info info;
		if (pcs[i] == 0 ||
		    dladdr((const void *)(uintptr_t)pcs[i], &info) == 0 ||
		    info.dli_fname == NULL ||
		    strstr(info.dli_fname, "mldr") != NULL) {
			return false;
		}
	}
	return true;
}

static bool
all_nsnumber_macho_frames(NSArray<NSNumber *> *addrs)
{
	if (addrs == nil || [addrs count] == 0)
		return false;
	for (NSNumber *num in addrs) {
		uintptr_t pc = (uintptr_t)[num unsignedLongLongValue];
		Dl_info info;
		if (pc == 0 ||
		    dladdr((const void *)pc, &info) == 0 ||
		    info.dli_fname == NULL ||
		    strstr(info.dli_fname, "mldr") != NULL) {
			return false;
		}
	}
	return true;
}

static bool
all_symbolicated_frames(NSArray<NSString *> *syms)
{
	static const char *const bad_markers[] = { "mldr", "???" };
	if (syms == nil || [syms count] == 0)
		return false;
	for (NSString *sym in syms) {
		if (contains_any(sym, bad_markers, 2))
			return false;
	}
	return true;
}

__attribute__((noinline, disable_tail_calls))
static void
capture_direct_pcs(vm_address_t *buf, unsigned max, unsigned *nb)
{
	thread_stack_async_pcs(buf, max, nb);
}

__attribute__((noinline, disable_tail_calls))
static void
verify_direct_pcs(const char *label)
{
	enum { MAX_PCS = 64 };
	vm_address_t buf[MAX_PCS];
	unsigned nb = 0xdeadbeefu;

	memset(buf, 0, sizeof(buf));
	capture_direct_pcs(buf, MAX_PCS, &nb);
	expect_true(nb >= 2 && nb <= MAX_PCS, label,
	            "direct thread_stack_async_pcs populates nb > 0 valid frames");
	expect_true(nb >= 2 && nb <= MAX_PCS && all_macho_frames(buf, nb), label,
	            "direct frames are Mach-O addresses and do not unwind into mldr");

	Dl_info frame0;
	bool frame0_ok = (nb >= 1 && dladdr((const void *)(uintptr_t)buf[0], &frame0) != 0 &&
	                  frame0.dli_sname != NULL &&
	                  strcmp(frame0.dli_sname, "thread_stack_async_pcs") == 0);
	expect_true(frame0_ok, label, "direct frame[0] is inside thread_stack_async_pcs");

	Dl_info frame1, self_info;
	bool frame1_ok = (nb >= 2 &&
	                  dladdr((const void *)(uintptr_t)buf[1], &frame1) != 0 &&
	                  dladdr((const void *)&capture_direct_pcs, &self_info) != 0 &&
	                  frame1.dli_fbase == self_info.dli_fbase);
	expect_true(frame1_ok, label, "direct frame[1] is inside caller image");

	// Edge cases: max == 0, small max cap, buffer == NULL, nb == NULL.
	vm_address_t sentinel[4] = { 0x1111, 0x2222, 0x3333, 0x4444 };
	unsigned zero_nb = 0xdeadbeefu;
	thread_stack_async_pcs(sentinel, 0, &zero_nb);
	expect_true(zero_nb == 0 && sentinel[0] == 0x1111, label,
	            "max == 0 sets nb = 0 without writing buffer");

	vm_address_t capped[3] = { 0xaaaa, 0xbbbb, 0xcccc };
	unsigned cap_nb = 0;
	thread_stack_async_pcs(capped, 2, &cap_nb);
	expect_true(cap_nb == 2 && capped[2] == 0xcccc, label,
	            "max == 2 bounds writes to 2 slots");

	unsigned null_buf_nb = 0xdeadbeefu;
	thread_stack_async_pcs(NULL, 8, &null_buf_nb);
	expect_true(null_buf_nb == 0, label, "buffer == NULL sets nb = 0 without crashing");

	thread_stack_async_pcs(buf, MAX_PCS, NULL);
	expect_true(true, label, "nb == NULL returns cleanly without crashing");
}

__attribute__((noinline, disable_tail_calls))
static void
verify_foundation_stacks(const char *label)
{
	@autoreleasepool {
		const struct mach_header *self_hdr = _dyld_get_image_header(0);

		NSArray<NSNumber *> *addrs = [NSThread callStackReturnAddresses];
		expect_true(all_nsnumber_macho_frames(addrs), label,
		            "+[NSThread callStackReturnAddresses] returns valid Mach-O frames");

		if ([addrs count] > 0) {
			uintptr_t pc0 = (uintptr_t)[[addrs objectAtIndex:0] unsignedLongLongValue];
			Dl_info info0;
			bool in_caller = (pc0 != 0 &&
			                  dladdr((const void *)pc0, &info0) != 0 &&
			                  info0.dli_fbase == self_hdr);
			expect_true(in_caller, label,
			            "callStackReturnAddresses[0] is in caller binary, not NSThread");
		}

		NSArray<NSString *> *syms = [NSThread callStackSymbols];
		expect_true(all_symbolicated_frames(syms), label,
		            "+[NSThread callStackSymbols] returns frames without unwinding into mldr");

		if ([syms count] > 0) {
			static const char *const skip_names[] = {
				"callStackReturnAddresses",
				"callStackSymbols",
				"thread_stack_async_pcs",
			};
			expect_true(!contains_any([syms objectAtIndex:0], skip_names, 3),
			            label, "callStackSymbols[0] starts at caller frame");
		}

		bool caught = false;
		@try {
			[NSException raise:@"ThreadStackAsyncPcsTestException"
			            format:@"test on %s", label];
		} @catch (NSException *ex) {
			caught = true;
#ifndef __i386__
			NSArray<NSNumber *> *exAddrs = [ex callStackReturnAddresses];
			NSArray<NSString *> *exSyms = [ex callStackSymbols];
			expect_true(all_nsnumber_macho_frames(exAddrs), label,
			            "NSException callStackReturnAddresses populated with Mach-O frames");
			expect_true(all_symbolicated_frames(exSyms), label,
			            "NSException callStackSymbols populated without mldr");
#else
			(void)ex;
#endif
		}
		expect_true(caught, label, "[NSException raise:format:] caught cleanly");
	}
}

#if defined(__arm64__)
static void *
pthread_worker(void *arg)
{
	(void)arg;
	verify_direct_pcs("pthread");
	verify_foundation_stacks("pthread");
	return NULL;
}
#endif

int
main(void)
{
	expect_true(dlsym(RTLD_DEFAULT, "thread_stack_async_pcs") != NULL,
	            "init", "thread_stack_async_pcs symbol is exported");

	verify_direct_pcs("main");
	verify_foundation_stacks("main");

#if defined(__arm64__)
	// On Intel, Darling's host thread-entry trampoline shifts pthread/workqueue stack
	// alignment relative to the Darwin ABI check in thread_stack_pcs.c.
	pthread_t pt;
	int rc = pthread_create(&pt, NULL, pthread_worker, NULL);
	expect_true(rc == 0, "pthread", "pthread_create succeeded");
	if (rc == 0)
		pthread_join(pt, NULL);

	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
		verify_direct_pcs("dispatch_async");
		verify_foundation_stacks("dispatch_async");
		dispatch_semaphore_signal(sem);
	});
	dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
#if !__has_feature(objc_arc)
	dispatch_release(sem);
#endif
#endif

	return __atomic_load_n(&fail, __ATOMIC_RELAXED);
}
