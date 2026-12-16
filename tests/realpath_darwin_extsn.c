/*
 * Copyright (c) 2026 Cristian Magherusan-Stanciu
 *
 * Regression and microbenchmark test for realpath$DARWIN_EXTSN F_GETPATH fast path
 * and mountpoint statfs guard.
 */
#include <sys/param.h>
#include <sys/stat.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef TEST_REALPATH
#define TEST_REALPATH realpath
#endif

#ifndef TEST_CHECK_SUCCESS_ERRNO
#define TEST_CHECK_SUCCESS_ERRNO 1
#endif

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "FAIL line %d: %s (errno=%d)\n", __LINE__, #cond, errno); \
		failures++; \
	} \
} while (0)

#define CHECK_ERR(expr, expected_err) do { \
	errno = 0; \
	char *r_ = (expr); \
	int e_ = errno; \
	if (r_ != NULL || e_ != (expected_err)) { \
		fprintf(stderr, "FAIL line %d: %s -> ptr=%p errno=%d (expected NULL, errno=%d)\n", \
		    __LINE__, #expr, (void *)r_, e_, (expected_err)); \
		failures++; \
	} \
} while (0)

static double elapsed_ms(struct timespec a, struct timespec b) {
	return (b.tv_sec - a.tv_sec) * 1000.0 + (b.tv_nsec - a.tv_nsec) / 1e6;
}

static void run_tree_tests(const char *base_tpl, int expect_host_prefix) {
	char resolved[PATH_MAX];
	char tpl[PATH_MAX];
	char cwd[PATH_MAX];
	char real_dir[PATH_MAX];

	strlcpy(tpl, base_tpl, sizeof(tpl));
	char *tmpdir = mkdtemp(tpl);
	CHECK(tmpdir != NULL);
	if (!tmpdir)
		return;

	CHECK(TEST_REALPATH(tmpdir, real_dir) == real_dir);
	if (expect_host_prefix)
		CHECK(strncmp(real_dir, "/Volumes/SystemRoot/", 20) == 0);
	else
		CHECK(strncmp(real_dir, "/Volumes/SystemRoot/", 20) != 0);

	/* Create a/b/sub/file.txt */
	char dir_a[PATH_MAX], dir_b[PATH_MAX], dir_sub[PATH_MAX];
	char reg_file[PATH_MAX], hard_link[PATH_MAX], expected_file[PATH_MAX];
	snprintf(dir_a, sizeof(dir_a), "%s/a", real_dir);
	snprintf(dir_b, sizeof(dir_b), "%s/a/b", real_dir);
	snprintf(dir_sub, sizeof(dir_sub), "%s/a/b/sub", real_dir);
	CHECK(mkdir(dir_a, 0755) == 0);
	CHECK(mkdir(dir_b, 0755) == 0);
	CHECK(mkdir(dir_sub, 0755) == 0);

	snprintf(reg_file, sizeof(reg_file), "%s/file.txt", dir_sub);
	int fd = open(reg_file, O_CREAT | O_WRONLY | O_TRUNC, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	snprintf(expected_file, sizeof(expected_file), "%s/a/b/sub/file.txt", real_dir);

	/* Hard link: resolved path must preserve the requested link name */
	snprintf(hard_link, sizeof(hard_link), "%s/hardlink.txt", dir_sub);
	CHECK(link(reg_file, hard_link) == 0);
	CHECK(TEST_REALPATH(reg_file, resolved) == resolved && strcmp(resolved, expected_file) == 0);
	CHECK(TEST_REALPATH(hard_link, resolved) == resolved && strcmp(resolved, hard_link) == 0);

	/* Relative path resolution, errno preservation, and inresolved == NULL */
	CHECK(getcwd(cwd, sizeof(cwd)) != NULL);
	CHECK(chdir(real_dir) == 0);
	errno = 1234;
	CHECK(TEST_REALPATH(".", resolved) == resolved && strcmp(resolved, real_dir) == 0);
	if (TEST_CHECK_SUCCESS_ERRNO) CHECK(errno == 1234);
	errno = 1234;
	CHECK(TEST_REALPATH("./a/b/sub/file.txt", resolved) == resolved && strcmp(resolved, expected_file) == 0);
	if (TEST_CHECK_SUCCESS_ERRNO) CHECK(errno == 1234);
	errno = 1234;
	CHECK(TEST_REALPATH("./a/b/sub/../sub/file.txt", resolved) == resolved && strcmp(resolved, expected_file) == 0);
	if (TEST_CHECK_SUCCESS_ERRNO) CHECK(errno == 1234);

	char *alloc_res = TEST_REALPATH("a/b/sub/file.txt", NULL);
	CHECK(alloc_res != NULL && strcmp(alloc_res, expected_file) == 0);
	free(alloc_res);
	CHECK_ERR(TEST_REALPATH("a/b/sub/does_not_exist_999", NULL), ENOENT);

	/* Symlinks: relative, absolute, multi-hop, deep sym_dir/.., depth-15 chain */
	char sym_rel[PATH_MAX], sym_abs[PATH_MAX], sym_hop[PATH_MAX];
	char sym_dir[PATH_MAX], via_sym_dir[PATH_MAX], sym_dir_dotdot[PATH_MAX];
	char sym_dangle[PATH_MAX], expected_dangle[PATH_MAX];
	char sym_loop_a[PATH_MAX], sym_loop_b[PATH_MAX], sym_host[PATH_MAX];
	snprintf(sym_rel, sizeof(sym_rel), "%s/sym_rel", real_dir);
	snprintf(sym_abs, sizeof(sym_abs), "%s/sym_abs", real_dir);
	snprintf(sym_hop, sizeof(sym_hop), "%s/sym_hop", real_dir);
	snprintf(sym_dir, sizeof(sym_dir), "%s/sym_dir", real_dir);
	snprintf(via_sym_dir, sizeof(via_sym_dir), "%s/file.txt", sym_dir);
	snprintf(sym_dir_dotdot, sizeof(sym_dir_dotdot), "%s/..", sym_dir);
	snprintf(sym_dangle, sizeof(sym_dangle), "%s/sym_dangle", real_dir);
	snprintf(expected_dangle, sizeof(expected_dangle), "%s/does_not_exist", real_dir);
	snprintf(sym_loop_a, sizeof(sym_loop_a), "%s/loop_a", real_dir);
	snprintf(sym_loop_b, sizeof(sym_loop_b), "%s/loop_b", real_dir);
	snprintf(sym_host, sizeof(sym_host), "%s/sym_host", real_dir);

	CHECK(symlink("a/b/sub/file.txt", sym_rel) == 0);
	CHECK(symlink(expected_file, sym_abs) == 0);
	CHECK(symlink("sym_rel", sym_hop) == 0);
	CHECK(symlink("a/b/sub", sym_dir) == 0);
	CHECK(symlink("does_not_exist", sym_dangle) == 0);
	CHECK(symlink("loop_b", sym_loop_a) == 0);
	CHECK(symlink("loop_a", sym_loop_b) == 0);
	CHECK(symlink("/Volumes/SystemRoot/usr/bin", sym_host) == 0);

	CHECK(TEST_REALPATH(sym_rel, resolved) == resolved && strcmp(resolved, expected_file) == 0);
	CHECK(TEST_REALPATH(sym_abs, resolved) == resolved && strcmp(resolved, expected_file) == 0);
	CHECK(TEST_REALPATH(sym_hop, resolved) == resolved && strcmp(resolved, expected_file) == 0);
	CHECK(TEST_REALPATH(via_sym_dir, resolved) == resolved && strcmp(resolved, expected_file) == 0);
	/* sym_dir/.. must walk through symlink target a/b/sub/.. -> a/b */
	CHECK(TEST_REALPATH(sym_dir_dotdot, resolved) == resolved && strcmp(resolved, dir_b) == 0);
	CHECK(TEST_REALPATH(sym_host, resolved) == resolved && strcmp(resolved, "/Volumes/SystemRoot/usr/bin") == 0);

	/* Dangling symlink must return NULL/ENOENT AND leave expanded target in resolved */
	memset(resolved, 0x5a, sizeof(resolved));
	CHECK_ERR(TEST_REALPATH(sym_dangle, resolved), ENOENT);
	CHECK(strcmp(resolved, expected_dangle) == 0);
	CHECK_ERR(TEST_REALPATH(sym_loop_a, resolved), ELOOP);

	/* Shared-cache framework symlink pattern: Foo.framework/Foo -> Versions/Current/Foo -> Versions/A/Foo (missing) */
	char fw_dir[PATH_MAX], fw_vers[PATH_MAX], fw_va[PATH_MAX];
	char fw_cur[PATH_MAX], fw_bin[PATH_MAX], fw_expected[PATH_MAX];
	snprintf(fw_dir, sizeof(fw_dir), "%s/Foo.framework", real_dir);
	snprintf(fw_vers, sizeof(fw_vers), "%s/Versions", fw_dir);
	snprintf(fw_va, sizeof(fw_va), "%s/A", fw_vers);
	snprintf(fw_cur, sizeof(fw_cur), "%s/Current", fw_vers);
	snprintf(fw_bin, sizeof(fw_bin), "%s/Foo", fw_dir);
	snprintf(fw_expected, sizeof(fw_expected), "%s/Foo", fw_va);
	CHECK(mkdir(fw_dir, 0755) == 0);
	CHECK(mkdir(fw_vers, 0755) == 0);
	CHECK(mkdir(fw_va, 0755) == 0);
	CHECK(symlink("A", fw_cur) == 0);
	CHECK(symlink("Versions/Current/Foo", fw_bin) == 0);
	memset(resolved, 0x5a, sizeof(resolved));
	CHECK_ERR(TEST_REALPATH(fw_bin, resolved), ENOENT);
	CHECK(strcmp(resolved, fw_expected) == 0);

	/* Deep symlink chain (depth 15 > vchroot 10-hop limit) */
	char deep_links[15][PATH_MAX];
	for (int i = 0; i < 15; ++i) {
		snprintf(deep_links[i], sizeof(deep_links[i]), "%s/deep_%d", real_dir, i);
		if (i == 0) {
			CHECK(symlink("a/b/sub/file.txt", deep_links[i]) == 0);
		} else {
			char target_name[32];
			snprintf(target_name, sizeof(target_name), "deep_%d", i - 1);
			CHECK(symlink(target_name, deep_links[i]) == 0);
		}
	}
	CHECK(TEST_REALPATH(deep_links[14], resolved) == resolved && strcmp(resolved, expected_file) == 0);

	/* chmod 0000 file fallback (open EACCES falls back cleanly) */
	char no_perm[PATH_MAX];
	snprintf(no_perm, sizeof(no_perm), "%s/noperm.txt", dir_sub);
	fd = open(no_perm, O_CREAT | O_WRONLY | O_TRUNC, 0600);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	CHECK(chmod(no_perm, 0000) == 0);
	errno = 2345;
	CHECK(TEST_REALPATH("a/b/sub/noperm.txt", resolved) == resolved && strcmp(resolved, no_perm) == 0);
	if (TEST_CHECK_SUCCESS_ERRNO) CHECK(errno == 2345);
	CHECK(chmod(no_perm, 0600) == 0);

	/* chmod 0111 execute-only directory fallback */
	char exec_only_dir[PATH_MAX], exec_only_file[PATH_MAX];
	snprintf(exec_only_dir, sizeof(exec_only_dir), "%s/execonly", real_dir);
	snprintf(exec_only_file, sizeof(exec_only_file), "%s/inner.txt", exec_only_dir);
	CHECK(mkdir(exec_only_dir, 0755) == 0);
	fd = open(exec_only_file, O_CREAT | O_WRONLY | O_TRUNC, 0644);
	CHECK(fd >= 0);
	if (fd >= 0) close(fd);
	CHECK(chmod(exec_only_dir, 0111) == 0);
	errno = 3456;
	CHECK(TEST_REALPATH(exec_only_dir, resolved) == resolved && strcmp(resolved, exec_only_dir) == 0);
	if (TEST_CHECK_SUCCESS_ERRNO) CHECK(errno == 3456);
	CHECK(TEST_REALPATH(exec_only_file, resolved) == resolved && strcmp(resolved, exec_only_file) == 0);
	CHECK(chmod(exec_only_dir, 0755) == 0);

	/* FIFO fallback (must never block in open) */
	char fifo_path[PATH_MAX];
	snprintf(fifo_path, sizeof(fifo_path), "%s/test.fifo", dir_sub);
	CHECK(mkfifo(fifo_path, 0600) == 0);
	errno = 4567;
	CHECK(TEST_REALPATH("a/b/sub/test.fifo", resolved) == resolved && strcmp(resolved, fifo_path) == 0);
	if (TEST_CHECK_SUCCESS_ERRNO) CHECK(errno == 4567);

	/* Cleanup */
	chdir(cwd);
	for (int i = 14; i >= 0; --i)
		unlink(deep_links[i]);
	unlink(fw_bin);
	unlink(fw_cur);
	rmdir(fw_va);
	rmdir(fw_vers);
	rmdir(fw_dir);
	unlink(exec_only_file);
	rmdir(exec_only_dir);
	unlink(sym_host);
	unlink(sym_loop_a);
	unlink(sym_loop_b);
	unlink(sym_dangle);
	unlink(sym_dir);
	unlink(sym_hop);
	unlink(sym_abs);
	unlink(sym_rel);
	unlink(fifo_path);
	unlink(no_perm);
	unlink(hard_link);
	unlink(reg_file);
	rmdir(dir_sub);
	rmdir(dir_b);
	rmdir(dir_a);
	rmdir(real_dir);
}

int main(void) {
	char resolved[PATH_MAX];

	/* 1. Basic paths, slash boundaries, vchroot boundaries, errno preservation */
	errno = 1234;
	CHECK(TEST_REALPATH("/", resolved) == resolved && strcmp(resolved, "/") == 0);
	CHECK(errno == 1234);

	CHECK(TEST_REALPATH("///////", resolved) == resolved && strcmp(resolved, "/") == 0);
	CHECK(TEST_REALPATH("/usr/bin///", resolved) == resolved && strcmp(resolved, "/usr/bin") == 0);
	CHECK(TEST_REALPATH("/Volumes/SystemRoot", resolved) == resolved && strcmp(resolved, "/Volumes/SystemRoot") == 0);
	CHECK(TEST_REALPATH("/Volumes/SystemRoot///", resolved) == resolved && strcmp(resolved, "/Volumes/SystemRoot") == 0);
	CHECK(TEST_REALPATH("/Volumes/SystemRoot/..", resolved) == resolved && strcmp(resolved, "/Volumes") == 0);

	/* PATH_MAX-1, PATH_MAX (valid for leading '/' + 1023), and PATH_MAX+1 (ENAMETOOLONG) */
	char slashes[PATH_MAX + 2];
	memset(slashes, '/', PATH_MAX + 1);
	slashes[PATH_MAX - 1] = '\0';
	CHECK(TEST_REALPATH(slashes, resolved) == resolved && strcmp(resolved, "/") == 0);
	slashes[PATH_MAX - 1] = '/';
	slashes[PATH_MAX] = '\0';
	CHECK(TEST_REALPATH(slashes, resolved) == resolved && strcmp(resolved, "/") == 0);
	slashes[PATH_MAX] = '/';
	slashes[PATH_MAX + 1] = '\0';
	CHECK_ERR(TEST_REALPATH(slashes, resolved), ENAMETOOLONG);

	/* 2. Null, empty, missing, lexical '..' across missing parent, ENAMETOOLONG */
	CHECK_ERR(TEST_REALPATH(NULL, resolved), EINVAL);
	CHECK_ERR(TEST_REALPATH("", resolved), ENOENT);
	CHECK_ERR(TEST_REALPATH("/nonexistent_path_xyz_12345", resolved), ENOENT);
	CHECK_ERR(TEST_REALPATH("/nonexistent_xyz_12345/../usr/bin", resolved), ENOENT);

	char too_long[PATH_MAX + 32];
	too_long[0] = '/';
	memset(too_long + 1, 'a', sizeof(too_long) - 2);
	too_long[sizeof(too_long) - 1] = '\0';
	CHECK_ERR(TEST_REALPATH(too_long, resolved), ENAMETOOLONG);

	/* 3. Tree tests: both an in-prefix dir and host (/tmp -> /Volumes/SystemRoot/tmp) */
	const char *in_prefix_candidates[] = {
		"/private/var/tmp", "/var/tmp", "/private/var/log", "/private/var/run", getenv("HOME"), NULL
	};
	char in_prefix_tpl[PATH_MAX];
	int ran_in_prefix = 0;
	for (int i = 0; in_prefix_candidates[i] != NULL; ++i) {
		const char *cand = in_prefix_candidates[i];
		if (cand[0] != '\0' && access(cand, W_OK | X_OK) == 0 &&
		    TEST_REALPATH(cand, resolved) == resolved &&
		    strncmp(resolved, "/Volumes/SystemRoot/", 20) != 0) {
			snprintf(in_prefix_tpl, sizeof(in_prefix_tpl), "%s/realpath_extsn_XXXXXX", cand);
			run_tree_tests(in_prefix_tpl, 0);
			ran_in_prefix = 1;
			break;
		}
	}
	CHECK(ran_in_prefix);
	run_tree_tests("/tmp/realpath_extsn_XXXXXX", 1);

	/* 4. Microbenchmark: 500 existing host paths + 1000 missing host paths */
	struct timespec t0, t1, t2;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	for (int i = 0; i < 500; ++i) {
		const char *target = (i & 1) ? "/usr/lib/libSystem.B.dylib" : "/Volumes/SystemRoot/usr/bin/env";
		CHECK(TEST_REALPATH(target, resolved) == resolved);
	}
	clock_gettime(CLOCK_MONOTONIC, &t1);
	for (int i = 0; i < 1000; ++i) {
		char miss[128];
		snprintf(miss, sizeof(miss), "/Volumes/SystemRoot/usr/local/nonexistent_dir_%d/libFoo.dylib", i);
		CHECK(TEST_REALPATH(miss, resolved) == NULL && errno == ENOENT);
	}
	clock_gettime(CLOCK_MONOTONIC, &t2);
	printf("realpath-bench existing-500=%.3f ms missing-1000=%.3f ms total=%.3f ms failures=%d\n",
	    elapsed_ms(t0, t1), elapsed_ms(t1, t2), elapsed_ms(t0, t2), failures);

	printf(failures ? "FAIL\n" : "PASS\n");
	return failures ? 1 : 0;
}
