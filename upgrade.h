/* See LICENSE for license details. */
/* underterm --upgrade: upgrade.sh, run by sh. The Makefile makes upgrade.inc of
 * it: the script as a string, and whether config.h is not config.def.h. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverlength-strings"
static const char upgradesh[] =
#include "upgrade.inc"
;
#pragma GCC diagnostic pop

static int
upgrade(void)
{
	char exe[4096], *s;
	ssize_t len;

	if ((len = readlink("/proc/self/exe", exe, sizeof(exe) - 1)) <= 0)
		die("no /proc\n");
	exe[len] = '\0';
	if ((s = strstr(exe, " (deleted)")))
		*s = '\0';
	execl("/bin/sh", "sh", "-c", upgradesh, "underterm", VERSION, exe,
			OWNCONFIG ? "1" : "0", (char *)NULL);
	die("/bin/sh: %s\n", strerror(errno));
	return 1;
}
