/* The shown order of right-to-left text (bidi.h). The second string
 * of a pair is the characters in the order they are shown, left to
 * right, before any shaping joins them. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "term.h"
#include "bidi.h"

static int
decode(const char *s, Rune *runes)
{
	int n = 0;

	while (*s) {
		Rune r = (uchar)*s++;
		int more = r >= 0xf0 ? 3 : r >= 0xe0 ? 2 : r >= 0xc0 ? 1 : 0;

		r &= more == 3 ? 7 : more == 2 ? 15 : more == 1 ? 31 : 127;
		while (more-- > 0)
			r = r << 6 | ((uchar)*s++ & 63);
		runes[n++] = r;
	}
	return n;
}

int
main(void)
{
	static const struct { const char *logical, *shown; } cases[] = {
	{ "سلام یاس، این یک تست فارسی است", "تسا یسراف تست کی نیا ،سای مالس" },
	{ "تسلیم نشدن تنها سلاحیه که دارم", "مراد هک هیحالس اهنت ندشن میلست" },
	{ "مکانیک و کامپیوتر: رباتیک و مکاترونیک ۱۲۳", "۱۲۳ کینورتاکم و کیتابر :رتویپماک و کیناکم" },
	{ "mixed: underterm ترمینال سبک 1.6.3 test", "mixed: underterm 1.6.3 کبس لانیمرت test" },
	{ "echo سلام", "echo مالس" },
	{ "سلام 123 خوبی", "یبوخ 123 مالس" },
	{ "سلام abc خوبی", "یبوخ abc مالس" },
	{ "abc سلام def", "abc مالس def" },
	{ "(سلام)", ")مالس(" },
	{ "سلام (یاس) خوبی", "یبوخ )سای( مالس" },
	{ "قیمت 12.5 تومان", "ناموت 12.5 تمیق" },
	{ "عدد ۱۲۳ و ٤٥٦ پایان", "نایاپ ٤٥٦ و ۱۲۳ ددع" },
	{ "שלום עולם", "םלוע םולש" },
	{ "hello שלום world", "hello םולש world" },
	{ "می‌خواهم بروم", "مورب مهاوخ‌یم" },
	{ "سلام! خوبی؟", "؟یبوخ !مالس" },
	{ "123 سلام", "مالس 123" },
	{ "سلام 123", "123 مالس" },
	{ "نسخه 1.6.3 سلام", "مالس 1.6.3 هخسن" },
	{ "  سلام  ", "  مالس  " },
	{ "│ سلام یاس │ abc │", "│ سای مالس │ abc │" }, /* panes stay */
	{ "سلام│שלום", "مالس│םולש" },
	};
	Rune runes[128], want[128];
	int type[128], level[128], visual[128];
	size_t c;
	int i, n, bad = 0;

	for (c = 0; c < LEN(cases); c++) {
		n = decode(cases[c].logical, runes);
		if (decode(cases[c].shown, want) != n ||
		    !bidivisual(runes, n, type, level, visual)) {
			printf("bidi: %s: not reordered\n", cases[c].logical);
			bad = 1;
			continue;
		}
		for (i = 0; i < n; i++)
			if (runes[visual[i]] != want[i])
				break;
		if (i < n) {
			printf("bidi: %s: shown out of order at %d\n",
			       cases[c].logical, i);
			bad = 1;
		}
	}
	/* the cursor and a click are on the glyph they are on */
	{
		int width[128], shown, back;
		n = decode("سلام یاس", runes);
		for (i = 0; i < n; i++)
			width[i] = 1;
		/* ا, the third letter written, is shown sixth from the left */
		shown = bidishowncol(runes, width, n, 2, type, level, visual);
		back = bidilogicalcol(runes, width, n, shown, type, level, visual);
		if (shown != 5 || back != 2) {
			printf("bidi: cursor on ا shown at %d, back to %d\n", shown, back);
			bad = 1;
		}
		for (i = 0; i < n; i++) {
			shown = bidishowncol(runes, width, n, i, type, level, visual);
			back = bidilogicalcol(runes, width, n, shown, type, level, visual);
			if (back != i) {
				printf("bidi: column %d shown at %d, back to %d\n", i, shown, back);
				bad = 1;
			}
		}
		n = decode("plain", runes);
		for (i = 0; i < n; i++)
			width[i] = 1;
		if (bidishowncol(runes, width, n, 2, type, level, visual) != 2 ||
		    bidilogicalcol(runes, width, n, 2, type, level, visual) != 2) {
			printf("bidi: plain columns moved\n");
			bad = 1;
		}
	}
	/* nothing right to left: nothing to do */
	n = decode("plain english 123", runes);
	if (bidivisual(runes, n, type, level, visual)) {
		printf("bidi: plain text reordered\n");
		bad = 1;
	}
	if (!bad)
		printf("bidi: %d cases as shown\n", (int)LEN(cases));
	return bad;
}
