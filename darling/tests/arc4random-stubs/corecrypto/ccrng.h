/* host stand-in for arc4random-ccrng-errors.c: only what arc4random.c uses */
#include <stddef.h>
#include <stdint.h>

struct ccrng_state {
	int (*generate)(struct ccrng_state *rng, size_t outlen, void *out);
};

#define ccrng_generate(ctx, outlen, out) ((ctx)->generate((ctx), (outlen), (out)))

struct ccrng_state *ccrng(int *error);
int ccrng_uniform(struct ccrng_state *rng, uint64_t bound, uint64_t *rand);
