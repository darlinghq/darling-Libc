#define __weak_reference(sym,alias)

/*
 * Darling: clang's bounds-safety attributes live in <ptrcheck.h> and are only keywords
 * under -fbounds-safety, which we do not build with. The headers of Libc-1534.100.14 and
 * later use them, so they have to expand to nothing here. Kept in sync with
 * darling/include/weak_reference.h, which is force-included into every libc compile.
 */
#if !__has_feature(bounds_safety)
#if !defined(__unsafe_indexable)
#define __unsafe_indexable
#define __bidi_indexable
#define __indexable
#define __single
#define __null_terminated
#define __counted_by(x)
#define __sized_by(x)
#define __counted_by_or_null(x)
#define __sized_by_or_null(x)
#define __terminated_by(x)
#endif
#ifndef OS_ASSUME_PTR_ABI_SINGLE_BEGIN
#define OS_ASSUME_PTR_ABI_SINGLE_BEGIN
#define OS_ASSUME_PTR_ABI_SINGLE_END
#endif
#ifndef __swift_nonisolated
#define __swift_nonisolated
#endif
#ifndef __swift_nonisolated_unsafe
#define __swift_nonisolated_unsafe
#endif
/* Darling: from <mach-o/dyld_priv.h> of the dyld this Libc wants; our dyld_priv.h
 * stops at DYLD_MACOSX_VERSION_11_3. Drop this when it catches up. */
#ifndef DYLD_MACOSX_VERSION_15_4
#define DYLD_MACOSX_VERSION_15_4 0x000f0400
#endif
#endif
