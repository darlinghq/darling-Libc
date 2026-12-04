/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The functions behind the <os/assumes.h> macros for the ppc slice, which has no os_log to report an assumption through
 * (assumes.c is not built there): a failed assumption is written to the standard error output, and a crash message is
 * written before the process is aborted.
 */
#if defined(__ppc__)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void
_os_crash(const char *message)
{
	static const char prefix[] = "crash: ";

	(void)write(STDERR_FILENO, prefix, sizeof(prefix) - 1);
	if (message != NULL) {
		(void)write(STDERR_FILENO, message, strlen(message));
	}
	(void)write(STDERR_FILENO, "\n", 1);
	abort();
}

void
_os_assumes_log(uint64_t code)
{
	char text[64];
	int length = snprintf(text, sizeof(text), "assumption failed: 0x%llx\n", (unsigned long long)code);

	if (length > 0) {
		(void)write(STDERR_FILENO, text, (size_t)length);
	}
}

char *
_os_assert_log(uint64_t code)
{
	char text[64];

	snprintf(text, sizeof(text), "assertion failed: 0x%llx", (unsigned long long)code);
	return strdup(text);
}
#endif /* __ppc__ */
