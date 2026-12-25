// %n in a format string in writable memory: allowed in a program linked with an SDK older than 10.13 (the check did
// not exist then; a QUIRK, more permissive than macOS 10.14), refused from 10.13 on. Build twice:
//   cc ... -Wl,-platform_version,macos,10.8,10.12 -o old printf_percent_n_old_sdk.c    (prints PASS)
//   cc ... -Wl,-platform_version,macos,10.8,10.14 -DEXPECT_ABORT -o new ...            (prints PASS)
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
	char fmt[16], out[32];
	int status = 0, n = -1;

	strcpy(fmt, "abc%n");
	pid_t child = fork();
	if (child == 0) {
		snprintf(out, sizeof out, fmt, &n);
		_exit(n == 3 ? 0 : 1);
	}
	waitpid(child, &status, 0);
#ifdef EXPECT_ABORT
	int ok = WIFSIGNALED(status);
#else
	int ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
	printf("%s: status 0x%x\n", ok ? "PASS" : "FAIL", status);
	return !ok;
}
