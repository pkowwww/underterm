/* ---- the menu ---- */

/*
 * A layer over the window, made when it opens and gone when it closes (menu.c
 * has the rest). The pointer does not see it: the window gets all of it.
 */
#define MENUIH   28     /* the height of an item, in units of the compositor */
#define MENUPAD  5
#define MENUSIDE 16     /* the room left and right of the words */

static struct {
	struct wl_surface *s;
	struct wl_subsurface *sub;
	struct wp_viewport *port;
	XftFont *font;
	int lx, ly;     /* its place, in units of the compositor */
} wmenu;

static void ptrcursor(void);
static void wlayer(struct wl_surface **, struct wl_subsurface **, struct wp_viewport **);

/* A word at x, its feet at y; returns how long it is. */
static int
menuword(uint32_t *px, int w, int h, const char *t, int x, int y, uint32_t c)
{
	WGlyph *g;
	int x0 = x;

	for (; *t; t++, x += g->adv) {
		g = wglyph(wmenu.font, XftCharIndex(xw.dpy, wmenu.font, (uchar)*t));
		if (px)
			tbglyph(px, w, h, w, g, x, y, c);
	}
	return x - x0;
}

static void
menumeasure(void)
{
	double s = xw.scale / 120.0;
	int i;

	menu.ih = lround(MENUIH * s);
	menu.pad = lround(MENUPAD * s);
	menu.w = 0;
	if (!wmenu.font && !(wmenu.font = tbfont()))
		return;
	for (i = 0; i < MENU_N; i++)
		menu.w = MAX(menu.w, menuword(NULL, 0, 0, menulabel[i], 0, 0, 0));
	menu.w += 2 * lround(MENUSIDE * s) + lround(24 * s);
}

static int
menuwhere(int *x, int *y)
{
	*x = xw.px;
	*y = xw.py;
	return xw.inside && xw.pointer;
}

static void
menupaint(void)
{
	const Color *f = &dc.col[IS_SET(MODE_REVERSE) ? defaultbg : defaultfg];
	const Color *b = &dc.col[IS_SET(MODE_REVERSE) ? defaultfg : defaultbg];
	uint32_t fg = 0xff000000 | (f->color.red >> 8) << 16 |
	              (f->color.green >> 8) << 8 | f->color.blue >> 8;
	uint32_t bg = 0xff000000 | (b->color.red >> 8) << 16 |
	              (b->color.green >> 8) << 8 | b->color.blue >> 8;
	uint32_t back = wblend(fg, bg, 22), edge = wblend(fg, bg, 80), *px, c;
	double s = xw.scale / 120.0, r = 7 * s, line = MAX(lround(s), 1), d, dx, dy;
	int w = menu.w, h = menu.h, x, y, i, y0, a;
	struct wl_buffer *buf = tbbuffer(w, h, &px);

	if (!buf)
		return;
	for (i = 0; i < w * h; i++)
		px[i] = back;
	if (menu.hot >= 0) {
		y0 = menutop(menu.hot);
		for (y = y0; y < y0 + menu.ih; y++)
			for (x = 0; x < w; x++)
				px[y * w + x] = wblend(fg, bg, 55);
	}
	y0 = menutop(MENU_SEARCH) - menu.pad - line / 2;
	for (y = y0; y < y0 + line; y++)
		for (x = 0; x < w; x++)
			px[y * w + x] = wblend(fg, bg, 50);
	for (i = 0; i < MENU_N; i++)
		menuword(px, w, h, menulabel[i], lround(MENUSIDE * s),
				menutop(i) + lround((menu.ih + 9 * s) / 2),
				wblend(fg, back, menuenabled(i) ? 235 : 95));
	/* a thin edge and round corners */
	for (y = 0; y < h; y++) {
		for (x = 0; x < w; x++) {
			dx = MAX(r - MIN(x + 0.5, w - x - 0.5), 0);
			dy = MAX(r - MIN(y + 0.5, h - y - 0.5), 0);
			d = dx > 0 && dy > 0 ? r - hypot(dx, dy)
			                     : MIN(MIN(x, w - 1 - x), MIN(y, h - 1 - y)) + 0.5;
			if (d >= line + 0.5) {
				if (dx <= 0 && dy <= 0 && x < w / 2) /* (all to the other side) */
					x = MAX(x, w - (int)(r + line) - 2);
				continue;
			}
			c = d > line - 0.5 ? wblend(edge, px[y * w + x],
					(line + 0.5 - d) * 255) : edge;
			a = d >= 0.5 ? 255 : d <= -0.5 ? 0 : (d + 0.5) * 255;
			px[y * w + x] = (uint32_t)a << 24 | (wblend(c, 0, a) & 0xffffff);
		}
	}
	munmap(px, (size_t)w * h * 4);
	wl_buffer_add_listener(buf, &tbbuflistener, NULL);
	wl_surface_attach(wmenu.s, buf, 0, 0);
	wl_surface_damage_buffer(wmenu.s, 0, 0, w, h);
	wp_viewport_set_source(wmenu.port, 0, 0, wl_fixed_from_int(w), wl_fixed_from_int(h));
	wp_viewport_set_destination(wmenu.port, MAX(lround(w / s), 1), MAX(lround(h / s), 1));
	wl_surface_commit(wmenu.s);
}

static int
menushow(void)
{
	if (!wmenu.font)
		return 0;
	/* on a whole unit, so that it is not blurred */
	wmenu.lx = menu.x * 120 / xw.scale;
	wmenu.ly = menu.y * 120 / xw.scale;
	menu.x = wmenu.lx * xw.scale / 120;
	menu.y = wmenu.ly * xw.scale / 120;
	wlayer(&wmenu.s, &wmenu.sub, &wmenu.port);
	wl_subsurface_set_desync(wmenu.sub);
	wl_subsurface_set_position(wmenu.sub, wmenu.lx, wmenu.ly);
	menupaint();
	tb.layers = 1;
	wgeometry(); /* (it may be larger than the window) */
	wl_surface_commit(xw.surface); /* its place counts from here on */
	ptrcursor();
	return 1;
}

static void
menugone(void)
{
	wl_surface_attach(wmenu.s, NULL, 0, 0);
	wl_surface_commit(wmenu.s);
	wp_viewport_destroy(wmenu.port);
	wl_subsurface_destroy(wmenu.sub);
	wl_surface_destroy(wmenu.s);
	XftFontClose(xw.dpy, wmenu.font);
	memset(&wmenu, 0, sizeof(wmenu));
	ptrcursor();
}
