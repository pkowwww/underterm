/* See LICENSE for license details. */
#include <ctype.h>
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <limits.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>
#include <libgen.h>
#include <sys/inotify.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <strings.h>
#include <wchar.h>
#include <wctype.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <X11/Xft/Xft.h>
#include <hb.h>
#include <hb-ft.h>
#include <X11/XKBlib.h>

#include "front.h"

static int xgeommasktogravity(int);
static int ximopen(Display *);
static void ximinstantiate(Display *, XPointer, XPointer);
static void ximdestroy(XIM, XPointer, XPointer);
static int xicdestroy(XIC, XPointer, XPointer);
static void expose(XEvent *);
static void visibility(XEvent *);
static void unmap(XEvent *);
static void kpress(XEvent *);
static void krelease(XEvent *);
static void cmessage(XEvent *);
static void resize(XEvent *);
static void focus(XEvent *);
static void propnotify(XEvent *);
static void selnotify(XEvent *);
static void selclear_(XEvent *);
static void selrequest(XEvent *);
static void xdndmessage(XClientMessageEvent *);
static void xdndreceive(Atom);
static void xuserfiles(void);
static void xwinback(void);

static void (*handler[LASTEvent])(XEvent *) = {
	[KeyPress] = kpress,
	[KeyRelease] = krelease,
	[ClientMessage] = cmessage,
	[ConfigureNotify] = resize,
	[VisibilityNotify] = visibility,
	[UnmapNotify] = unmap,
	[Expose] = expose,
	[FocusIn] = focus,
	[FocusOut] = focus,
	[MotionNotify] = bmotion,
	[ButtonPress] = bpress,
	[ButtonRelease] = brelease,
/*
 * Uncomment if you want the selection to disappear when you select something
 * different in another window.
 */
/*	[SelectionClear] = selclear_, */
	[SelectionNotify] = selnotify,
/*
 * PropertyNotify is only turned on when there is some INCR transfer happening
 * for the selection retrieval.
 */
	[PropertyNotify] = propnotify,
	[SelectionRequest] = selrequest,
};

#include "front.c"
#include "menu.c"
#include "upgrade.h"

void
clipcopy(const Arg *dummy)
{
	Atom clipboard;

	free(xsel.clipboard);
	xsel.clipboard = NULL;

	if (xsel.primary != NULL) {
		xsel.clipboard = xstrdup(xsel.primary);
		clipboard = XInternAtom(xw.dpy, "CLIPBOARD", 0);
		XSetSelectionOwner(xw.dpy, clipboard, xw.win, CurrentTime);
		xcopied(xsel.clipboard);
	}
}

void
clippaste(const Arg *dummy)
{
	Atom clipboard;

	clipboard = XInternAtom(xw.dpy, "CLIPBOARD", 0);
	/* what it holds comes first: it may be a picture (see selnotify) */
	XConvertSelection(xw.dpy, clipboard, XInternAtom(xw.dpy, "TARGETS", 0),
			clipboard, xw.win, CurrentTime);
}

void
selpaste(const Arg *dummy)
{
	XConvertSelection(xw.dpy, XA_PRIMARY, xsel.xtarget, XA_PRIMARY,
			xw.win, CurrentTime);
}

void
propnotify(XEvent *e)
{
	XPropertyEvent *xpev;
	Atom clipboard = XInternAtom(xw.dpy, "CLIPBOARD", 0);

	xpev = &e->xproperty;
	if (xpev->state == PropertyNewValue &&
			(xpev->atom == XA_PRIMARY ||
			 xpev->atom == clipboard)) {
		selnotify(e);
	}
}

static void
xdndsend(Atom type, long l1, long l2, long l4)
{
	XEvent ev = { .xclient = {
		.type = ClientMessage, .display = xw.dpy, .window = xw.xdndsrc,
		.message_type = type, .format = 32,
		.data.l = { xw.win, l1, l2, 0, l4 },
	} };

	XSendEvent(xw.dpy, xw.xdndsrc, False, NoEventMask, &ev);
	XFlush(xw.dpy);
}

/* The best of the offered types: files, then text. */
static void
xdndpick(Atom t)
{
	if (t == xw.xdnduris)
		xw.xdndtype = t;
	else if (xw.xdndtype != xw.xdnduris &&
	         (t == xsel.xtarget || t == xw.xdndtext ||
	          (t == XA_STRING && xw.xdndtype == None)))
		xw.xdndtype = t;
}

void
xdndmessage(XClientMessageEvent *m)
{
	Atom type, *list;
	int format;
	ulong n, rem, i;

	if (m->message_type == xw.xdndenter) {
		xw.xdndsrc = m->data.l[0];
		xw.xdndver = (ulong)m->data.l[1] >> 24;
		xw.xdndtype = None;
		if (m->data.l[1] & 1) {
			if (XGetWindowProperty(xw.dpy, xw.xdndsrc, xw.xdndtypelist,
			                       0, 64, False, XA_ATOM, &type, &format,
			                       &n, &rem, (uchar **)&list) == Success) {
				if (type == XA_ATOM && format == 32)
					for (i = 0; i < n; i++)
						xdndpick(list[i]);
				XFree(list);
			}
		} else {
			for (i = 2; i < 5; i++)
				xdndpick(m->data.l[i]);
		}
	} else if (m->message_type == xw.xdndposition) {
		if (m->data.l[0] != xw.xdndsrc)
			return;
		xdndsend(xw.xdndstatus, xw.xdndtype != None, 0,
		         xw.xdndtype != None ? xw.xdndcopy : None);
	} else if (m->message_type == xw.xdndleave) {
		xw.xdndsrc = None;
		xw.xdndtype = None;
	} else if (m->message_type == xw.xdnddrop) {
		if (m->data.l[0] != xw.xdndsrc)
			return;
		if (xw.xdndtype == None) {
			xdndsend(xw.xdndfinished, 0, None, 0);
			return;
		}
		XConvertSelection(xw.dpy, xw.xdndselection, xw.xdndtype,
		                  xw.xdndselection, xw.win,
		                  xw.xdndver >= 1 ? m->data.l[2] : CurrentTime);
	}
}

void
xdndreceive(Atom property)
{
	Atom type;
	int format;
	ulong n, rem;
	uchar *data;

	if (property != None &&
	    XGetWindowProperty(xw.dpy, xw.win, property, 0, 0x1000000, True,
	                       AnyPropertyType, &type, &format, &n, &rem,
	                       &data) == Success) {
		dropped((char *)data, n * format / 8, type == xw.xdnduris);
		XFree(data);
	}
	if (xw.xdndver >= 2)
		xdndsend(xw.xdndfinished, property != None, property != None ?
		         xw.xdndcopy : None, 0);
	else
		xdndsend(xw.xdndfinished, 0, 0, 0);
	xw.xdndsrc = None;
	xw.xdndtype = None;
}

void
selnotify(XEvent *e)
{
	ulong nitems, ofs, rem;
	int format;
	uchar *data;
	Atom type, incratom, property = None;
	static int incr; /* a paste in parts: 1 none came yet, 2 some did */

	incratom = XInternAtom(xw.dpy, "INCR", 0);

	ofs = 0;
	if (e->type == SelectionNotify &&
	    e->xselection.selection == xw.xdndselection) {
		xdndreceive(e->xselection.property);
		return;
	}
	if (e->type == SelectionNotify && e->xselection.target ==
	    XInternAtom(xw.dpy, "TARGETS", 0)) {
		int picture = 0, text = 0;
		ulong i;
		char *name;

		data = NULL;
		if (e->xselection.property != None &&
		    !XGetWindowProperty(xw.dpy, xw.win, e->xselection.property,
					0, 1024, True, XA_ATOM, &type, &format,
					&nitems, &rem, &data) &&
		    type == XA_ATOM && format == 32) {
			for (i = 0; i < nitems; i++) {
				Atom a = ((Atom *)data)[i];

				if (a == xsel.xtarget || a == XA_STRING)
					text = 1;
				else if ((name = XGetAtomName(xw.dpy, a))) {
					picture |= !strncmp(name, "image/", 6);
					XFree(name);
				}
			}
		}
		if (data)
			XFree(data);
		if (picture && !text)
			/* the program inside may know what to do with it */
			ttywrite("\026", 1, 1);
		else
			XConvertSelection(xw.dpy, e->xselection.selection,
					xsel.xtarget, e->xselection.selection,
					xw.win, CurrentTime);
		return;
	}
	if (e->type == SelectionNotify)
		property = e->xselection.property;
	else if (e->type == PropertyNotify)
		property = e->xproperty.atom;

	if (property == None)
		return;

	do {
		if (XGetWindowProperty(xw.dpy, xw.win, property, ofs,
					BUFSIZ/4, False, AnyPropertyType,
					&type, &format, &nitems, &rem,
					&data)) {
			fprintf(stderr, "Clipboard allocation failed\n");
			return;
		}

		if (e->type == PropertyNotify && nitems == 0 && rem == 0) {
			/*
			 * If there is some PropertyNotify with no data, then
			 * this is the signal of the selection owner that all
			 * data has been transferred. We won't need to receive
			 * PropertyNotify events anymore.
			 */
			MODBIT(xw.attrs.event_mask, 0, PropertyChangeMask);
			XChangeWindowAttributes(xw.dpy, xw.win, CWEventMask,
					&xw.attrs);
			if (incr == 2)
				ttypaste((char *)data, 0, 0, 1);
			incr = 0;
			XFree(data);
			break;
		}

		if (type == incratom) {
			/*
			 * Activate the PropertyNotify events so we receive
			 * when the selection owner does send us the next
			 * chunk of data.
			 */
			MODBIT(xw.attrs.event_mask, 1, PropertyChangeMask);
			XChangeWindowAttributes(xw.dpy, xw.win, CWEventMask,
					&xw.attrs);

			/*
			 * Deleting the property is the transfer start signal.
			 */
			XDeleteProperty(xw.dpy, xw.win, (int)property);
			XFree(data);
			incr = 1;
			return;
		}

		if (e->type == SelectionNotify)
			incr = 0;
		if (nitems)
			ttypaste((char *)data, nitems * format / 8,
			         incr ? incr == 1 : ofs == 0, !incr && rem == 0);
		if (incr)
			incr = 2;
		XFree(data);
		/* number of 32-bit chunks returned */
		ofs += nitems * format / 32;
	} while (rem > 0);

	/*
	 * Deleting the property again tells the selection owner to send the
	 * next data chunk in the property.
	 */
	XDeleteProperty(xw.dpy, xw.win, (int)property);
}

void
xclipcopy(void)
{
	clipcopy(NULL);
}

void
selclear_(XEvent *e)
{
	selclear();
}

void
selrequest(XEvent *e)
{
	XSelectionRequestEvent *xsre;
	XSelectionEvent xev;
	Atom xa_targets, string, clipboard;
	char *seltext;

	xsre = (XSelectionRequestEvent *) e;
	xev.type = SelectionNotify;
	xev.requestor = xsre->requestor;
	xev.selection = xsre->selection;
	xev.target = xsre->target;
	xev.time = xsre->time;
	if (xsre->property == None)
		xsre->property = xsre->target;

	/* reject */
	xev.property = None;

	xa_targets = XInternAtom(xw.dpy, "TARGETS", 0);
	if (xsre->target == xa_targets) {
		/* respond with the supported type */
		string = xsel.xtarget;
		XChangeProperty(xsre->display, xsre->requestor, xsre->property,
				XA_ATOM, 32, PropModeReplace,
				(uchar *) &string, 1);
		xev.property = xsre->property;
	} else if (xsre->target == xsel.xtarget || xsre->target == XA_STRING) {
		/*
		 * xith XA_STRING non ascii characters may be incorrect in the
		 * requestor. It is not our problem, use utf8.
		 */
		clipboard = XInternAtom(xw.dpy, "CLIPBOARD", 0);
		if (xsre->selection == XA_PRIMARY) {
			seltext = xsel.primary;
		} else if (xsre->selection == clipboard) {
			seltext = xsel.clipboard;
		} else {
			fprintf(stderr,
				"Unhandled clipboard selection 0x%lx\n",
				xsre->selection);
			return;
		}
		if (seltext != NULL) {
			XChangeProperty(xsre->display, xsre->requestor,
					xsre->property, xsre->target,
					8, PropModeReplace,
					(uchar *)seltext, strlen(seltext));
			xev.property = xsre->property;
		}
	}

	/* all done, send a notification to the listener */
	if (!XSendEvent(xsre->display, xsre->requestor, 1, 0, (XEvent *) &xev))
		fprintf(stderr, "Error sending SelectionNotify event\n");
}

void
setsel(char *str, Time t)
{
	if (!str)
		return;

	free(xsel.primary);
	xsel.primary = str;

	XSetSelectionOwner(xw.dpy, XA_PRIMARY, xw.win, t);
	if (XGetSelectionOwner(xw.dpy, XA_PRIMARY) != xw.win)
		selclear();
}

void
xsetsel(char *str)
{
	setsel(str, CurrentTime);
}

/*
 * A window to see through (background-opacity): its pixels have an alpha,
 * and the default background is less than solid, its colour multiplied by
 * that as XRender and compositors have it. All else is put over it solid.
 * Such a window costs the compositor more, so only one that starts with an
 * opacity below 1 is made that way. While nobody composites the screen the
 * alpha would only make the colour darker: it is solid then.
 */
static int
xglassvisual(void)
{
	XVisualInfo want = { .screen = xw.scr, .depth = 32, .class = TrueColor };
	XVisualInfo *v;
	XRenderPictFormat *f;
	int i, n = 0, found = 0;

	v = XGetVisualInfo(xw.dpy, VisualScreenMask | VisualDepthMask |
			VisualClassMask, &want, &n);
	for (i = 0; i < n && !found; i++) {
		f = XRenderFindVisualFormat(xw.dpy, v[i].visual);
		if (!f || f->type != PictTypeDirect ||
		    f->direct.alphaMask != 0xff || f->direct.alpha != 24 ||
		    v[i].red_mask != 0xff0000 || v[i].blue_mask != 0xff)
			continue;
		xw.vis = v[i].visual;
		found = 1;
	}
	if (v)
		XFree(v);
	return found;
}

/* c as the background of the window or of a cell. */
static XRenderColor
xglass(const XftColor *c)
{
	XRenderColor r = c->color;
	uint32_t a = bgopacity * 0xffff + 0.5f;

	if (!xw.glass || !xw.composited || a >= 0xffff ||
	    c != &dc.col[IS_SET(MODE_REVERSE) ? defaultfg : defaultbg])
		return r;
	r.red = r.red * a / 0xffff;
	r.green = r.green * a / 0xffff;
	r.blue = r.blue * a / 0xffff;
	r.alpha = a;
	return r;
}

static void
XftDrawBackground(XftDraw *d, const XftColor *c, int x, int y, unsigned int w,
		unsigned int h)
{
	XftColor g = *c;

	g.color = xglass(c);
	XftDrawRect(d, &g, x, y, w, h);
}

/* What the X server shows in new parts of the window until they are drawn. */
void
xwinback(void)
{
	XRenderColor r;

	if (!xw.glass)
		return;
	r = xglass(&dc.col[IS_SET(MODE_REVERSE) ? defaultfg : defaultbg]);
	XSetWindowBackground(xw.dpy, xw.win, (ulong)(r.alpha >> 8) << 24 |
			(r.red >> 8) << 16 | (r.green >> 8) << 8 | r.blue >> 8);
}

/* Is the screen composited? The owner of a selection says so (EWMH).
 * Xwayland always is, not all of them say it. */
static void
xaskcompositor(void)
{
	int a, b, c;

	xw.composited = XGetSelectionOwner(xw.dpy, xw.cmsel) != None ||
			XQueryExtension(xw.dpy, "XWAYLAND", &a, &b, &c);
	xwinback();
}

/* One that starts or ends later is told by XFixes, which Xlib has loaded for
 * the mouse cursor; without it windows opened from then on know. */
static void
xwatchcompositor(void)
{
	char name[32];
	Bool (*query)(Display *, int *, int *);
	void (*sel)(Display *, Window, Atom, unsigned long);
	void *lib;
	int first, err;

	if (!xw.glass)
		return;
	snprintf(name, sizeof(name), "_NET_WM_CM_S%d", xw.scr);
	xw.cmsel = XInternAtom(xw.dpy, name, False);
	if ((lib = dlopen("libXfixes.so.3", RTLD_NOW))) {
		*(void **)&query = dlsym(lib, "XFixesQueryExtension");
		*(void **)&sel = dlsym(lib, "XFixesSelectSelectionInput");
		if (query && sel && query(xw.dpy, &first, &err)) {
			/* (a new owner, its window or the owner itself gone) */
			sel(xw.dpy, xw.win, xw.cmsel, 7);
			xw.cmevent = first;
		}
	}
	xaskcompositor();
}

/* An event of that: 1. */
static int
xcompositorevent(XEvent *ev)
{
	int was = xw.composited;

	if (!xw.cmevent || ev->type != xw.cmevent)
		return 0;
	xaskcompositor();
	if (xw.composited != was) {
		xclear(0, 0, win.w, win.h);
		redraw();
	}
	return 1;
}

void
xresize(int col, int row)
{
	win.tw = col * win.cw + win.ex;
	win.th = row * win.ch + win.ey;

	XFreePixmap(xw.dpy, xw.buf);
	xw.buf = XCreatePixmap(xw.dpy, xw.win, win.w, win.h,
			xw.depth);
	XftDrawChange(xw.draw, xw.buf);
	xclear(0, 0, win.w, win.h);

	/* resize to new width */
	xw.specbuf = xrealloc(xw.specbuf, col * sizeof(GlyphFontSpec));
}

void
xhints(void)
{
	static char *name; /* the window keeps it if the setting changes */
	if (!name)
		name = xstrdup(termname);
	XClassHint class = {opt_name ? opt_name : name,
	                    opt_class ? opt_class : "underterm"};
	XWMHints wm = {.flags = InputHint, .input = 1};
	XSizeHints *sizeh;

	sizeh = XAllocSizeHints();

	sizeh->flags = PSize | PResizeInc | PBaseSize | PMinSize;
	sizeh->height = win.h;
	sizeh->width = win.w;
	sizeh->height_inc = 1;
	sizeh->width_inc = 1;
	sizeh->base_height = 2 * borderpx;
	sizeh->base_width = 2 * borderpx;
	sizeh->min_height = win.ch + 2 * borderpx;
	sizeh->min_width = win.cw + 2 * borderpx;
	if (xw.isfixed) {
		sizeh->flags |= PMaxSize;
		sizeh->min_width = sizeh->max_width = win.w;
		sizeh->min_height = sizeh->max_height = win.h;
	}
	if (xw.gm & (XValue|YValue)) {
		sizeh->flags |= USPosition | PWinGravity;
		sizeh->x = xw.l;
		sizeh->y = xw.t;
		sizeh->win_gravity = xgeommasktogravity(xw.gm);
	}

	XSetWMProperties(xw.dpy, xw.win, NULL, NULL, NULL, 0, sizeh, &wm,
			&class);
	XFree(sizeh);
}

int
xgeommasktogravity(int mask)
{
	switch (mask & (XNegative|YNegative)) {
	case 0:
		return NorthWestGravity;
	case XNegative:
		return NorthEastGravity;
	case YNegative:
		return SouthWestGravity;
	}

	return SouthEastGravity;
}

int
ximopen(Display *dpy)
{
	XIMCallback imdestroy = { .client_data = NULL, .callback = ximdestroy };
	XICCallback icdestroy = { .client_data = NULL, .callback = xicdestroy };

	xw.ime.xim = XOpenIM(xw.dpy, NULL, NULL, NULL);
	if (xw.ime.xim == NULL)
		return 0;

	if (XSetIMValues(xw.ime.xim, XNDestroyCallback, &imdestroy, NULL))
		fprintf(stderr, "XSetIMValues: "
		                "Could not set XNDestroyCallback.\n");

	xw.ime.spotlist = XVaCreateNestedList(0, XNSpotLocation, &xw.ime.spot,
	                                      NULL);

	if (xw.ime.xic == NULL) {
		xw.ime.xic = XCreateIC(xw.ime.xim, XNInputStyle,
		                       XIMPreeditNothing | XIMStatusNothing,
		                       XNClientWindow, xw.win,
		                       XNDestroyCallback, &icdestroy,
		                       NULL);
	}
	if (xw.ime.xic == NULL)
		fprintf(stderr, "XCreateIC: Could not create input context.\n");

	return 1;
}

void
ximinstantiate(Display *dpy, XPointer client, XPointer call)
{
	if (ximopen(dpy))
		XUnregisterIMInstantiateCallback(xw.dpy, NULL, NULL, NULL,
		                                 ximinstantiate, NULL);
}

void
ximdestroy(XIM xim, XPointer client, XPointer call)
{
	xw.ime.xim = NULL;
	XRegisterIMInstantiateCallback(xw.dpy, NULL, NULL, NULL,
	                               ximinstantiate, NULL);
	XFree(xw.ime.spotlist);
}

int
xicdestroy(XIC xim, XPointer client, XPointer call)
{
	xw.ime.xic = NULL;
	return 1;
}

void
xinit(int cols, int rows)
{
	XGCValues gcvalues;
	Cursor cursor;
	Window parent, root;
	XWindowAttributes in;
	pid_t thispid = getpid();
	XColor xmousefg, xmousebg;

	if (!(xw.dpy = XOpenDisplay(NULL)))
		die("can't open display\n");
	xw.scr = XDefaultScreen(xw.dpy);
	xw.vis = XDefaultVisual(xw.dpy, xw.scr);
	xw.depth = XDefaultDepth(xw.dpy, xw.scr);
	xw.cmap = XDefaultColormap(xw.dpy, xw.scr);
	root = XRootWindow(xw.dpy, xw.scr);
	if (!(opt_embed && (parent = strtol(opt_embed, NULL, 0))))
		parent = root;
	/* (in another window that has no alpha it would only be darker) */
	if (bgopacity < 1 && (parent == root ||
	    (XGetWindowAttributes(xw.dpy, parent, &in) && in.depth == 32)) &&
	    xglassvisual()) {
		xw.glass = 1;
		xw.depth = 32;
		xw.cmap = XCreateColormap(xw.dpy, root, xw.vis, AllocNone);
	}

	/* font */
	padx = padx0;
	pady = pady0;
	cursorthickness = cursorthick0;
	usedfont = (opt_font == NULL)? font : opt_font;
	xloadfonts(usedfont, 0);

	/* colors */
	loadusercolors();
	xloadcols();
	watchuserfiles();

	/* adjust fixed window geometry */
	win.w = 2 * win.hborderpx + 2 * MAX(borderpx, padx) + cols * win.cw;
	win.h = 2 * win.vborderpx + 2 * MAX(borderpx, pady) + rows * win.ch;
	if (xw.gm & XNegative)
		xw.l += DisplayWidth(xw.dpy, xw.scr) - win.w - 2;
	if (xw.gm & YNegative)
		xw.t += DisplayHeight(xw.dpy, xw.scr) - win.h - 2;

	/* Events */
	xw.attrs.background_pixel = dc.col[defaultbg].pixel;
	xw.attrs.border_pixel = dc.col[defaultbg].pixel;
	xw.attrs.bit_gravity = NorthWestGravity;
	xw.attrs.event_mask = FocusChangeMask | KeyPressMask | KeyReleaseMask
		| ExposureMask | VisibilityChangeMask | StructureNotifyMask
		| ButtonMotionMask | ButtonPressMask | ButtonReleaseMask;
	xw.attrs.colormap = xw.cmap;

	xw.win = XCreateWindow(xw.dpy, root, xw.l, xw.t,
			win.w, win.h, 0, xw.depth, InputOutput,
			xw.vis, CWBackPixel | CWBorderPixel | CWBitGravity
			| CWEventMask | CWColormap, &xw.attrs);
	if (parent != root)
		XReparentWindow(xw.dpy, xw.win, parent, xw.l, xw.t);
	xwatchcompositor();

	memset(&gcvalues, 0, sizeof(gcvalues));
	gcvalues.graphics_exposures = False;
	dc.gc = XCreateGC(xw.dpy, xw.win, GCGraphicsExposures,
			&gcvalues);
	xw.buf = XCreatePixmap(xw.dpy, xw.win, win.w, win.h,
			xw.depth);
	XSetForeground(xw.dpy, dc.gc, dc.col[defaultbg].pixel);
	XFillRectangle(xw.dpy, xw.buf, dc.gc, 0, 0, win.w, win.h);

	/* font spec buffer */
	xw.specbuf = xmalloc(cols * sizeof(GlyphFontSpec));

	/* Xft rendering context */
	xw.draw = XftDrawCreate(xw.dpy, xw.buf, xw.vis, xw.cmap);

	/* input methods */
	if (!ximopen(xw.dpy)) {
		XRegisterIMInstantiateCallback(xw.dpy, NULL, NULL, NULL,
	                                       ximinstantiate, NULL);
	}

	/* white cursor, black outline */
	cursor = XCreateFontCursor(xw.dpy, mouseshape);
	XDefineCursor(xw.dpy, xw.win, cursor);

	if (XParseColor(xw.dpy, xw.cmap, colorname[mousefg], &xmousefg) == 0) {
		xmousefg.red   = 0xffff;
		xmousefg.green = 0xffff;
		xmousefg.blue  = 0xffff;
	}

	if (XParseColor(xw.dpy, xw.cmap, colorname[mousebg], &xmousebg) == 0) {
		xmousebg.red   = 0x0000;
		xmousebg.green = 0x0000;
		xmousebg.blue  = 0x0000;
	}

	XRecolorCursor(xw.dpy, cursor, &xmousefg, &xmousebg);

	xw.xembed = XInternAtom(xw.dpy, "_XEMBED", False);
	xw.wmdeletewin = XInternAtom(xw.dpy, "WM_DELETE_WINDOW", False);
	xw.netwmname = XInternAtom(xw.dpy, "_NET_WM_NAME", False);
	xw.netwmiconname = XInternAtom(xw.dpy, "_NET_WM_ICON_NAME", False);
	XSetWMProtocols(xw.dpy, xw.win, &xw.wmdeletewin, 1);
	/* a held key repeats as presses alone, with one release at the end */
	XkbSetDetectableAutoRepeat(xw.dpy, True, NULL);

	{
		static const char *names[] = { "XdndAware", "XdndEnter",
			"XdndPosition", "XdndStatus", "XdndLeave", "XdndDrop",
			"XdndFinished", "XdndSelection", "XdndActionCopy",
			"XdndTypeList", "text/uri-list", "text/plain;charset=utf-8" };
		Atom a[LEN(names)];
		long version = 5;

		XInternAtoms(xw.dpy, (char **)names, LEN(names), False, a);
		xw.xdndaware = a[0], xw.xdndenter = a[1], xw.xdndposition = a[2];
		xw.xdndstatus = a[3], xw.xdndleave = a[4], xw.xdnddrop = a[5];
		xw.xdndfinished = a[6], xw.xdndselection = a[7], xw.xdndcopy = a[8];
		xw.xdndtypelist = a[9], xw.xdnduris = a[10], xw.xdndtext = a[11];
		XChangeProperty(xw.dpy, xw.win, xw.xdndaware, XA_ATOM, 32,
		                PropModeReplace, (uchar *)&version, 1);
	}

	xw.netwmpid = XInternAtom(xw.dpy, "_NET_WM_PID", False);
	XChangeProperty(xw.dpy, xw.win, xw.netwmpid, XA_CARDINAL, 32,
			PropModeReplace, (uchar *)&thispid, 1);

	win.mode = MODE_NUMLOCK;
	resettitle();
	xhints();
	XMapWindow(xw.dpy, xw.win);
	XSync(xw.dpy, False);

	xsel.primary = NULL;
	xsel.clipboard = NULL;
	xsel.xtarget = XInternAtom(xw.dpy, "UTF8_STRING", 0);
	if (xsel.xtarget == None)
		xsel.xtarget = XA_STRING;

	// Initialize the graphics (image display) module.
	gr_init(xw.dpy, xw.vis, xw.cmap);
}

/* Draws an undercurl. `h` is the total height, including line thickness. */
static void
xdrawundercurl(Draw draw, Color *color, int x, int y, int w, int h, int thick)
{
	XGCValues gcvals = {.foreground = color->pixel,
			    .line_width = thick,
			    .line_style = LineSolid,
			    .cap_style = CapRound};
	GC gc = XCreateGC(xw.dpy, XftDrawDrawable(xw.draw),
			  GCForeground | GCLineWidth | GCLineStyle | GCCapStyle,
			  &gcvals);

	XRectangle clip = {.x = x, .y = y, .width = w, .height = h};
	XSetClipRectangles(xw.dpy, gc, 0, 0, &clip, 1, Unsorted);

	int yoffset = thick / 2;
	int segh = MAX(1, h - thick);
	/* Make sure every segment is at a 45 degree angle, otherwise it doesn't
	 * look good without antialiasing. */
	int segw = segh;
	int wavelen = MAX(1, segw * 2);

	for (int i = x - (x % wavelen); i < x + w; i += wavelen) {
		XPoint points[3] = {{.x = i, .y = y + yoffset},
				    {.x = i + segw, .y = y + yoffset + segh},
				    {.x = i + wavelen, .y = y + yoffset}};
		XDrawLines(xw.dpy, XftDrawDrawable(xw.draw), gc, points, 3,
			   CoordModeOrigin);
	}

	XFreeGC(xw.dpy, gc);
}

void
xsetenv(void)
{
	char buf[sizeof(long) * 8 + 1];

	snprintf(buf, sizeof(buf), "%lu", xw.win);
	setenv("WINDOWID", buf, 1);
}

void
xseticontitle(char *p)
{
	XTextProperty prop;
	DEFAULT(p, opt_title);

	if (p[0] == '\0')
		p = opt_title;

	if (Xutf8TextListToTextProperty(xw.dpy, &p, 1, XUTF8StringStyle,
	                                &prop) != Success)
		return;
	XSetWMIconName(xw.dpy, xw.win, &prop);
	XSetTextProperty(xw.dpy, xw.win, &prop, xw.netwmiconname);
	XFree(prop.value);
}

void
xsettitle(char *p)
{
	XTextProperty prop;
	DEFAULT(p, opt_title);

	if (p[0] == '\0')
		p = opt_title;

	if (Xutf8TextListToTextProperty(xw.dpy, &p, 1, XUTF8StringStyle,
	                                &prop) != Success)
		return;
	XSetWMName(xw.dpy, xw.win, &prop);
	XSetTextProperty(xw.dpy, xw.win, &prop, xw.netwmname);
	XFree(prop.value);
}

int
xstartdraw(void)
{
	return IS_SET(MODE_VISIBLE);
}

/* Some of the picture is drawn once more, at tox, toy. */
static void
xcopypix(int x, int y, int w, int h, int tox, int toy)
{
	xstale(tox, toy, tox + w, toy + h);
	XCopyArea(xw.dpy, xw.buf, xw.buf, dc.gc, x, y, w, h, tox, toy);
}

/*
 * Rows top to bot of the buffer move up n rows (down for n < 0): what was
 * drawn there is the same text one or more rows away. The rows moved out
 * of are drawn again by the caller.
 */
void
xscroll(int top, int bot, int n)
{
	int h = (bot - top + 1 - abs(n)) * win.ch;
	int y = win.vborderpx + top * win.ch, r, i;

	if (h <= 0)
		return;
	xstale(0, yrow(top), win.w, yrow(bot + 1));
	if (win.ey) {
		/* (one that moves to a place of another height is drawn again) */
		for (r = 0; r <= bot - top - abs(n); r++) {
			i = n > 0 ? top + r : bot - r;
			if (xrowh(i) == xrowh(i + n))
				XCopyArea(xw.dpy, xw.buf, xw.buf, dc.gc, 0, yrow(i + n),
						win.w, xrowh(i), 0, yrow(i));
		}
		return;
	}
	if (n > 0)
		XCopyArea(xw.dpy, xw.buf, xw.buf, dc.gc, 0, y + n * win.ch,
				win.w, h, 0, y);
	else
		XCopyArea(xw.dpy, xw.buf, xw.buf, dc.gc, 0, y,
				win.w, h, 0, y - n * win.ch);
}

void
xfinishdraw(void)
{
	int x, y, w, h;

	/* pictures and what lies over the text are not kept track of */
	if (gr_image_count() || xoverlaid() || graphics_debug_mode)
		xstale(0, 0, win.w, win.h);
	x = MAX(stale.x1, 0);
	y = MAX(stale.y1, 0);
	w = MIN(stale.x2, win.w) - x;
	h = MIN(stale.y2, win.h) - y;
	if (w > 0 && h > 0)
		XCopyArea(xw.dpy, xw.buf, xw.win, dc.gc, x, y, w, h, x, y);
	stale.x1 = stale.y1 = INT_MAX;
	stale.x2 = stale.y2 = 0;
	XSetForeground(xw.dpy, dc.gc,
			dc.col[IS_SET(MODE_REVERSE)?
				defaultfg : defaultbg].pixel);
}

void
xximspot(int x, int y)
{
	if (xw.ime.xic == NULL)
		return;

	xw.ime.spot.x = xcol(x);
	xw.ime.spot.y = yrow(y + 1);

	XSetICValues(xw.ime.xic, XNPreeditAttributes, xw.ime.spotlist, NULL);
}

/* ---- the menu ---- */

static Window menuwin; /* one that the window manager leaves alone */

static void
menumeasure(void)
{
	menu.w = 14 * win.cw;
	menu.ih = win.ch * 3 / 2;
	menu.pad = MAX(win.ch / 4, 2);
}

static int
menuwhere(int *x, int *y)
{
	Window root, child;
	int rx, ry;
	uint mask;

	return XQueryPointer(xw.dpy, xw.win, &root, &child, &rx, &ry, x, y, &mask) &&
	       BETWEEN(*x, 0, win.w - 1) && BETWEEN(*y, 0, win.h - 1);
}

/* The colour of the text over that of the background, by f of 255. */
static void
menucolor(Color *c, int f)
{
	const XRenderColor *a = &dc.col[IS_SET(MODE_REVERSE) ? defaultbg : defaultfg].color;
	const XRenderColor *b = &dc.col[IS_SET(MODE_REVERSE) ? defaultfg : defaultbg].color;
	XRenderColor m = {
		(a->red * f + b->red * (255 - f)) / 255,
		(a->green * f + b->green * (255 - f)) / 255,
		(a->blue * f + b->blue * (255 - f)) / 255, 0xffff };

	if (!XftColorAllocValue(xw.dpy, xw.vis, xw.cmap, &m, c))
		*c = dc.col[f > 128 ? defaultfg : defaultbg];
}

/* As the background of its window: the server draws that when it is seen. */
static void
menupaint(void)
{
	enum { BACK, LINE, LIT, EDGE, DIM, TEXT };
	static const int part[] = { 22, 50, 55, 80, 95, 235 };
	Color c[LEN(part)];
	int i;
	Pixmap p = XCreatePixmap(xw.dpy, menuwin, menu.w, menu.h, DefaultDepth(xw.dpy, xw.scr));
	XftDraw *d = XftDrawCreate(xw.dpy, p, xw.vis, xw.cmap);

	for (i = 0; i < (int)LEN(part); i++)
		menucolor(&c[i], part[i]);
	XftDrawRect(d, &c[EDGE], 0, 0, menu.w, menu.h);
	XftDrawRect(d, &c[BACK], 1, 1, menu.w - 2, menu.h - 2);
	XftDrawRect(d, &c[LINE], 1, menutop(MENU_SEARCH) - menu.pad, menu.w - 2, 1);
	for (i = 0; i < MENU_N; i++) {
		if (i == menu.hot)
			XftDrawRect(d, &c[LIT], 1, menutop(i), menu.w - 2, menu.ih);
		XftDrawStringUtf8(d, &c[menuenabled(i) ? TEXT : DIM], dc.font.match,
				win.cw * 3 / 2,
				menutop(i) + (menu.ih - win.ch) / 2 + dc.font.ascent,
				(const FcChar8 *)menulabel[i], strlen(menulabel[i]));
	}
	XSetWindowBackgroundPixmap(xw.dpy, menuwin, p);
	XClearWindow(xw.dpy, menuwin);
	for (i = 0; i < (int)LEN(part); i++)
		XftColorFree(xw.dpy, xw.vis, xw.cmap, &c[i]);
	XftDrawDestroy(d);
	XFreePixmap(xw.dpy, p);
}

/* The pointer and the keys are ours while it is open, also over other windows
 * (and where the keys go to the window under the pointer: that is the menu's). */
static int
menushow(void)
{
	XSetWindowAttributes a = { .override_redirect = True, .colormap = xw.cmap,
		.border_pixel = 0, .save_under = True };
	Window root = XRootWindow(xw.dpy, xw.scr), child;
	Cursor arrow;
	int x, y, ok;

	XTranslateCoordinates(xw.dpy, xw.win, root, menu.x, menu.y, &x, &y, &child);
	menuwin = XCreateWindow(xw.dpy, root, x, y, menu.w, menu.h, 0,
			DefaultDepth(xw.dpy, xw.scr), InputOutput, xw.vis,
			CWOverrideRedirect | CWColormap | CWBorderPixel | CWSaveUnder, &a);
	menupaint();
	XMapRaised(xw.dpy, menuwin);
	arrow = XCreateFontCursor(xw.dpy, XC_left_ptr);
	ok = XGrabPointer(xw.dpy, xw.win, False,
			ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
			GrabModeAsync, GrabModeAsync, None, arrow, CurrentTime) == GrabSuccess;
	XFreeCursor(xw.dpy, arrow);
	if (ok)
		XGrabKeyboard(xw.dpy, xw.win, False, GrabModeAsync, GrabModeAsync, CurrentTime);
	else
		XDestroyWindow(xw.dpy, menuwin);
	return ok;
}

static void
menugone(void)
{
	XUngrabPointer(xw.dpy, CurrentTime);
	XUngrabKeyboard(xw.dpy, CurrentTime);
	XDestroyWindow(xw.dpy, menuwin);
}

void
expose(XEvent *ev)
{
	xstale(0, 0, win.w, win.h);
	redraw();
}

void
visibility(XEvent *ev)
{
	XVisibilityEvent *e = &ev->xvisibility;

	MODBIT(win.mode, e->state != VisibilityFullyObscured, MODE_VISIBLE);
}

void
unmap(XEvent *ev)
{
	win.mode &= ~MODE_VISIBLE;
}

void
xsetpointermotion(int set)
{
	MODBIT(xw.attrs.event_mask, set, PointerMotionMask);
	XChangeWindowAttributes(xw.dpy, xw.win, CWEventMask, &xw.attrs);
}

void
xseturgency(int add)
{
	XWMHints *h = XGetWMHints(xw.dpy, xw.win);

	MODBIT(h->flags, add, XUrgencyHint);
	XSetWMHints(xw.dpy, xw.win, h);
	XFree(h);
}

void
xbell(void)
{
	if (!(IS_SET(MODE_FOCUSED)))
		xseturgency(1);
	if (bellvolume)
		XkbBell(xw.dpy, xw.win, bellvolume, (Atom)NULL);
}

void
focus(XEvent *ev)
{
	XFocusChangeEvent *e = &ev->xfocus;

	if (e->mode == NotifyGrab)
		return;
	if (IS_SET(MODE_FOCUS))
		tleftmodes();

	if (ev->type == FocusIn) {
		if (xw.ime.xic)
			XSetICFocus(xw.ime.xic);
		win.mode |= MODE_FOCUSED;
		xseturgency(0);
		if (IS_SET(MODE_FOCUS))
			ttywrite("\033[I", 3, 0);
	} else {
		menuhide();
		if (e->mode != NotifyUngrab) /* (what the menu had) */
			menu.key = 0;
		if (xw.ime.xic)
			XUnsetICFocus(xw.ime.xic);
		win.mode &= ~MODE_FOCUSED;
		if (IS_SET(MODE_FOCUS))
			ttywrite("\033[O", 3, 0);
	}
}

void
kpress(XEvent *ev)
{
	XKeyEvent *e = &ev->xkey;
	KeySym ksym = NoSymbol;
	char buf[64], *customkey;
	int len;
	Rune c;
	Status status;
	KeySym plain, latin = 0;
	int find, g, i;

	clock_gettime(CLOCK_MONOTONIC, &keyat);
	if (IS_SET(MODE_KBDLOCK) || e->keycode == menu.key)
		return;

	if (xw.ime.xic) {
		len = XmbLookupString(xw.ime.xic, e, buf, sizeof buf, &ksym, &status);
		if (status == XBufferOverflow)
			return;
	} else {
		len = XLookupString(e, buf, sizeof buf, &ksym, NULL);
	}
	if (menukey(ksym, e->keycode))
		return;
	if ((find = searchkey(ksym, e->state, buf, len)) == 1)
		return;
	if (barkey(ksym, e->state))
		return;

	/* 1. shortcuts */
	g = XkbGroupForCoreState(e->state);
	plain = XkbKeycodeToKeysym(xw.dpy, e->keycode, g, 0);
	for (i = 0; i < 4 && !BETWEEN(latin, '!', '~'); i++)
		latin = XkbKeycodeToKeysym(xw.dpy, e->keycode, i, 0);
	/* (Tab and the like are only in the first layout) */
	if (keyshortcut(ksym, plain ? plain : XkbKeycodeToKeysym(xw.dpy, e->keycode, 0, 0),
	                latin, e->state))
		return;

	if (find)
		return;

	/* 2. the kitty keyboard protocol, for a program that asked */
	if (tkbdflags()) {
		int type = e->keycode == heldkey ? 2 : 1;

		heldkey = e->keycode;
		if (kittykey(ksym, plain,
		             XkbKeycodeToKeysym(xw.dpy, e->keycode, 0, 0), e->state,
		             buf, len, type))
			return;
	}

	/* 2. custom keys from config.h */
	if ((customkey = kmap(ksym, e->state))) {
		ttywrite(customkey, strlen(customkey), 1);
		return;
	}

	/* 3. composed string from input method */
	if (len == 0)
		return;
	if (len == 1 && e->state & Mod1Mask) {
		if (IS_SET(MODE_8BIT)) {
			if (*buf < 0177) {
				c = *buf | 0x80;
				len = utf8encode(c, buf);
			}
		} else {
			buf[1] = buf[0];
			buf[0] = '\033';
			len = 2;
		}
	}
	ttywrite(buf, len, 1);
}

/* A key let go: told only to a program that asked for releases. */
void
krelease(XEvent *ev)
{
	XKeyEvent *e = &ev->xkey;
	KeySym ksym = XLookupKeysym(e, 0);
	int g = XkbGroupForCoreState(e->state);
	char buf[64];
	int len;

	if (e->keycode == heldkey)
		heldkey = 0;
	if (e->keycode == menu.key) {
		menu.key = 0;
		return;
	}
	if (!(tkbdflags() & 2) || IS_SET(MODE_KBDLOCK) || tfinding() || menu.open)
		return;
	len = XLookupString(e, buf, sizeof buf, &ksym, NULL);
	kittykey(ksym, XkbKeycodeToKeysym(xw.dpy, e->keycode, g, 0),
	         XkbKeycodeToKeysym(xw.dpy, e->keycode, 0, 0), e->state, buf, len, 3);
}

void
cmessage(XEvent *e)
{
	/*
	 * See xembed specs
	 *  http://standards.freedesktop.org/xembed-spec/xembed-spec-latest.html
	 */
	if (e->xclient.message_type == xw.xembed && e->xclient.format == 32) {
		if (e->xclient.data.l[1] == XEMBED_FOCUS_IN) {
			win.mode |= MODE_FOCUSED;
			xseturgency(0);
		} else if (e->xclient.data.l[1] == XEMBED_FOCUS_OUT) {
			win.mode &= ~MODE_FOCUSED;
		}
	} else if (e->xclient.message_type == xw.xdndenter ||
	           e->xclient.message_type == xw.xdndposition ||
	           e->xclient.message_type == xw.xdndleave ||
	           e->xclient.message_type == xw.xdnddrop) {
		xdndmessage(&e->xclient);
	} else if (e->xclient.data.l[0] == xw.wmdeletewin) {
		ttyhangup();
		gr_deinit();
		exit(0);
	}
}

void
resize(XEvent *e)
{
	static struct timespec last;
	static int quick;
	struct timespec now;

	if (e->xconfigure.width == win.w && e->xconfigure.height == win.h)
		return;

	/* X does not say that the user is at it with the mouse: a third size
	 * at once is taken for that */
	clock_gettime(CLOCK_MONOTONIC, &now);
	quick = TIMEDIFF(now, last) < 100 ? quick + 1 : 0;
	last = now;
	if (resizedelay && (held.on || quick > 1))
		cresizelater(e->xconfigure.width, e->xconfigure.height);
	else
		cresize(e->xconfigure.width, e->xconfigure.height);
}

/* The user's files changed: what they set now shows. */
void
xuserfiles(void)
{
	int what = userfileschanged();

	if (!what)
		return;
	menuhide();
	what = reloaduserfiles(what);
	if (what & 2) {
		padx = padx0;
		pady = pady0;
		cursorthickness = cursorthick0;
		xresetcursor();
		if (!blinktimeout) /* text it had just hidden is seen again */
			win.mode &= ~MODE_BLINK;
		cresize(0, 0);
		xhints();
	}
	if (what & 1)
		xloadcols();
	xwinback();
	redraw();
}

void
run(void)
{
	XEvent ev;
	int w = win.w, h = win.h;
	fd_set rfd, wset;
	int xfd = XConnectionNumber(xw.dpy), ttyfd, xev;
	size_t got;
	struct timespec seltv, *tv, now, after, lastblink;
	double timeout;
	unsigned long flushed = 0;
	int n, trim, quiet = 0;  /* steps of rest() made since the last drawing */
	int packing = 0;         /* restpack() has more to do */
	struct timespec rested = {0};

	/* Waiting for window mapping */
	do {
		XNextEvent(xw.dpy, &ev);
		/*
		 * This XFilterEvent call is required because of XOpenIM. It
		 * does filter out the key event and some client message for
		 * the input method too.
		 */
		if (XFilterEvent(&ev, None) || xcompositorevent(&ev))
			continue;
		if (ev.type == ConfigureNotify) {
			w = ev.xconfigure.width;
			h = ev.xconfigure.height;
		}
	} while (ev.type != MapNotify);

	ttyfd = ttynew(opt_line, shell, opt_io, opt_cmd);
	cresize(w, h);

	for (timeout = -1, lastblink = (struct timespec){0};;) {
		FD_ZERO(&rfd);
		FD_SET(ttyfd, &rfd);
		FD_SET(xfd, &rfd);
		if (userwatch >= 0)
			FD_SET(userwatch, &rfd);
		FD_ZERO(&wset);
		if (ttywaiting())
			FD_SET(ttyfd, &wset);

		/*
		 * Requests out before sleeping, when any were made since the
		 * last time (XFlush with nothing to send still asks the socket
		 * for events, twice); events Xlib has already read
		 * might not set xfd. (XPending here would also try to read the
		 * socket on every wakeup: it is read below when select says
		 * there is something.)
		 */
		if (NextRequest(xw.dpy) != flushed) {
			XFlush(xw.dpy);
			flushed = NextRequest(xw.dpy);
		}
		if (XEventsQueued(xw.dpy, QueuedAlready))
			timeout = 0;

		/* Decrease the timeout if there are active animations. */
		if (graphics_next_redraw_delay != INT_MAX &&
		    IS_SET(MODE_VISIBLE))
			timeout = timeout < 0 ? graphics_next_redraw_delay
					      : MIN(timeout,
						    graphics_next_redraw_delay);

		if (held.on)
			clock_gettime(CLOCK_MONOTONIC, &now);
		if (heldtick(&now, &timeout))
			timeout = 0;

		trim = timeout >= 0 ? 0 : packing || tfindcold() ? 3 :
		       quiet < 2 ? quiet + 1 : 0;
		if (trim)
			timeout = trim == 3 ? 0 : trim == 1 ? QUIETMS : RESTMS;

		seltv.tv_sec = timeout / 1E3;
		seltv.tv_nsec = 1E6 * (timeout - 1E3 * seltv.tv_sec);
		tv = timeout >= 0 ? &seltv : NULL;

		n = pselect(MAX(MAX(xfd, ttyfd), userwatch)+1, &rfd, &wset, NULL, tv, NULL);
		if (trim)
			timeout = -1;
		if (n < 0) {
			if (errno == EINTR)
				continue;
			die("select failed: %s\n", strerror(errno));
		}
		clock_gettime(CLOCK_MONOTONIC, &now);
		if (trim == 3 && n == 0) {
			packing = restpack();
			continue;
		}
		if (trim && n == 0) {
			rest(quiet = trim);
			packing = 1;
			rested = now;
			continue;
		}

		if (FD_ISSET(ttyfd, &wset))
			ttyflush();
		got = 0;
		if (FD_ISSET(ttyfd, &rfd))
			got = ttyread();
		if (userwatch >= 0 && FD_ISSET(userwatch, &rfd))
			xuserfiles();

		xev = 0;
		while (FD_ISSET(xfd, &rfd) ? XPending(xw.dpy)
		                           : XEventsQueued(xw.dpy, QueuedAlready)) {
			XNextEvent(xw.dpy, &ev);
			if (xcompositorevent(&ev)) {
				xev = MAX(xev, 1);
				continue;
			}
			/* a key let go changes nothing that is drawn */
			xev = ev.type == ConfigureNotify ? 2 : MAX(xev, ev.type != KeyRelease);
			if (XFilterEvent(&ev, None))
				continue;
			if (handler[ev.type])
				(handler[ev.type])(&ev);
		}

		/*
		 * To reduce flicker and tearing, when new content or event
		 * triggers drawing, we first wait a bit to ensure we got
		 * everything, and if nothing new arrives - we draw: see
		 * settle. Output without a pause is drawn every maxlatency
		 * ms. Something else that woke us up does not end the wait.
		 */
		if (FD_ISSET(ttyfd, &rfd) || xev || (n > 0 && upd.drawing)) {
			clock_gettime(CLOCK_MONOTONIC, &after);
			timeout = settle(TIMEMS(now), TIMEMS(after), got,
					got ? tsyncstate() : 0, xev,
					TIMEDIFF(now, keyat) < 50);
			if (timeout > 0)
				continue;  /* we have time, try to find idle */
		}

		/* an update the application has not finished is not drawn */
		if (tsyncwait(&now, &timeout))
			continue;

		/* idle detected or maxlatency exhausted -> draw */
		timeout = -1;
		if (blinktimeout && tattrset(ATTR_BLINK)) {
			timeout = blinktimeout - TIMEDIFF(now, lastblink);
			if (timeout <= 0) {
				if (-timeout > blinktimeout) /* start visible */
					win.mode |= MODE_BLINK;
				win.mode ^= MODE_BLINK;
				tsetdirtattr(ATTR_BLINK);
				lastblink = now;
				timeout = blinktimeout;
			}
		}

		if (toasttick(&now, &timeout))
			redraw();
		else
			draw();
		carettick(&timeout);
		XFlush(xw.dpy);
		settled();
		quiet = packing = 0;
		if (TIMEDIFF(now, rested) > 30000) {
			rest(0);
			rested = now;
		}
	}
}

int
main(int argc, char *argv[])
{
	/* the name in process lists: short, so it is not cut off */
	prctl(PR_SET_NAME, "undtrm");
	if (argc == 2 && !strcmp(argv[1], "--upgrade"))
		return upgrade();
	xw.l = xw.t = 0;
	xw.isfixed = False;

	ARGBEGIN {
	case 'a':
		allowaltscreen = 0;
		break;
	case 'c':
		opt_class = EARGF(usage());
		break;
	case 'e':
		if (argc > 0)
			--argc, ++argv;
		goto run;
	case 'f':
		opt_font = EARGF(usage());
		break;
	case 'g':
		opt_geom = EARGF(usage());
		break;
	case 'i':
		xw.isfixed = 1;
		break;
	case 'o':
		opt_io = EARGF(usage());
		break;
	case 'l':
		opt_line = EARGF(usage());
		break;
	case 'n':
		opt_name = EARGF(usage());
		break;
	case 't':
	case 'T':
		opt_title = EARGF(usage());
		break;
	case 'w':
		opt_embed = EARGF(usage());
		break;
	case 'v':
		die("%s " VERSION "\n", argv0);
		break;
	default:
		usage();
	} ARGEND;

run:
	if (argc > 0) /* eat all remaining arguments */
		opt_cmd = argv;

	if (!opt_title)
		opt_title = (opt_line || !opt_cmd) ? "underterm" : opt_cmd[0];

	setlocale(LC_CTYPE, "");
	XSetLocaleModifiers("");
	if (!FcInit())
		die("could not init fontconfig.\n");
	loaduserconfig();
	xsetcursor(0);
	if (usershell)
		setenv("SHELL", usershell, 1);
	if (opt_geom)
		xw.gm = XParseGeometry(opt_geom, &xw.l, &xw.t, &cols, &rows);
	cols = MAX(cols, 1);
	rows = MAX(rows, 1);
	tnew(cols, rows);
	xinit(cols, rows);
	xsetenv();
	selinit();
	run();

	return 0;
}

void
xdrawline_back(Line line, int x1, int y1, int x2)
{
	xdrawline_cells(line, x1, y1, x2);
}
