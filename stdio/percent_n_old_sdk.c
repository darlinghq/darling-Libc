/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include <stdbool.h>
#include <mach-o/dyld_priv.h>

/*
 * QUIRK: a program linked with an SDK older than 10.13 may use %n in a format string that lives in writable memory; a
 * newer one is stopped. macOS 10.12 and earlier did not have this check, and programs of that time build such strings
 * at run time (gnulib vasnprintf, which GLib bundled). Evidence: inference (the check is described as new in 10.13).
 * macOS 10.14.4 stops such a call whatever SDK the program was linked with, so this is deliberately more permissive
 * than it, to run programs that newer releases no longer run.
 * Test: tests/printf_percent_n_old_sdk.c.
 */
__attribute__((visibility("hidden"))) bool
__printf_allows_dynamic_percent_n(void)
{
	return !dyld_program_sdk_at_least(dyld_platform_version_macOS_10_13);
}
