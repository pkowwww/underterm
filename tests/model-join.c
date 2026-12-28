#include "stubs3.h"
void xdrawcursor(int a, int b, Glyph c, int d, int e, Glyph f) {}
void xdrawline_back(Line a, int b, int c, int d) {}
void xfinishdraw(void) {}
void xdrawtoast(void) {}
int xbarcells(int moved) { return 0; }
void xdrawbar(int y1, int y2, int moved) {}
int xstartdraw(void) { return 0; }
void xscroll(int a, int b, int c) {}
int gr_image_count(void) { return 0; }

/*
 * Characters that share a cell: accents, emoji put together from others,
 * flags. Where they go, that they are copied as they came (from the
 * scrollback, too), and that it does not matter how the output is cut.
 */
static int fails;
static void put(const char *s) { twrite(s, strlen(s), 0); }

static char *
all(void)
{
	selstart(0, 0, 0);
	selextend(term.col - 1, term.row - 1, SEL_REGULAR, 0);
	return getsel();
}

/* the text takes that many columns, and is copied as `copy` (NULL: as it is) */
static void
text(const char *s, int cols, const char *copy)
{
	char *got, *one;
	size_t i, n = strlen(copy ? copy : s);

	for (i = 0; i < 2; i++) {
		tnew(40, 3);
		if (i) {   /* the same in pieces */
			const char *p = s;
			for (; *p; p += one - p) {
				one = (char *)p + 1;
				while ((*one & 0xc0) == 0x80)
					one++;
				twrite(p, one - p, 0);
			}
		} else {
			put(s);
		}
		if (term.c.x != cols) {
			fprintf(stderr, "model-join: \"%s\" takes %d columns, not %d\n", s, term.c.x, cols);
			fails++;
		}
		got = all();
		if (!got || strncmp(got, copy ? copy : s, n) || got[n] != '\n') {
			fprintf(stderr, "model-join: \"%s\" is copied as \"%s\"\n", s, got ? got : "nothing");
			fails++;
		}
		free(got);
	}
}

int
main(void)
{
	static const char *parts[] = { "a", "b ", "e\xcc\x81", "o\xcc\x83\xcc\xa3", "\xe6\x97\xa5",
		"\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb", "\xf0\x9f\x87\xba\xf0\x9f\x87\xa6 ",
		"\xe0\xb8\x81\xe0\xb8\xb3", "\xe2\x9d\xa4\xef\xb8\x8f", "\033[31mx\033[m", "\xd7\xa2\xd6\xb4" };
	static char want[400000], line[4000];
	Rune r[JOINMOST];
	size_t n = 0;
	unsigned long long rs = 88172645463325252ULL;
	int i, k, w;
	char *got, *p, *q;

	if (!setlocale(LC_CTYPE, "C.UTF-8") || wcwidth(0x65e5) != 2) { fprintf(stderr, "no UTF-8 locale\n"); return 1; }
	text("e\xcc\x81x", 2, NULL);                              /* an accent */
	text("x\xcc\xa3\xcc\x82y", 2, NULL);                      /* two of them */
	text("\xd0\xb8\xcc\x86", 1, NULL);                        /* и and a breve */
	text("\xe0\xb8\x81\xe0\xb8\xb3\xe0\xb8\xa5", 3, NULL);     /* Thai: a vowel with a cell of its own */
	text("\xe0\xb8\x97\xe0\xb8\xb5\xe0\xb9\x88", 1, NULL);     /* ... and marks without */
	text("\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbbx", 3, NULL);    /* 👩‍💻 */
	text("\xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x91\xa7\xe2\x80\x8d\xf0\x9f\x91\xa6|", 3, NULL);
	text("\xf0\x9f\x8f\xb3\xef\xb8\x8f\xe2\x80\x8d\xf0\x9f\x8c\x88|", 3, NULL);   /* 🏳️‍🌈 */
	text("\xf0\x9f\x8f\xb4\xe2\x80\x8d\xe2\x98\xa0\xef\xb8\x8f|", 3, NULL);       /* 🏴‍☠️ */
	text("\xf0\x9f\x91\x8d\xf0\x9f\x8f\xbd|", 3, NULL);        /* 👍🏽 */
	text("\xf0\x9f\x87\xba\xf0\x9f\x87\xa6\xf0\x9f\x87\xa9\xf0\x9f\x87\xaa|", 5, NULL); /* two flags */
	text("\xf0\x9f\x87\xba|", 2, NULL);                       /* half of one */
	text("1\xef\xb8\x8f\xe2\x83\xa3|", 3, NULL);               /* 1️⃣ */
	text("a\xe2\x80\x8d" "b", 2, "ab");                        /* a joiner that joins nothing */
	text("a\xe2\x80\x8b\xe2\x80\x8e" "b", 2, "ab");             /* no marks at all */
	text("\xcc\x81" "a", 1, "a");                              /* nothing before it */
	text("\xf0\x9f\x8f\xbd|", 3, NULL);                        /* a skin's colour alone */

	/* over what was there; and what is written over it is alone again */
	tnew(10, 2);
	put("e\xcc\x81\r");
	put("z");
	if (term.line[0][0].u != 'z') { fprintf(stderr, "model-join: a mark is left\n"); fails++; }
	/* one cell takes only so many */
	put("\r\nq");
	for (i = 0; i < 100; i++)
		put("\xcc\x81");
	if (tjoined(term.line[1][0].u, r) != JOINMOST || r[0] != 'q') { fprintf(stderr, "model-join: too many in a cell\n"); fails++; }

	/* through the scrollback, wrapped to another width and back */
	histsize = 3000;
	tnew(60, 5);
	for (i = 0; i < 1500; i++) {
		line[0] = '\0';
		for (k = 0; k < 12; k++) {
			rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17;
			strcat(line, parts[rs % LEN(parts)]);
		}
		strcat(line, "|");
		put(line);
		put("\r\n");
		for (p = line, q = want + n; *p; ) {
			if (*p == '\033') {
				p = strchr(p, 'm') + 1;
				continue;
			}
			*q++ = *p++;
		}
		*q++ = '\n';
		n = q - want;
	}
	for (w = 0; w < 3; w++) {
		if (w)
			tresize(w == 1 ? 23 : 60, 5);
		if (!(got = tgetall()) || strncmp(got, want, n)) {
			for (k = 0; got && got[k] == want[k]; k++)
				;
			fprintf(stderr, "model-join: another text after %d changes of width, from byte %d\n", w, k);
			fails++;
		}
		free(got);
	}

	/* more kinds than there are numbers for: those are left out */
	tnew(10, 2);
	for (i = 0x4e00; i < 0x4e00 + 20000; i++) {
		char b[16];
		size_t l = utf8encode(i, b);

		for (k = 0; k < 4; k++)
			l += utf8encode(0x300 + k, b + l);
		b[l] = '\0';
		put("\r");
		put(b);
	}
	if (joins.n >= JOINEDMAX || tfirst(term.line[0][0].u) != i - 1) { fprintf(stderr, "model-join: past the last number\n"); fails++; }
	if (!fails)
		puts("model-join: characters that share a cell are where they should be, and copied as they came");
	return fails != 0;
}
