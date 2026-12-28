#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char uchar;
typedef unsigned int Rune;
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) < (b) ? (b) : (a))
#define BETWEEN(x, a, b) ((a) <= (x) && (x) <= (b))
static int ownboxes = 1;
static struct { struct { int height; } font; } dc;
#include "bin/box.h"

/*
 * Lines and blocks as front.c draws them, in cells of all sizes: every line
 * goes on in the next cell just as wide and in the same place, corners have
 * nothing sticking out, blocks that are parts of a cell make a whole one.
 */
static int fails, w, h;
static uchar a[256][100 * 60];
static void bad(const char *what, Rune r) { if (fails++ < 20) fprintf(stderr, "box-check: %s: U+%04X in %dx%d\n", what, r, w, h); }

/* what is covered along an edge (up, right, down, left) */
static void
edge(const uchar *p, int e, uchar *out)
{
	int i, n = e & 1 ? h : w;

	for (i = 0; i < n; i++)
		out[i] = e == 0 ? p[i] : e == 1 ? p[i * w + w - 1] : e == 2 ? p[(h - 1) * w + i] : p[i * w];
}

static int
whole(const Rune *r, int n)
{
	int i, k, sum;

	for (i = 0; i < w * h; i++) {
		for (k = sum = 0; k < n; k++)
			sum += a[r[k] - 0x2500][i];
		if (sum != 255)
			return 0;
	}
	return 1;
}

int
main(void)
{
	/* by weight, a line going up, right, down, left */
	static const Rune half[3][4] = { { 0x2575, 0x2576, 0x2577, 0x2574 }, { 0x2579, 0x257a, 0x257b, 0x2578 }, { 0x2551, 0x2550, 0x2551, 0x2550 } };
	static const uchar *arms;
	uchar x[200], y[200];
	int e, i, v, r, x1, y1, x2, y2, n = 0;

	arms = boxarmsof;
	for (h = 8; h <= 60; h++) {
		for (w = MAX(5, h / 3); w <= h * 2 / 3 + 1; w++) {
			dc.font.height = h;
			for (r = 0; r < 160; r++)
				boxdraw(0x2500 + r, a[r], w, h);
			for (r = 0; r < 128; r++) {
				if (!(v = arms[r]) && !BETWEEN(r, 0x6d, 0x70))
					continue;
				if (!v)
					v = (int[]){ 0x14, 0x50, 0x41, 0x05 }[r - 0x6d];
				n++;
				for (e = 0; e < 4; e++) {
					i = v >> 2 * e & 3;
					edge(a[r], e, x);
					memset(y, 0, sizeof(y));
					if (i)
						edge(a[half[i-1][e] - 0x2500], e, y);
					if (memcmp(x, y, e & 1 ? h : w))
						bad("does not go on in the next cell", 0x2500 + r);
				}
				/* nothing beyond the corner: with no arm that way
				 * all of it is within what the crossing line covers */
				if (r >= 0x50 && r < 0x74)
					continue;
				for (e = 0; e < 4; e++) {
					if (v >> 2 * e & 3)
						continue;
					x1 = y1 = 1000, x2 = y2 = -1;
					for (i = 0; i < w * h; i++) {
						if (a[r][i]) {
							x1 = MIN(x1, i % w), x2 = MAX(x2, i % w);
							y1 = MIN(y1, i / w), y2 = MAX(y2, i / w);
						}
					}
					i = MAX(v >> 2 * ((e + 1) & 3) & 3, v >> 2 * ((e + 3) & 3) & 3);
					if (!i)
						continue;
					edge(a[half[i-1][(e + 1) & 3] - 0x2500], (e + 1) & 3, x);
					for (i = 0; !x[i]; i++)
						;
					if ((e == 0 && y1 < i) || (e == 3 && x1 < i))
						bad("sticks out", 0x2500 + r);
					for (i = (e & 1 ? w : h) - 1; !x[i]; i--)
						;
					if ((e == 2 && y2 > i) || (e == 1 && x2 > i))
						bad("sticks out", 0x2500 + r);
				}
			}
			if (!whole((Rune []){ 0x2580, 0x2584 }, 2) || !whole((Rune []){ 0x258c, 0x2590 }, 2) ||
			    !whole((Rune []){ 0x259a, 0x259e }, 2) || !whole((Rune []){ 0x2596, 0x259c }, 2) ||
			    !whole((Rune []){ 0x2597, 0x259b }, 2) || !whole((Rune []){ 0x2598, 0x259f }, 2) ||
			    !whole((Rune []){ 0x259d, 0x2599 }, 2) || !whole((Rune []){ 0x2588 }, 1))
				bad("parts do not make a whole", 0x2580);
			for (r = 0x82; r <= 0x8f; r++) {
				for (i = v = e = 0; i < w * h; i++) {
					v += a[r][i] != 0;
					e += a[r == 0x89 ? 0x88 : r - 1][i] != 0;
				}
				if (r <= 0x88 ? v < e : v > e)
					bad("eighths out of order", 0x2500 + r);
			}
		}
	}
	if (!fails)
		printf("box-check: %d lines and corners meet their neighbours, blocks make a whole\n", n);
	return fails != 0;
}
