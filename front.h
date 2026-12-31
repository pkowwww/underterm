/* See LICENSE for license details. */
/* what the builds share: types, config.h and the state of the window */
char *argv0;
#include "arg.h"
#include "term.h"
#include "win.h"
#include "graphics.h"
#include "hot.h"

/* types used in config.h */
typedef struct {
	uint mod;
	KeySym keysym;
	void (*func)(const Arg *);
	const Arg arg;
} Shortcut;

typedef struct {
	uint mod;
	uint button;
	void (*func)(const Arg *);
	const Arg arg;
	uint  release;
} MouseShortcut;

typedef struct {
	KeySym k;
	uint mask;
	char *s;
	/* three-valued logic variables: 0 indifferent, 1 on, -1 off */
	signed char appkey;    /* application keypad */
	signed char appcursor; /* application cursor */
} Key;

/* X modifiers */
#define XK_ANY_MOD    UINT_MAX
#define XK_NO_MOD     0
#define XK_SWITCH_MOD (1<<13|1<<14)

/* function definitions used in config.h */
static void clipcopy(const Arg *);
static void copyorint(const Arg *);
static void clippaste(const Arg *);
static void numlock(const Arg *);
static void selpaste(const Arg *);
static void zoom(const Arg *);
static void zoomabs(const Arg *);
static void zoomreset(const Arg *);
static void ttysend(const Arg *);
static void scrollend(const Arg *);
static void clearhist(const Arg *);
static void wheelup(const Arg *);
static void promptjump(const Arg *);
void search(const Arg *);
static void showmenu(const Arg *);
static void wheeldown(const Arg *);
static void pageup(const Arg *);
static void pagedown(const Arg *);
static void previewimage(const Arg *);
static void showimageinfo(const Arg *);
static void togglegrdebug(const Arg *);
static void dumpgrstate(const Arg *);
static void unloadimages(const Arg *);
static void toggleimages(const Arg *);

/* config.h for applying patches and the configuration. */
#ifdef __ANDROID__
#include "config.def.h"
#else
#include "config.h"
#endif

/* XEMBED messages */
#define XEMBED_FOCUS_IN  4
#define XEMBED_FOCUS_OUT 5

/* macros */
#define IS_SET(flag)		((win.mode & (flag)) != 0)
#define TRUERED(x)		(((x) & 0xff0000) >> 8)
#define TRUEGREEN(x)		(((x) & 0xff00))
#define TRUEBLUE(x)		(((x) & 0xff) << 8)

typedef XftDraw *Draw;
typedef XftColor Color;
typedef XftGlyphFontSpec GlyphFontSpec;

/* Purely graphic info */
typedef struct {
	int tw, th; /* tty width and height */
	int w, h; /* window width and height */
	int hborderpx, vborderpx;
	int ex, ey; /* pixels shared out among the columns, the rows (stretch) */
	int nx, ny; /* ... that many of them */
	int ch; /* char height */
	int cw; /* char width  */
	int mode; /* window state/mode flags */
	int cursor; /* cursor style */
} TermWindow;

#if defined(__ANDROID__)
#include "android/xwindow.h"
#elif defined(WAYLAND)
#include "wl-port/xwindow.h"
#else
#include "x11window.h"
#endif

typedef struct {
	Atom xtarget;
	char *primary, *clipboard;
} XSelection;

/* Font structure */
#define Font Font_
typedef struct {
	int height;
	int width;
	int ascent;
	int descent;
	int badslant;
	int badweight;
	short lbearing;
	short rbearing;
	XftFont *match;
	FcFontSet *set;
	FcPattern *asked;   /* what it was asked for by */
	FcPattern *pattern; /* the same with what the configuration adds */
} Font;

/* Drawing Context */
typedef struct {
	Color *col;
	size_t collen;
	Font font, bfont, ifont, ibfont;
#ifndef WAYLAND
	GC gc;
#endif
} DC;

static inline ushort sixd_to_16bit(int);
static int xmakeglyphfontspecs(XftGlyphFontSpec *, const Glyph *, int, int, int);
static void hbunloadfonts(void);
static void xcopied(const char *);
#ifdef WAYLAND
static void wldrawpreedit(void);
#endif
static int kittykey(KeySym, KeySym, KeySym, uint, const char *, int, int);
static int xlinkclick(int, int);
static int xlinkhover(int, int, int);
static int toasttick(const struct timespec *, double *);
static void carettick(double *);
static int hotscreen; /* the terminal is as the program before left it */
static int ownshape; /* the shape is the program's, not that of the settings */
static int barkey(KeySym, uint);
static void menuhide(void);
static int menubutton(XEvent *, int);
static int menumotion(XEvent *);
static void dragscrolltick(double *);
static void xdrawglyphfontspecs(const XftGlyphFontSpec *, Glyph, int, int, int);
static void xdrawglyph(Glyph, int, int);
static void xdrawimages(Glyph, Line, int x1, int y1, int x2);
static void xselected(Glyph *);
/*
 * Braille drawn by st itself, not from a font: on in the Wayland build, off
 * under X (where the look is left as it was) unless asked for.
 */
#ifndef NATIVE_BRAILLE
#ifdef WAYLAND
#define NATIVE_BRAILLE 1
#else
#define NATIVE_BRAILLE 0
#endif
#endif

/* bold text in one of the eight basic colours takes the bright one
 * (as st has always done; the Wayland build can turn it off in its file) */
static int boldbright = 1;
/* the room around a full-screen program has the colour of its cells there */
static int padextend = 1;
static int stretch = 0;
/* dim text is half way to its background, not at half its brightness
 * (which turns a colour dark and saturated); set in the Wayland build's file */
static int faintblend = 0;
/* the side of a Braille dot, as a part of the room it has */
static float brailledot = 0.45f;
/* lines and blocks drawn by us, so that they meet, not from the font */
static int ownboxes = 1;
/* "->", "==" and the like as the font joins them (HarfBuzz) */
static int ligatures = 1;
/* right-to-left text shaped and shown in reading order (bidi.h) */
static int bidi = 1;
/* how much fuller the strokes of the text are: 1 as the font has them, kitty
 * looks like 1.5 (Wayland only) */
static float textgamma = 1;
/* a short notice in the corner when text was copied */
static int copynotice = 1;
static int copyonselect = 1; /* what is selected is in the clipboard at once */
#ifdef __ANDROID__
static int scrollbar = 0; /* (a finger moves the text itself) */
#else
static int scrollbar = 1;
#endif
/* one of our own where the desktop gives none (GNOME; Wayland only) */
static int titlebar = 1;
/* how much of the background is not seen through, 0 to 1, and whether what is
 * behind it is blurred (that on Wayland only) */
static float bgopacity = 1;
static int bgblur = 0;
/* a picture (PNG) behind all of the text, as large as the window, and how much
 * of it the background covers, 0 to 1 (Wayland only) */
static char *bgimage = "none";
static float bgtint = 0.8;
/* programs may put another picture there (OSC 1337): whatever is shown could,
 * also from another machine */
static int bgchange = 0;
/* the cursor blinks, half of it so many ms long, until it has not moved for so
 * many seconds (0: always) */
static int cursorblink = 0;
static uint cursorblinktime = 500;
static uint cursorblinkstop = 15;
/* a trail behind a cursor that jumps after it stood for so many ms (0: none),
 * from so many cells on; the ends of it take so many seconds to come */
static uint cursortrail = 0;
static float trailfast = 0.1f, trailslow = 0.4f;
static uint traildist = 2;
/* what opens a link that is Ctrl+clicked (the address is its argument) */
static char *linkopen = "xdg-open";
/* while the window is being resized the text stays as it is, and is fitted to
 * the window once that had the same size for so many ms (0: at every step) */
static uint resizedelay = 100;
static struct {
	int on;             /* the text is of another size than the window */
	struct timespec at; /* since then the window has its size */
} held;
/* rows a notch of the wheel moves the view by; 0: as config.h has it */
static int wheellines = 0;

/* 0: draw cells whole, 1: only their background, 2: only their text */
static int drawpass = 0;
static void xdrawoneimagecell(Glyph, int x, int y);
static void xclear(int, int, int, int);
#ifndef WAYLAND
#ifdef __ANDROID__
#define XftDrawBackground XftDrawRect
#else
static void XftDrawBackground(XftDraw *, const XftColor *, int, int, unsigned int,
		unsigned int);
#endif
#define FIT_ONE 0
#define FIT_TWO 0
#endif
static void xinit(int, int);
static void cresize(int, int);
static void xresize(int, int);
static void xhints(void);
static int xloadcolor(int, const char *, Color *);
static int xloadfont(Font *, FcPattern *);
static void xloadfonts(const char *, double);
static int xfontopens(const char *);
static Font *xstyledfont(int);
static void xunloadfont(Font *);
static void xunloadfonts(void);
static void xsetenv(void);
static void xseturgency(int);
static int evcol(XEvent *);
static int evrow(XEvent *);

static uint buttonmask(uint);
static int mouseaction(XEvent *, uint);
static void brelease(XEvent *);
static void bpress(XEvent *);
static void bmotion(XEvent *);
static void xnotice(const char *, int);
static void xunnotice(const char *);
static void setsel(char *, Time);
static void mousesel(XEvent *, int);
static void mousereport(XEvent *);
static char *kmap(KeySym, uint);
static int match(uint, uint);

static void run(void);
static void usage(void);


/* Globals */
static DC dc;
static XWindow xw;
static XSelection xsel;
static TermWindow win;
static unsigned int mouse_col = 0, mouse_row = 0;

/* Font Ring Cache */
enum {
	FRC_NORMAL,
	FRC_ITALIC,
	FRC_BOLD,
	FRC_ITALICBOLD,
	FRC_COLOR = 4 /* an emoji, looked up in a colour font */
};

typedef struct {
	XftFont *font;
	int flags;
	Rune unicodep;
} Fontcache;

/* Fontcache is an array now. A new font will be appended to the array. */
static Fontcache *frc = NULL;
static int frclen = 0;
static int frccap = 0;
static char *usedfont = NULL;
static double usedfontsize = 0;
static double defaultfontsize = 0;

static char *opt_class = NULL;
static char **opt_cmd  = NULL;
static char *opt_embed = NULL;
static char *opt_font  = NULL;
static char *opt_geom  = NULL;
static char *opt_io    = NULL;
static char *opt_line  = NULL;
static char *opt_name  = NULL;
static char *opt_title = NULL;

static uint buttons; /* bit field of pressed buttons */
