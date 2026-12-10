/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The exact value of a long double of 32-bit PowerPC Darwin, for the conversion of long double to text
 * (__ldtoa in _ldtoa.c, __hldtoa in _hdtoa.c). That long double is a pair of doubles, the high and the low one
 * (Mac OS X ABI Function Call Guide, PowerPC), and its value is their sum. The two need not be adjacent in
 * magnitude (the low double can be far below the last bit of the high one), so the sum is formed as an integer
 * of as many bits as it spans, the form gdtoa takes.
 */
#ifndef _PPC_DD_EXACT_H_
#define _PPC_DD_EXACT_H_

#include "gdtoaimp.h"
#include <stdint.h>

/* A double has a 53-bit significand and its lowest bit is 2^-1074, its highest 2^1023: the sum of two spans at most 2099 bits */
#define DD_WORDS 68

typedef struct {
	ULong bits[DD_WORDS];	/* the magnitude, least significant word first */
	int nbits;		/* its length in bits, 0 if the sum is zero */
	int be;			/* the exponent of the least significant bit: the value is bits * 2^be */
	int sign;		/* 1 if the sum is negative */
} dd_exact;

typedef union { long double e; double d[2]; } dd_pair;

/* The sign, the exponent of the lowest bit and the significand of a finite double that is not zero */
static void
dd_split(double x, int *sign, int *e, uint64_t *m)
{
	U u;
	uint64_t frac;
	int biased;

	dval(&u) = x;
	*sign = word0(&u) >> 31;
	biased = (word0(&u) >> 20) & 0x7ff;
	frac = ((uint64_t)(word0(&u) & 0xfffff) << 32) | word1(&u);
	if (biased == 0) {
		*e = -1074;
		*m = frac;
	} else {
		*e = biased - 1075;
		*m = frac | ((uint64_t)1 << 52);
	}
}

/* Sets w, DD_WORDS words, to m * 2^shift */
static void
dd_place(ULong *w, uint64_t m, int shift)
{
	int word = shift >> 5, off = shift & 31;
	ULong m0 = (ULong)m, m1 = (ULong)(m >> 32);
	int i;

	for (i = 0; i < DD_WORDS; i++)
		w[i] = 0;
	w[word] = m0 << off;
	w[word + 1] = (m1 << off) | (off ? m0 >> (32 - off) : 0);
	w[word + 2] = off ? m1 >> (32 - off) : 0;
}

static int
dd_compare(const ULong *a, const ULong *b)
{
	int i;

	for (i = DD_WORDS - 1; i >= 0; i--)
		if (a[i] != b[i])
			return a[i] > b[i] ? 1 : -1;
	return 0;
}

/* Fills x with the sum of the two finite doubles */
static void
dd_sum(const double d[2], dd_exact *x)
{
	ULong a[DD_WORDS], b[DD_WORDS];
	uint64_t mh = 0, ml = 0;
	int sh = 0, sl = 0, eh = 0, el = 0, i;
	int hasHigh = d[0] != 0, hasLow = d[1] != 0;
	uint64_t carry;

	x->nbits = 0;
	x->be = 0;
	x->sign = 0;
	for (i = 0; i < DD_WORDS; i++)
		x->bits[i] = 0;
	if (hasHigh)
		dd_split(d[0], &sh, &eh, &mh);
	if (hasLow)
		dd_split(d[1], &sl, &el, &ml);
	if (!hasHigh && !hasLow) {
		/* a zero long double has the sign of its high double */
		U u;
		dval(&u) = d[0];
		x->sign = word0(&u) >> 31;
		return;
	}
	if (!hasLow || !hasHigh) {
		/* one of them: its own significand */
		uint64_t m = hasHigh ? mh : ml;
		int e = hasHigh ? eh : el;
		x->sign = hasHigh ? sh : sl;
		x->be = e;
		dd_place(x->bits, m, 0);
	} else {
		int e = eh < el ? eh : el;

		dd_place(a, mh, eh - e);
		dd_place(b, ml, el - e);
		x->be = e;
		if (sh == sl) {
			x->sign = sh;
			carry = 0;
			for (i = 0; i < DD_WORDS; i++) {
				carry += (uint64_t)a[i] + b[i];
				x->bits[i] = (ULong)carry;
				carry >>= 32;
			}
		} else {
			int c = dd_compare(a, b);
			const ULong *big = a, *small = b;

			if (c == 0)
				return;		/* they cancel: zero */
			x->sign = sh;
			if (c < 0) {
				big = b;
				small = a;
				x->sign = sl;
			}
			carry = 0;	/* the borrow */
			for (i = 0; i < DD_WORDS; i++) {
				uint64_t t = (uint64_t)big[i] - small[i] - carry;
				x->bits[i] = (ULong)t;
				carry = (t >> 32) & 1;
			}
		}
	}
	for (i = DD_WORDS - 1; i >= 0 && x->bits[i] == 0; i--)
		;
	if (i >= 0)
		x->nbits = i * 32 + 32 - hi0bits(x->bits[i]);
}

#endif /* _PPC_DD_EXACT_H_ */
