// _os_crash_msg(fmt, msg) (libsystem_c, os/assumes.h, SPI; Apple's git imports it from libSystem) terminates the
// calling process with SIGABRT, with a message, without one or with neither. Each case runs in a child process.
#include <dlfcn.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

extern void _os_crash_msg(const char *fmt, char *msg);

static int termination(const char *fmt, char *msg) {
  int status;
  pid_t pid = fork();

  if (pid == 0) {
    _os_crash_msg(fmt, msg);
    _exit(77); // not reached
  }
  if (waitpid(pid, &status, 0) != pid)
    return -1;
  return WIFSIGNALED(status) ? WTERMSIG(status) : -WEXITSTATUS(status);
}

int main(void) {
  struct { const char *fmt; char *msg; } cases[] = {
    {"recorded message", "payload text"}, {NULL, "payload text"}, {"recorded message", NULL}, {NULL, NULL},
  };

  // a missing symbol would also end each child with SIGABRT, from the dynamic linker
  if (dlsym(RTLD_DEFAULT, "_os_crash_msg") == NULL) {
    fprintf(stderr, "_os_crash_msg is not exported\n");
    return 1;
  }
  for (int i = 0; i < 4; i++) {
    int result = termination(cases[i].fmt, cases[i].msg);
    if (result != SIGABRT) {
      fprintf(stderr, "case %d: terminated with %d, not SIGABRT\n", i, result);
      return 1;
    }
  }
  puts("ok");
  return 0;
}
