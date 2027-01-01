/* See LICENSE for license details. */
typedef struct {
	Display *dpy;
	Colormap cmap;
	Window win;
	Drawable buf;
	GlyphFontSpec *specbuf; /* font spec buffer used for rendering */
	Atom xembed, wmdeletewin, netwmname, netwmiconname, netwmpid;
	/* drag and drop (XDND): the source, its version, what we take */
	Atom xdndaware, xdndenter, xdndposition, xdndstatus, xdndleave;
	Atom xdnddrop, xdndfinished, xdndselection, xdndcopy, xdndtypelist;
	Atom xdnduris, xdndtext;
	Window xdndsrc;
	int xdndver;
	Atom xdndtype;
	struct {
		XIM xim;
		XIC xic;
		XPoint spot;
		XVaNestedList spotlist;
	} ime;
	Draw draw;
	Visual *vis;
	int depth;
	int glass;      /* its pixels have an alpha (background-opacity) */
	int composited; /* and there is somebody to look at it */
	Atom cmsel;
	int cmevent; /* tells that this changed (0: nothing does) */
	XSetWindowAttributes attrs;
	int scr;
	int isfixed; /* is fixed geometry? */
	int l, t; /* left and top offset */
	int gm; /* geometry mask */
} XWindow;
