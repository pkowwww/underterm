/* See LICENSE for license details. */
/* the Wayland build, one translation unit */
#include "wl-port/head.h"
#include "front.h"

static void kpress(KeySym, uint, char *, int);

#include "wl-port/shim.c"
#include "wl-port/fonts.c"
#include "front.c"
#include "menu.c"
#include "wl-port/titlebar.c"
#include "wl-port/menu.c"
#include "wl-port/hot.c"
#include "upgrade.h"
#include "wl-port/wlcode.c"
