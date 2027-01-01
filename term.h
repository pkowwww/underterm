/* See LICENSE for license details. */

#include <stdint.h>
#include <sys/types.h>
#include <time.h>

/* macros */
#define MIN(a, b)		((a) < (b) ? (a) : (b))
#define MAX(a, b)		((a) < (b) ? (b) : (a))
#define LEN(a)			(sizeof(a) / sizeof(a)[0])
#define BETWEEN(x, a, b)	((a) <= (x) && (x) <= (b))
#define DIVCEIL(n, d)		(((n) + ((d) - 1)) / (d))
#define DEFAULT(a, b)		(a) = (a) ? (a) : (b)
#define LIMIT(x, a, b)		(x) = (x) < (a) ? (a) : (x) > (b) ? (b) : (x)
#define ATTRCMP(a, b)		((a).mode != (b).mode || (a).fg != (b).fg || \
				(a).bg != (b).bg || (a).decor != (b).decor)
#define TIMEDIFF(t1, t2)	((t1.tv_sec-t2.tv_sec)*1000 + \
				(t1.tv_nsec-t2.tv_nsec)/1E6)
#define MODBIT(x, set, bit)	((set) ? ((x) |= (bit)) : ((x) &= ~(bit)))

#define TRUECOLOR(r,g,b)	(1 << 24 | (r) << 16 | (g) << 8 | (b))
#define IS_TRUECOL(x)		(1 << 24 & (x))

// This decor color indicates that the fg color should be used. Note that it's
// not a 24-bit color because the 25-th bit is not set.
#define DECOR_DEFAULT_COLOR	0x0ffffff

enum glyph_attribute {
	ATTR_NULL       = 0,
	ATTR_BOLD       = 1 << 0,
	ATTR_FAINT      = 1 << 1,
	ATTR_ITALIC     = 1 << 2,
	ATTR_UNDERLINE  = 1 << 3,
	ATTR_BLINK      = 1 << 4,
	ATTR_REVERSE    = 1 << 5,
	ATTR_INVISIBLE  = 1 << 6,
	ATTR_STRUCK     = 1 << 7,
	ATTR_WRAP       = 1 << 8,
	ATTR_WIDE       = 1 << 9,
	ATTR_WDUMMY     = 1 << 10,
	ATTR_PROMPT     = 1 << 12, /* on a row's first cell: a shell prompt starts here (OSC 133;A) */
	ATTR_WPAD       = 1 << 11, /* left empty at a row's end: a wide character did not fit */
	ATTR_BOLD_FAINT = ATTR_BOLD | ATTR_FAINT,
	ATTR_IMAGE      = 1 << 14,
};

enum selection_mode {
	SEL_IDLE = 0,
	SEL_EMPTY = 1,
	SEL_READY = 2
};

enum selection_type {
	SEL_REGULAR = 1,
	SEL_RECTANGULAR = 2
};

enum selection_snap {
	SNAP_WORD = 1,
	SNAP_LINE = 2
};

enum underline_style {
	UNDERLINE_STRAIGHT = 1,
	UNDERLINE_DOUBLE = 2,
	UNDERLINE_CURLY = 3,
	UNDERLINE_DOTTED = 4,
	UNDERLINE_DASHED = 5,
};

typedef unsigned char uchar;
typedef unsigned int uint;
typedef unsigned long ulong;
typedef unsigned short ushort;

typedef uint_least32_t Rune;

#define Glyph Glyph_
typedef struct {
	Rune u;           /* character code */
	ushort mode;      /* attribute flags */
	ushort link;      /* a link (OSC 8) the cell belongs to: tlinkat; 0 none */
	uint32_t fg;      /* foreground  */
	uint32_t bg;      /* background  */
	uint32_t decor;   /* decoration (like underline) */
} Glyph;

typedef Glyph *Line;

/*
 * Several characters that share a cell (a letter and its accents, an emoji
 * put together from others, the two letters of a flag) are one number from
 * here on in it, which tjoined gives back as what it stands for.
 */
#define JOINED     0x200000
#define JOINEDMAX  0x10000    /* how many there can be */
#define JOINMOST   16         /* characters in one */
#define ISJOINED(u) ((u) >= JOINED && (u) < JOINED + JOINEDMAX)
int tjoined(Rune u, Rune *out);   /* room for JOINMOST; how many */
Rune tfirst(Rune u);              /* the first of them */

typedef union {
	int i;
	uint ui;
	float f;
	const void *v;
	const char *s;
} Arg;

void die(const char *, ...);
void complain(const char *, ...);
void redraw(void);
void tfulldirt(void);
extern int termpartly;
int tchangedrows(uchar *);
int talldirty(void);
void draw(void);

void printscreen(const Arg *);
void printsel(const Arg *);
void sendbreak(const Arg *);
void toggleprinter(const Arg *);

int tattrset(int);
int kscroll(int);
int tscrollback(int *);
void tscrollto(int);
int tpromptjump(int);
void tfind(int);
int tfinding(void);
int tfindcold(void);
void tfindgo(int);
void tfindtext(const char *, size_t);
int tfindbar(char *, size_t);
int tpagerows(void);
int tsyncstate(void);
int tsyncwait(const struct timespec *, double *);
void tnew(int, int);
void tresize(int, int);
void tsetdirtattr(int);
void ttyhangup(void);
int ttynew(const char *, char *, const char *, char **);
size_t ttyread(void);
int ttywaitfd(int *);
void ttyresize(int, int);
void ttywrite(const char *, size_t, int);
int ttyflush(void);
int ttywaiting(void);
void ttypaste(char *, size_t, int, int);
void ttyuse(int);
char *tgetall(void);
void tclearhist(void);
void thistsize(int);

void resettitle(void);

void selclear(void);
void selinit(void);
void selstart(int, int, int);
void tselectall(void);
void selextend(int, int, int, int);
int selfollow(void);
void selfollowed(void);
int selshift(void);
int selected(int, int);
int tcellgoeson(int, int, int (*)(const Glyph *, const Glyph *));
char *getsel(void);

Glyph getglyphat(int, int);
int tbacked(int, int, Glyph *);
int tedgerow(int);
char *tlinkat(int, int, int *, int *, int *, int *);
void tdirtrows(int, int);
int tkbdflags(void);
void tleftmodes(void);

size_t utf8encode(Rune, char *);
size_t utf8decode(const char *, Rune *, size_t);

void *xmalloc(size_t);
void *xcalloc(size_t, size_t);
void *xrealloc(void *, size_t);
char *xstrdup(const char *);

extern int histsize; /* rows of scrollback kept at most */

/* config.h globals */
extern char *utmp;
extern char *scroll;
extern char *stty_args;
extern char *vtiden;
extern wchar_t *worddelimiters;
extern int allowaltscreen;
extern int allowwindowops;
extern char *termname;
extern unsigned int tabspaces;
extern unsigned int defaultfg;
extern unsigned int defaultbg;
extern unsigned int defaultcs;

// Accessors to decoration properties stored in `decor`.
// The 25-th bit is used to indicate if it's a 24-bit color.
static inline uint32_t tgetdecorcolor(Glyph *g) { return g->decor & 0x1ffffff; }
static inline uint32_t tgetdecorstyle(Glyph *g) { return (g->decor >> 25) & 0x7; }
static inline void tsetdecorcolor(Glyph *g, uint32_t color) {
	g->decor = (g->decor & ~0x1ffffff) | (color & 0x1ffffff);
}
static inline void tsetdecorstyle(Glyph *g, uint32_t style) {
	g->decor = (g->decor & ~(0x7 << 25)) | ((style & 0x7) << 25);
}


// Some accessors to image placeholder properties stored in `u`:
// - row (1-base) - 9 bits
// - column (1-base) - 9 bits
// - most significant byte of the image id plus 1 - 9 bits (0 means unspecified,
//   don't forget to subtract 1).
// - the original number of diacritics (0, 1, 2, or 3) - 2 bits
// - whether this is a classic (1) or Unicode (0) placeholder - 1 bit
static inline uint32_t tgetimgrow(Glyph *g) { return g->u & 0x1ff; }
static inline uint32_t tgetimgcol(Glyph *g) { return (g->u >> 9) & 0x1ff; }
static inline uint32_t tgetimgid4thbyteplus1(Glyph *g) { return (g->u >> 18) & 0x1ff; }
static inline uint32_t tgetimgdiacriticcount(Glyph *g) { return (g->u >> 27) & 0x3; }
static inline uint32_t tgetisclassicplaceholder(Glyph *g) { return (g->u >> 29) & 0x1; }
static inline void tsetimgrow(Glyph *g, uint32_t row) {
	g->u = (g->u & ~0x1ff) | (row & 0x1ff);
}
static inline void tsetimgcol(Glyph *g, uint32_t col) {
	g->u = (g->u & ~(0x1ff << 9)) | ((col & 0x1ff) << 9);
}
static inline void tsetimg4thbyteplus1(Glyph *g, uint32_t byteplus1) {
	g->u = (g->u & ~(0x1ff << 18)) | ((byteplus1 & 0x1ff) << 18);
}
static inline void tsetimgdiacriticcount(Glyph *g, uint32_t count) {
	g->u = (g->u & ~(0x3 << 27)) | ((count & 0x3) << 27);
}
static inline void tsetisclassicplaceholder(Glyph *g, uint32_t isclassic) {
	g->u = (g->u & ~(0x1 << 29)) | ((isclassic & 0x1) << 29);
}

/// Returns the full image id. This is a naive implementation, if the most
/// significant byte is not specified, it's assumed to be 0 instead of inferring
/// it from the cells to the left.
static inline uint32_t tgetimgid(Glyph *g) {
	uint32_t msb = tgetimgid4thbyteplus1(g);
	if (msb != 0)
		--msb;
	return (msb << 24) | (g->fg & 0xFFFFFF);
}

/// Sets the full image id.
static inline void tsetimgid(Glyph *g, uint32_t id) {
	g->fg = (id & 0xFFFFFF) | (1 << 24);
	tsetimg4thbyteplus1(g, ((id >> 24) & 0xFF) + 1);
}

static inline uint32_t tgetimgplacementid(Glyph *g) {
	if (tgetdecorcolor(g) == DECOR_DEFAULT_COLOR)
		return 0;
	return g->decor & 0xFFFFFF;
}

static inline void tsetimgplacementid(Glyph *g, uint32_t id) {
	g->decor = (id & 0xFFFFFF) | (1 << 24);
}

/* The layer of image cells under the text (placements with z < 0). */
Line tunderline(int y);
void trest(void);
int tpack(void);
int twrapsome(int);
int tunderspan(int, int *, int *, uint32_t *, uint32_t *, int *);
int selectedrow(int);

/*
 * An emoji by default (Emoji_Presentation in Unicode's emoji-data.txt), two
 * cells wide and colour without U+FE0F: 🌑, 🔥, ⭐. wcwidth says so only in
 * some locales (in the C locale it says one cell for 🌑, and U+FE0F a cell of
 * its own), so the width of these is not left to it. Only these: 🖥, 🌡 and
 * other pictures of the same blocks are one cell for every program. Not the
 * letters flags are made of either: they are one cell each, two a flag.
 */
static inline int
isemojipresentation(Rune u)
{
	if (u < 0x231a || (u > 0x2b55 && u < 0x1f004) || u > 0x1faff)
		return 0;
	if (u < 0x10000)
		return (u >= 0x231a && u <= 0x231b) || (u >= 0x23e9 && u <= 0x23ec) ||
	       u == 0x23f0 || u == 0x23f3 || (u >= 0x25fd && u <= 0x25fe) ||
	       (u >= 0x2614 && u <= 0x2615) || (u >= 0x2648 && u <= 0x2653) ||
	       u == 0x267f || u == 0x2693 || u == 0x26a1 ||
	       (u >= 0x26aa && u <= 0x26ab) || (u >= 0x26bd && u <= 0x26be) ||
	       (u >= 0x26c4 && u <= 0x26c5) || u == 0x26ce || u == 0x26d4 ||
	       u == 0x26ea || (u >= 0x26f2 && u <= 0x26f3) || u == 0x26f5 ||
	       u == 0x26fa || u == 0x26fd || u == 0x2705 ||
	       (u >= 0x270a && u <= 0x270b) || u == 0x2728 || u == 0x274c ||
	       u == 0x274e || (u >= 0x2753 && u <= 0x2755) || u == 0x2757 ||
	       (u >= 0x2795 && u <= 0x2797) || u == 0x27b0 || u == 0x27bf ||
	       (u >= 0x2b1b && u <= 0x2b1c) || u == 0x2b50 || u == 0x2b55;
	return u == 0x1f004 || u == 0x1f0cf || u == 0x1f18e ||
	       (u >= 0x1f191 && u <= 0x1f19a) || u == 0x1f201 ||
	       u == 0x1f21a || u == 0x1f22f ||
	       (u >= 0x1f232 && u <= 0x1f236) ||
	       (u >= 0x1f238 && u <= 0x1f23a) ||
	       (u >= 0x1f250 && u <= 0x1f251) ||
	       (u >= 0x1f300 && u <= 0x1f320) ||
	       (u >= 0x1f32d && u <= 0x1f335) ||
	       (u >= 0x1f337 && u <= 0x1f37c) ||
	       (u >= 0x1f37e && u <= 0x1f393) ||
	       (u >= 0x1f3a0 && u <= 0x1f3ca) ||
	       (u >= 0x1f3cf && u <= 0x1f3d3) ||
	       (u >= 0x1f3e0 && u <= 0x1f3f0) || u == 0x1f3f4 ||
	       (u >= 0x1f3f8 && u <= 0x1f43e) || u == 0x1f440 ||
	       (u >= 0x1f442 && u <= 0x1f4fc) ||
	       (u >= 0x1f4ff && u <= 0x1f53d) ||
	       (u >= 0x1f54b && u <= 0x1f54e) ||
	       (u >= 0x1f550 && u <= 0x1f567) || u == 0x1f57a ||
	       (u >= 0x1f595 && u <= 0x1f596) || u == 0x1f5a4 ||
	       (u >= 0x1f5fb && u <= 0x1f64f) ||
	       (u >= 0x1f680 && u <= 0x1f6c5) || u == 0x1f6cc ||
	       (u >= 0x1f6d0 && u <= 0x1f6d2) ||
	       (u >= 0x1f6d5 && u <= 0x1f6d8) ||
	       (u >= 0x1f6dc && u <= 0x1f6df) ||
	       (u >= 0x1f6eb && u <= 0x1f6ec) ||
	       (u >= 0x1f6f4 && u <= 0x1f6fc) ||
	       (u >= 0x1f7e0 && u <= 0x1f7eb) || u == 0x1f7f0 ||
	       (u >= 0x1f90c && u <= 0x1f93a) ||
	       (u >= 0x1f93c && u <= 0x1f945) ||
	       (u >= 0x1f947 && u <= 0x1f9ff) ||
	       (u >= 0x1fa70 && u <= 0x1fa7c) ||
	       (u >= 0x1fa80 && u <= 0x1fa8a) ||
	       (u >= 0x1fa8e && u <= 0x1fac6) || u == 0x1fac8 ||
	       (u >= 0x1facd && u <= 0x1fadc) ||
	       (u >= 0x1fadf && u <= 0x1faea) ||
	       (u >= 0x1faef && u <= 0x1faf8);
}

/*
 * A character of text that goes right to left (Hebrew, Arabic and their
 * neighbours), or near enough: bidi.h looks closer.
 */
static inline int
isrtl(Rune u)
{
	return u >= 0x590 && (u <= 0x8ff || BETWEEN(u, 0xfb1d, 0xfdff) ||
	       BETWEEN(u, 0xfe70, 0xfefc));
}

/*
 * A character that is an emoji when asked for (U+FE0F after it): text-style
 * by default, like ❤ or ☺. Then it is two cells wide and colour, as the
 * emoji presentation (and every app counting with Unicode's tables) has it.
 */
static inline int
isemojibase(Rune u)
{
	return u == 0xa9 || u == 0xae || u == 0x203c || u == 0x2049 ||
	       u == 0x2122 || u == 0x2139 || (u >= 0x2194 && u <= 0x21aa) ||
	       (u >= 0x231a && u <= 0x23ff) || u == 0x24c2 ||
	       (u >= 0x25aa && u <= 0x25fe) || (u >= 0x2600 && u <= 0x27bf) ||
	       u == 0x2934 || u == 0x2935 || (u >= 0x2b05 && u <= 0x2b55) ||
	       u == 0x3030 || u == 0x303d || u == 0x3297 || u == 0x3299 ||
	       (u >= 0x1f000 && u <= 0x1faff);
}
