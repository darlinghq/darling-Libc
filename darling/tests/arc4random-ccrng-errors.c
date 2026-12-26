// arc4random(3) functions cannot report an error, so they must stop the process when corecrypto fails instead of
// returning memory that was never filled. This builds gen/FreeBSD/arc4random.c on the host with a stand-in
// corecrypto. Each case runs in a child process. From the repository root:
//   cc -Idarling/tests/arc4random-stubs darling/tests/arc4random-ccrng-errors.c -o arc4random-ccrng-errors
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define __APPLE__ 1
#define __FBSDID(x)
#define __private_extern__
#ifndef __unused
#define __unused __attribute__((unused))
#endif
#include "../../gen/FreeBSD/arc4random.c"

static int fail_handle, fail_random, bad_bound;

static int generate(struct ccrng_state *state, size_t outlen, void *out) {
  (void)state;
  if (fail_random)
    return -1;
  memset(out, 0x5a, outlen);
  return 0;
}

static struct ccrng_state state = {generate};

struct ccrng_state *ccrng(int *error) {
  *error = fail_handle;
  return fail_handle ? NULL : &state;
}

int ccrng_uniform(struct ccrng_state *r, uint64_t bound, uint64_t *value) {
  (void)r;
  if (fail_random)
    return -1;
  if (bound == 0) { // corecrypto would divide by zero
    bad_bound = 1;
    return -1;
  }
  *value = bound - 1;
  return 0;
}

static void word(void) { (void)arc4random(); }
static void short_buffer(void) { unsigned char b[4]; arc4random_buf(b, sizeof b); }
static void long_buffer(void) { unsigned char b[1024]; arc4random_buf(b, sizeof b); }
static void bound_two(void) { (void)arc4random_uniform(2); }

static int small_bounds(void) {
  return arc4random_uniform(0) == 0 && arc4random_uniform(1) == 0 && !bad_bound;
}

static int normal(void) {
  unsigned char b[5] = {0, 0, 0, 0, 0};
  arc4random_buf(b, 0);
  if (b[0] != 0)
    return 0;
  arc4random_buf(b, 4);
  return memcmp(b, "\x5a\x5a\x5a\x5a", 4) == 0 && b[4] == 0 && arc4random() == 0x5a5a5a5a && small_bounds() &&
         arc4random_uniform(2) == 1;
}

static int failures;

// the call must end the child with SIGABRT, without coming back
static void must_stop(const char *what, void (*call)(void)) {
  int status = 0;
  pid_t pid = fork();
  if (pid == 0) {
    call();
    _exit(0);
  }
  if (waitpid(pid, &status, 0) != pid || !WIFSIGNALED(status) || WTERMSIG(status) != SIGABRT) {
    printf("FAIL %s: returned\n", what);
    fflush(stdout);
    failures++;
  }
}

static void must_pass(const char *what, int (*call)(void)) {
  int status = 0;
  pid_t pid = fork();
  if (pid == 0)
    _exit(call() ? 0 : 1);
  if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    printf("FAIL %s\n", what);
    fflush(stdout);
    failures++;
  }
}

int main(void) {
  must_pass("working generator", normal);

  fail_random = 1;
  must_stop("arc4random", word);
  must_stop("arc4random_buf, 4 bytes", short_buffer);
  must_stop("arc4random_buf, 1024 bytes", long_buffer);
  must_stop("arc4random_uniform(2)", bound_two);
  must_pass("bounds 0 and 1 draw nothing", small_bounds);

  fail_random = 0;
  fail_handle = 1;
  must_stop("no ccrng() handle", word);

  printf("%d failure(s)\n", failures);
  return failures != 0;
}
