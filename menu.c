/* See LICENSE for license details. */
/*
 * The menu of `mouse = right menu` (or of a key): what is in it, and the
 * pointer and the keys while it is open. All in pixels of the window. How it
 * comes on the screen is in x.c for X11 and in wl-port/menu.c for Wayland.
 * There is nothing of it while it is closed.
 */

#ifdef __ANDROID__

static void showmenu(const Arg *dummy) {}
static void menuhide(void) {}
static int menubutton(XEvent *e, int down) { return 0; }
static int menumotion(XEvent *e) { return 0; }

#else

enum { MENU_COPY, MENU_PASTE, MENU_ALL, MENU_SEARCH, MENU_SETTINGS, MENU_N };

static const char *const menulabel[MENU_N] = {
	"Copy", "Paste", "Select all", "Search", "Settings",
};

static struct {
	int open, hot;    /* hot: the item that is lit, -1 for none */
	int copy;         /* there is something to copy */
	int x, y, w, h;
	int ih, pad;      /* the height of an item; the room above the first,
	                   * and on both sides of the line before Search */
	uint eat;         /* the button that closed it, until it is let go */
	uint key;         /* ... the key (its number) */
} menu = { .hot = -1 };

/* What the X11 and the Wayland program have each: */
static void menumeasure(void); /* w, ih, pad */
static int menushow(void);     /* at x, y; 0 if it cannot be */
static void menupaint(void);
static void menugone(void);
static int menuwhere(int *x, int *y); /* the pointer, if it is over the window */

/* The top of item i; of the one after the last: the end. */
static int
menutop(int i)
{
	return menu.pad + i * menu.ih + (i >= MENU_SEARCH ? 2 * menu.pad : 0);
}

static int
menuenabled(int i)
{
	return i != MENU_COPY || menu.copy;
}

static void
menulight(int i)
{
	if (i != menu.hot) {
		menu.hot = i;
		menupaint();
	}
}

/* The item there that can be taken, -1 for none. */
static int
menuat(int x, int y)
{
	int i;

	if (BETWEEN(x, menu.x, menu.x + menu.w - 1)) {
		for (i = 0; i < MENU_N; i++)
			if (menuenabled(i) && BETWEEN(y - menu.y, menutop(i),
					menutop(i) + menu.ih - 1))
				return i;
	}
	return -1;
}

static void
menuhide(void)
{
	if (!menu.open)
		return;
	menu.open = 0;
	menu.hot = -1;
	menugone();
}

/* At the pointer, or in the middle if that is elsewhere; inside the window
 * where it has the room. */
static void
showmenu(const Arg *dummy)
{
	char *s;

	menuhide();
	if (buttons & 1) /* (something is being selected) */
		return;
	s = getsel();
	menu.copy = s && *s;
	free(s);
	menumeasure();
	menu.h = menutop(MENU_N) + menu.pad;
	if (!menuwhere(&menu.x, &menu.y)) {
		menu.x = (win.w - menu.w) / 2;
		menu.y = (win.h - menu.h) / 2;
	}
	if (menu.x + menu.w > win.w)
		menu.x = menu.x >= menu.w ? menu.x - menu.w : win.w - menu.w;
	if (menu.y + menu.h > win.h)
		menu.y = menu.y >= menu.h ? menu.y - menu.h : win.h - menu.h;
	menu.x = MAX(menu.x, 0);
	menu.y = MAX(menu.y, 0);
	menu.eat = 0;
	menu.open = 1;
	if (!menushow())
		menu.open = 0;
}

/* The settings file in an editor, in a window of its own. One that is not
 * there yet begins as the list of all settings, each behind a #. */
static void
menusettings(void)
{
	static const char script[] =
		"f=$1; [ -e \"$f\" ] || { mkdir -p \"${f%/*}\" && { cat \"$2\" > \"$f\" || : > \"$f\"; }; } 2>/dev/null\n"
		"for e in \"$VISUAL\" \"$EDITOR\" nano micro vim vi; do\n"
		"	[ -z \"$e\" ] || ! command -v ${e%% *} >/dev/null || exec $e \"$f\"\n"
		"done\n"
		"echo \"No editor was found (\\$EDITOR names one). The settings are in $f\"; read e\n";
	char path[PATH_MAX], all[PATH_MAX + 32] = "", *home = getenv("HOME");
	ssize_t n = readlink("/proc/self/exe", all, PATH_MAX - 1);
	int i;

	if (!userfile("UNDERTERM_CONFIG", "config", path, sizeof(path))) {
		if (!home)
			return;
		snprintf(path, sizeof(path), "%s/.config/underterm/config", home);
	}
	/* installed: .../bin/underterm and .../share/underterm/config */
	all[MAX(n, 0)] = '\0';
	for (i = 0; i < 2 && strrchr(all, '/'); i++)
		*strrchr(all, '/') = '\0';
	strcat(all, "/share/underterm/config");
	if (apart()) {
		execl("/proc/self/exe", argv0, "-e", "/bin/sh", "-c", script, "sh",
				path, all, (char *)NULL);
		_exit(127);
	}
}

static void
menurun(int i)
{
	char *s;

	menuhide();
	switch (i) {
	case MENU_COPY:
		if ((s = getsel())) {
			setsel(s, CurrentTime);
			clipcopy(NULL);
		}
		break;
	case MENU_PASTE:
		clippaste(NULL);
		break;
	case MENU_ALL:
		tselectall();
		setsel(getsel(), CurrentTime);
		copysel(0, 0);
		break;
	case MENU_SEARCH:
		if (!tfinding())
			tfind(1);
		break;
	case MENU_SETTINGS:
		menusettings();
		break;
	}
}

/* A button went down or up: 1 if that was for the menu. Beside it a press
 * only closes it; the wheel closes it and scrolls. */
static int
menubutton(XEvent *e, int down)
{
	uint btn = e->xbutton.button;
	int x = e->xbutton.x, y = e->xbutton.y, i;

	if (!menu.open) {
		if (btn != menu.eat)
			return 0;
		menu.eat = 0;
		return !down;
	}
	if (BETWEEN(btn, 4, 7)) {
		menuhide();
		return 0;
	}
	if (!down) {
		if (btn == menu.eat && (i = menuat(x, y)) >= 0) {
			menu.eat = 0;
			menurun(i);
		}
		return 1;
	}
	menu.eat = btn;
	if (!BETWEEN(x, menu.x, menu.x + menu.w - 1) ||
	    !BETWEEN(y, menu.y, menu.y + menu.h - 1))
		menuhide();
	else
		menulight(menuat(x, y));
	return 1;
}

static int
menumotion(XEvent *e)
{
	if (!menu.open)
		return 0;
	menulight(menuat(e->xbutton.x, e->xbutton.y));
	return 1;
}

/* A key while it is open, code its number: 1 if it was for the menu. Any
 * other closes it and does what it always does. The one that closed it does
 * nothing more while it is held: Enter would run what it has pasted. */
static int
menukey(KeySym k, uint code)
{
	int i = menu.hot, step = k == XK_Down ? 1 : k == XK_Up ? MENU_N - 1 : 0;

	if (!menu.open || BETWEEN(k, XK_Shift_L, XK_Hyper_R) ||
	    BETWEEN(k, XK_ISO_Lock, XK_ISO_Level5_Lock) || k == XK_Num_Lock)
		return 0;
	if (step) {
		if (i < 0)
			i = step == 1 ? MENU_N - 1 : 0;
		do
			i = (i + step) % MENU_N;
		while (!menuenabled(i));
		menulight(i);
		return 1;
	}
	if (k == XK_Return || k == XK_KP_Enter || (k == XK_space && i >= 0)) {
		menu.key = code;
		menurun(i); /* (none is lit: it is only closed) */
		return 1;
	}
	menuhide();
	if (k != XK_Escape)
		return 0;
	menu.key = code;
	return 1;
}

#endif
