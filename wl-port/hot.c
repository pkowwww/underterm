
/* ---- the window goes on in another version of the program (hot.h) ---- */

/*
 * `underterm --update` asks the windows there are to go on as the program it
 * is itself: each writes what it knows to memory and starts that program in
 * its own process, so the shell in it stays its child and notices nothing.
 *
 * The connection to the compositor stays too, and with it the window. But
 * libwayland has no way to begin with one that is in use: the numbers of the
 * objects there are must be known to it. So before, what can be made again is
 * destroyed, and then it is found out which numbers are free (hotprobe). The
 * new program lets libwayland talk to a socket of its own first, makes an
 * object for every number up to there, tells it in the compositor's name
 * which of them are free (hotfeed), and then puts the real socket in place of
 * that one.
 */
#include <poll.h>
#include <signal.h>
#include <dirent.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>

static void wlrepeat(xkb_keycode_t);

#define HOTENV    "UNDERTERM_GOES_ON"
#define HOTPROBE  4096          /* objects made to find the free numbers */
#define SERVERIDS 0xff000000u   /* from here on the compositor numbers them */

/* what there still is of the window before, until this one has a picture */
typedef struct {
	uint32_t id;
	uint32_t kind;          /* of hotkinds */
} HotObj;

static const struct wl_interface *const hotkinds[] = {
	&wl_surface_interface, &wl_subsurface_interface,
	&wp_viewport_interface, &wl_buffer_interface, &xdg_wm_base_interface,
	&xdg_surface_interface, &xdg_toplevel_interface,
	&zxdg_toplevel_decoration_v1_interface, &wl_data_source_interface,
	&zwp_primary_selection_source_v1_interface,
};
enum { HOT_SURFACE, HOT_SUB, HOT_PORT, HOT_BUFFER, HOT_WMBASE, HOT_XSURFACE,
	HOT_TOPLEVEL, HOT_DECO, HOT_CLIP, HOT_PRI };

typedef struct {
	int fd;                 /* the connection */
	uint32_t top;           /* no number from here on was used */
	uint32_t server;        /* the highest the compositor gave */
	uint32_t wmbase, surface, xsurface, toplevel, deco, clipsrc, prisrc;
	uint32_t wmver;
	double fontsize, fontdefault;
	int ownshape;
} HotWin;
static const HotField hotwinf[] = {
	HF(HotWin, fd), HF(HotWin, top), HF(HotWin, server), HF(HotWin, wmbase),
	HF(HotWin, surface), HF(HotWin, xsurface), HF(HotWin, toplevel),
	HF(HotWin, deco), HF(HotWin, clipsrc), HF(HotWin, prisrc),
	HF(HotWin, wmver), HF(HotWin, fontsize), HF(HotWin, fontdefault),
	HF(HotWin, ownshape),
};
static const HotField hotxw[] = {
	HF(XWindow, scale), HF(XWindow, lw), HF(XWindow, lh),
	HF(XWindow, lwhole), HF(XWindow, given), HF(XWindow, covers),
	HF(XWindow, pw), HF(XWindow, ph), HF(XWindow, serial),
	HF(XWindow, cols), HF(XWindow, rows), HF(XWindow, ptrmotion),
};
static const HotField hotwinw[] = {
	HF(TermWindow, w), HF(TermWindow, h), HF(TermWindow, mode),
	HF(TermWindow, cursor),
};
typedef struct {
	int can, full, max, caps;
} HotBar;
static const HotField hotbar[] = {
	HF(HotBar, can), HF(HotBar, full), HF(HotBar, max), HF(HotBar, caps),
};
typedef struct {
	int i;
	Color c;
} HotColor;
static const HotField hotcolor[] = { HF(HotColor, i), HF(HotColor, c) };

static volatile sig_atomic_t hotasked; /* the process that asked */
static char **hotargv;
static int hoton;                      /* this window was another's */
static int hotfocus;                   /* ... and had the focus */
static HotWin hotwin;
static struct wl_proxy *hotold[64];
static int nhotold;

static void
hotsignal(int sig, siginfo_t *si, void *ctx)
{
	/* only from --update of the same user, one that reads what is written */
	if (si->si_code != SI_QUEUE || si->si_uid != getuid() ||
	    si->si_value.sival_int < HOTFORMAT)
		return;
	hotasked = si->si_pid;
	/* the main loop wakes up */
	timerfd_settime(xw.repfd, 0, &(struct itimerspec){ .it_value.tv_nsec = 1 },
			NULL);
}

static void
hotlisten(void)
{
	struct sigaction sa = { .sa_sigaction = hotsignal,
			.sa_flags = SA_SIGINFO | SA_RESTART };

	sigemptyset(&sa.sa_mask);
	sigaction(SIGUSR1, &sa, NULL);
}

/* All the compositor has to say is heard. */
static int
hotsettle(void)
{
	struct pollfd p = { wl_display_get_fd(xw.dpy), POLLIN, 0 };
	int n = 0;

	do {
		if (wl_display_roundtrip(xw.dpy) < 0)
			return 0;
	} while (poll(&p, 1, 1) > 0 && ++n < 100);
	return 1;
}

/*
 * Which numbers are free: a proxy made here only takes one, the compositor
 * hears nothing of it. The free ones come in any order, and after them those
 * never used, one by one. From the start of the last such row on all are
 * free; of those below it, the ones that came.
 */
static uint32_t
hotprobe(uchar **isfree)
{
	uint32_t *id = xmalloc(HOTPROBE * sizeof(*id)), top;
	struct wl_proxy *p;
	int i;

	for (i = 0; i < HOTPROBE; i++) {
		if (!(p = wl_proxy_create((struct wl_proxy *)xw.dpy,
				&wl_callback_interface)))
			die("out of memory\n");
		id[i] = wl_proxy_get_id(p);
	}
	for (i--; i > 0 && id[i-1] + 1 == id[i]; i--)
		;
	top = id[i];
	*isfree = xcalloc(top, 1);
	for (i = 0; i < HOTPROBE; i++) {
		if (id[i] < top)
			(*isfree)[id[i]] = 1;
	}
	free(id);
	return top;
}

static void
hotgive(HotObj *o, int *n, void *proxy, int kind)
{
	if (proxy && *n < (int)LEN(hotold))
		o[(*n)++] = (HotObj){ wl_proxy_get_id(proxy), kind };
}

#define HOTID(p) ((p) ? wl_proxy_get_id((struct wl_proxy *)(p)) : 0)

static void
hotwindow(uchar *isfree)
{
	HotObj old[LEN(hotold)];
	HotBar bar = { tb.can, tb.full, tb.max, tb.caps };
	HotColor c;
	Color own;
	WBuf *b;
	int i, n = 0;

	hotput("window", &hotwin, sizeof(hotwin), 1, hotwinf, LEN(hotwinf));
	hotput("free", isfree, 1, hotwin.top, NULL, 0);
	hotput("xw", &xw, sizeof(xw), 1, hotxw, LEN(hotxw));
	hotput("win", &win, sizeof(win), 1, hotwinw, LEN(hotwinw));
	hotput("bar", &bar, sizeof(bar), 1, hotbar, LEN(hotbar));
	hotput("title", tb.title, 1, tb.title ? strlen(tb.title) : 0, NULL, 0);
	hotput("primary", xsel.primary, 1,
			xsel.primary ? strlen(xsel.primary) : 0, NULL, 0);
	hotput("clipboard", xsel.clipboard, 1,
			xsel.clipboard ? strlen(xsel.clipboard) : 0, NULL, 0);
	hotput("wallpaper", wall.asked, 1,
			wall.asked ? strlen(wall.asked) : 0, NULL, 0);

	/* the layers over the window first, then what is shown in them */
	hotgive(old, &n, tb.barport, HOT_PORT);
	hotgive(old, &n, tb.barsub, HOT_SUB);
	hotgive(old, &n, tb.bar, HOT_SURFACE);
	hotgive(old, &n, tb.edgeport, HOT_PORT);
	hotgive(old, &n, tb.edgesub, HOT_SUB);
	hotgive(old, &n, tb.edge, HOT_SURFACE);
	hotgive(old, &n, tb.clear, HOT_BUFFER);
	hotgive(old, &n, xw.layport, HOT_PORT);
	hotgive(old, &n, xw.laysub, HOT_SUB);
	hotgive(old, &n, xw.laysurface, HOT_SURFACE);
	if (xw.topsurface) {
		hotgive(old, &n, xw.topport, HOT_PORT);
		hotgive(old, &n, xw.topsub, HOT_SUB);
		hotgive(old, &n, xw.topsurface, HOT_SURFACE);
	}
	hotgive(old, &n, wall.port, HOT_PORT);
	hotgive(old, &n, wall.sub, HOT_SUB);
	hotgive(old, &n, wall.s, HOT_SURFACE);
	if (xw.lay)
		hotgive(old, &n, xw.lay->buf, HOT_BUFFER);
	hotgive(old, &n, wall.buf, HOT_BUFFER);
	hotgive(old, &n, xw.dot, HOT_BUFFER);
	hotgive(old, &n, xw.gave, HOT_BUFFER);
	for (b = xw.bufs; b < xw.bufs + LEN(xw.bufs); b++) {
		if (!b->data)
			continue;
		hotgive(old, &n, b->buf, HOT_BUFFER);
		hotgive(old, &n, b->dma, HOT_BUFFER);
	}
	for (i = 0; i < (int)LEN(xw.mem); i++) {
		if (xw.mem[i].data && xw.mem[i].busy)
			hotgive(old, &n, xw.mem[i].buf, HOT_BUFFER);
	}
	hotput("old", old, sizeof(*old), n, NULL, 0);

	/* the colours a program set: those that are not the settings' */
	for (i = 0; i < (int)dc.collen; i++) {
		if (!xloadcolor(i, NULL, &own))
			continue;
		if (own.pixel != dc.col[i].pixel) {
			c = (HotColor){ i, dc.col[i] };
			hotput("color", &c, sizeof(c), 1, hotcolor, LEN(hotcolor));
		}
		XftColorFree(xw.dpy, xw.vis, xw.cmap, &own);
	}
}

/* What is asked for again in no time is let go: less to take along. */
static void
hotletgo(void)
{
#define GO(p, how) do { if (p) how(p); (p) = NULL; } while (0)
	wlrepeat(0);
	GO(xw.shapedev, wp_cursor_shape_device_v1_destroy);
	if (xw.keyboard && wl_keyboard_get_version(xw.keyboard) >= 3)
		GO(xw.keyboard, wl_keyboard_release);
	if (xw.pointer && wl_pointer_get_version(xw.pointer) >= 3)
		GO(xw.pointer, wl_pointer_release);
	GO(xw.ti, zwp_text_input_v3_destroy);
	GO(xw.seloffer, wl_data_offer_destroy);
	GO(xw.dndoffer, wl_data_offer_destroy);
	GO(xw.prioffer, zwp_primary_selection_offer_v1_destroy);
	if (xw.dd && wl_proxy_get_version((struct wl_proxy *)xw.dd) >= 2)
		GO(xw.dd, wl_data_device_release);
	GO(xw.psd, zwp_primary_selection_device_v1_destroy);
	if (xw.seat && wl_proxy_get_version((struct wl_proxy *)xw.seat) >= 5)
		GO(xw.seat, wl_seat_release);
	GO(xw.viewport, wp_viewport_destroy);
	GO(xw.fracscale, wp_fractional_scale_v1_destroy);
	GO(xw.blur, ext_background_effect_surface_v1_destroy);
	xw.blurred = 0;
	xw.blurcap = 0;
	GO(xw.cursorsurface, wl_surface_destroy);
	GO(xw.cursortheme, wl_cursor_theme_destroy);
	GO(xw.fracmgr, wp_fractional_scale_manager_v1_destroy);
	GO(xw.blurmgr, ext_background_effect_manager_v1_destroy);
	GO(xw.psm, zwp_primary_selection_device_manager_v1_destroy);
	GO(xw.shapemgr, wp_cursor_shape_manager_v1_destroy);
	GO(xw.timgr, zwp_text_input_manager_v3_destroy);
	GO(xw.decomgr, zxdg_decoration_manager_v1_destroy);
	GO(xw.dmabuf, zwp_linux_dmabuf_v1_destroy);
	GO(xw.viewporter, wp_viewporter_destroy);
	GO(xw.subcompositor, wl_subcompositor_destroy);
#undef GO
}

/* This process goes on as the program of the one that asked. */
static void
hotgo(void)
{
	char path[4096], link[64], env[32];
	uchar *isfree;
	ssize_t n;
	int fd;

	snprintf(link, sizeof(link), "/proc/%d/exe", (int)hotasked);
	hotasked = 0;
	if ((n = readlink(link, path, sizeof(path) - 1)) <= 0)
		return;
	path[n] = '\0';
	if (access(path, X_OK) < 0 ||
	    (fd = memfd_create("underterm-state", MFD_CLOEXEC)) < 0)
		return;
	menuhide();
	if (!hotwrite(fd)) {
		close(fd);
		return;
	}

	/* (from here on there is no way back) */
	ttyhold();
	hotletgo();
	if (!hotsettle())
		die("the connection to the compositor was lost\n");
	/* nothing stays open there but what is said to */
	syscall(SYS_close_range, 3u, ~0u, 4u /* CLOSE_RANGE_CLOEXEC */);
	hotwin.fd = wl_display_get_fd(xw.dpy);
	hotwin.wmbase = HOTID(xw.wmbase);
	hotwin.wmver = wl_proxy_get_version((struct wl_proxy *)xw.wmbase);
	hotwin.surface = HOTID(xw.surface);
	hotwin.xsurface = HOTID(xw.xsurface);
	hotwin.toplevel = HOTID(xw.toplevel);
	hotwin.deco = HOTID(xw.deco);
	hotwin.clipsrc = HOTID(xw.clipsrc);
	hotwin.prisrc = HOTID(xw.prisrc);
	hotwin.fontsize = usedfontsize;
	hotwin.fontdefault = defaultfontsize;
	hotwin.ownshape = ownshape;
	hotwin.top = hotprobe(&isfree);
	hotwindow(isfree);
	tsave();
	gr_save();
	if (!hotwritten())
		die("no memory for the update\n");
	hotkeep(hotwin.fd);
	hotkeep(fd);
	snprintf(env, sizeof(env), "%d", fd);
	setenv(HOTENV, env, 1);
	execv(path, hotargv);
	/* that one did not start: this program does */
	execv("/proc/self/exe", hotargv);
	die("the update did not start: %s\n", strerror(errno));
}

/* A message as the compositor sends them, for libwayland to find. */
static void
hotfeed(int fd, uint32_t object, uint32_t event, uint32_t arg)
{
	uint32_t m[3] = { object, 12 << 16 | event, arg };

	if (write(fd, m, sizeof(m)) != sizeof(m))
		die("update: %s\n", strerror(errno));
}

static void
hotdispatch(void)
{
	struct pollfd p = { wl_display_get_fd(xw.dpy), POLLIN, 0 };

	wl_display_flush(xw.dpy);
	while (poll(&p, 1, 0) > 0) {
		if (wl_display_dispatch(xw.dpy) < 0)
			die("update: the numbers of the objects are not right\n");
	}
	wl_display_flush(xw.dpy);
}

/* What libwayland writes before the real connection is there goes nowhere. */
static void
hotdrain(int fd)
{
	char buf[4096];

	while (recv(fd, buf, sizeof(buf), MSG_DONTWAIT) > 0)
		;
}

static void
hotoffered(void *data, struct wl_data_device *d, struct wl_data_offer *o)
{
	wl_data_offer_destroy(o);
}

static const struct wl_data_device_listener hotddlistener = {
	.data_offer = hotoffered,
};

/* The connection of the program before, and what is taken over of it. */
static void
hotconnect(void)
{
	struct wl_proxy **p;
	struct wl_registry *reg;
	const struct wl_interface *f;
	HotObj old[LEN(hotold)];
	uchar *isfree;
	uint32_t i, k, ver;
	int sv[2], nold;

	if (!hotget("window", &hotwin, sizeof(hotwin), 1, hotwinf, LEN(hotwinf)))
		die("update: no window\n");
	isfree = xcalloc(hotwin.top + 1, 1);
	hotget("free", isfree, 1, hotwin.top, NULL, 0);
	nold = hotget("old", old, sizeof(*old), LEN(old), NULL, 0);
	if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) < 0 ||
	    !(xw.dpy = wl_display_connect_to_fd(sv[0])))
		die("update: %s\n", strerror(errno));

	/* every number below top; the first is always the registry, and by
	 * its binding the others get the version they have */
	p = xcalloc(hotwin.top + 1, sizeof(*p));
	reg = wl_display_get_registry(xw.dpy);
	p[2] = (struct wl_proxy *)reg;
	for (i = 3; i <= hotwin.top; i++) {
		f = &wl_callback_interface;
		ver = 1;
		if (i == hotwin.wmbase || i == hotwin.xsurface || i == hotwin.toplevel) {
			f = i == hotwin.wmbase ? &xdg_wm_base_interface :
				i == hotwin.xsurface ? &xdg_surface_interface :
				&xdg_toplevel_interface;
			ver = hotwin.wmver;
		} else if (i == hotwin.surface) {
			f = &wl_surface_interface;
			ver = 4;
		} else if (i == hotwin.deco) {
			f = &zxdg_toplevel_decoration_v1_interface;
		} else if (i == hotwin.clipsrc) {
			f = &wl_data_source_interface;
			ver = 3;
		} else if (i == hotwin.prisrc) {
			f = &zwp_primary_selection_source_v1_interface;
		} else if (i == hotwin.top) {
			f = &wl_data_device_interface; /* (see below) */
			ver = 3;
		}
		for (k = 0; (int)k < nold; k++) {
			if (old[k].id == i && old[k].kind < LEN(hotkinds)) {
				f = hotkinds[old[k].kind];
				ver = f == &wl_surface_interface ? 4 : 1;
			}
		}
		p[i] = wl_registry_bind(reg, 1, f, ver);
		if (!p[i] || wl_proxy_get_id(p[i]) != i)
			die("update: object %u is another\n", i);
		if (i % 32 == 0) {
			wl_display_flush(xw.dpy);
			hotdrain(sv[1]);
		}
	}
	/* the numbers the compositor gave: its next may be any up to the
	 * highest there was, and one more */
	wl_data_device_add_listener((struct wl_data_device *)p[hotwin.top],
			&hotddlistener, NULL);
	for (i = SERVERIDS; i <= MAX(hotwin.server, SERVERIDS) + 64; i++) {
		hotfeed(sv[1], hotwin.top, 0, i);
		if (i % 32 == 0) {
			hotdispatch();
			hotdrain(sv[1]);
		}
	}
	hotdispatch();

	for (k = 0; (int)k < nold; k++) {
		if (old[k].id > 2 && old[k].id < hotwin.top)
			hotold[nhotold++] = p[old[k].id];
	}
#define TAKE(what, n) ((n) > 2 && (n) < hotwin.top ? (void *)p[n] : NULL)
	xw.wmbase = TAKE(wmbase, hotwin.wmbase);
	xw.surface = TAKE(surface, hotwin.surface);
	xw.xsurface = TAKE(xsurface, hotwin.xsurface);
	xw.toplevel = TAKE(toplevel, hotwin.toplevel);
	xw.deco = TAKE(deco, hotwin.deco);
	xw.clipsrc = TAKE(clipsrc, hotwin.clipsrc);
	xw.prisrc = TAKE(prisrc, hotwin.prisrc);
#undef TAKE
	if (!xw.wmbase || !xw.surface || !xw.xsurface || !xw.toplevel)
		die("update: no window\n");
	/* the others: free, or still something to the compositor that nobody
	 * will ask for (their number stays taken) */
	for (i = 3; i <= hotwin.top; i++) {
		if (i == hotwin.wmbase || i == hotwin.surface ||
		    i == hotwin.xsurface || i == hotwin.toplevel ||
		    i == hotwin.deco || i == hotwin.clipsrc || i == hotwin.prisrc)
			continue;
		for (k = 0; (int)k < nhotold && hotold[k] != p[i]; k++)
			;
		if ((int)k < nhotold)
			continue;
		wl_proxy_destroy(p[i]);
		if (i == hotwin.top || isfree[i]) {
			hotfeed(sv[1], 1, 1, i);
			if (i % 32 == 0)
				hotdispatch();
		}
	}
	hotdispatch();
	free(p);
	free(isfree);

	/* and now the compositor itself */
	i = wl_display_get_fd(xw.dpy);
	if (dup2(hotwin.fd, i) < 0)
		die("update: %s\n", strerror(errno));
	fcntl(i, F_SETFD, FD_CLOEXEC);
	close(hotwin.fd);
	close(sv[1]);
}

/* The first picture of ours goes out with the next commit: what the program
 * before showed over it goes. (The first request of each kind is destroy.) */
static void
hotfirst(void)
{
	int i;

	for (i = 0; i < nhotold; i++)
		wl_proxy_marshal_flags(hotold[i], 0, NULL, 1, WL_MARSHAL_FLAG_DESTROY);
	nhotold = 0;
}

static char *
hotstring(const char *name)
{
	HotPiece h;
	char *s;

	if (!hotfind(name, &h) || !h.n)
		return NULL;
	s = xcalloc(1, h.n + 1);
	hotcopy(&h, 0, s, 1, h.n, NULL, 0);
	return s;
}

/* The window as the program before knew it. */
static void
hotload(void)
{
	HotBar bar;

	hotget("xw", &xw, sizeof(xw), 1, hotxw, LEN(hotxw));
	hotget("win", &win, sizeof(win), 1, hotwinw, LEN(hotwinw));
	hotfocus = win.mode & MODE_FOCUSED;
	win.mode &= ~(MODE_FOCUSED | MODE_BLINK);
	if (hotget("bar", &bar, sizeof(bar), 1, hotbar, LEN(hotbar))) {
		tb.can = bar.can;
		tb.full = bar.full;
		tb.max = bar.max;
		tb.caps = bar.caps;
	}
	tb.title = hotstring("title");
	xsel.primary = hotstring("primary");
	xsel.clipboard = hotstring("clipboard");
	wall.asked = hotstring("wallpaper");
	ownshape = hotwin.ownshape;
	xw.configured = 1;
}

static void
hotcolors(void)
{
	HotColor c = { -1 };
	int last = -1;

	while (hotget("color", &c, sizeof(c), 1, hotcolor, LEN(hotcolor)) &&
	       c.i > last && c.i < (int)dc.collen) {
		dc.col[c.i] = c.c;
		last = c.i;
	}
}

/* At the start: whether this program goes on for another. */
static int
hotstart(void)
{
	char *s = getenv(HOTENV);
	int fd;

	if (!s)
		return 0;
	fd = atoi(s);
	unsetenv(HOTENV);
	hoton = fd > 2 && hotread(fd);
	tb.layers = hoton; /* (there may have been some) */
	if (fd > 2)
		close(fd);
	return hoton;
}

/* ---- underterm --update ---- */

/* Whether process pid has a handler for the signal: one that has none would
 * end by it, as versions before 1.5.0 do. */
static int
hotable(int pid)
{
	char path[64], line[256];
	unsigned long long caught = 0;
	FILE *f;

	snprintf(path, sizeof(path), "/proc/%d/status", pid);
	if (!(f = fopen(path, "r")))
		return 0;
	while (fgets(line, sizeof(line), f)) {
		if (sscanf(line, "SigCgt: %llx", &caught) == 1)
			break;
	}
	fclose(f);
	return caught >> (SIGUSR1 - 1) & 1;
}

static int
hotsame(int pid, const struct stat *me)
{
	char path[64];
	struct stat st;

	snprintf(path, sizeof(path), "/proc/%d/exe", pid);
	return stat(path, &st) == 0 && st.st_dev == me->st_dev &&
		st.st_ino == me->st_ino;
}

static int
hotupdate(void)
{
	char path[64], exe[4096], *name;
	struct dirent *e;
	struct stat me, st;
	DIR *d;
	int pid, *asked = NULL, n = 0, i, left, tries, old = 0, same = 0, bad = 0;
	ssize_t len;

	if (stat("/proc/self/exe", &me) < 0 || !(d = opendir("/proc")))
		die("no /proc\n");
	while ((e = readdir(d))) {
		if ((pid = atoi(e->d_name)) <= 0 || pid == getpid())
			continue;
		snprintf(path, sizeof(path), "/proc/%d", pid);
		if (stat(path, &st) < 0 || st.st_uid != getuid())
			continue;
		snprintf(path, sizeof(path), "/proc/%d/exe", pid);
		if ((len = readlink(path, exe, sizeof(exe) - 1)) <= 0)
			continue;
		exe[len] = '\0';
		if ((name = strstr(exe, " (deleted)")))
			*name = '\0';
		name = strrchr(exe, '/');
		if (hotsame(pid, &me)) {
			same++;
			continue;
		}
		if (!name || strncmp(name + 1, "underterm", 9) ||
		    !strncmp(name + 1, "underterm-x11", 13))
			continue;
		if (!hotable(pid)) {
			old++;
			continue;
		}
		asked = xrealloc(asked, (n + 1) * sizeof(*asked));
		if (sigqueue(pid, SIGUSR1, (union sigval){ .sival_int = HOTFORMAT }) == 0)
			asked[n++] = pid;
	}
	closedir(d);

	/* they start this very file, found by this process: it waits */
	for (tries = 0, left = n; left && tries < 500; tries++) {
		nanosleep(&(struct timespec){ 0, 10000000 }, NULL);
		for (i = left = 0; i < n; i++)
			left += kill(asked[i], 0) == 0 && !hotsame(asked[i], &me);
	}
	/* (one that cannot go on ends at once) */
	if (n)
		nanosleep(&(struct timespec){ 0, 200000000 }, NULL);
	for (i = 0; i < n; i++)
		bad += !hotsame(asked[i], &me);
	if (n > bad)
		printf("%d window%s now run%s underterm " VERSION "\n", n - bad,
				n - bad == 1 ? "" : "s", n - bad == 1 ? "s" : "");
	else if (!same && !old && !bad)
		printf("no window to update\n");
	if (same)
		printf("%d already ran underterm " VERSION "\n", same);
	if (old)
		printf("%d cannot be updated while open: from before 1.5.0, close and open %s\n",
				old, old == 1 ? "it" : "them");
	if (bad)
		printf("%d did not answer\n", bad);
	return bad != 0;
}
