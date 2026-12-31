/* See LICENSE for license details. */
/* the Android build, one translation unit */
#include "head.h"
#include "../front.h"

static void xopenurl(const char *);
static void kpress(KeySym, uint, char *, int);

#include "../wl-port/shim.c"
#include "../front.c"
#include "../menu.c"
#include "code.c"
