/* See LICENSE for license details. */
/*
 * Right-to-left text in a row of cells: the order its characters are
 * shown in. This is the Unicode bidirectional algorithm (UAX #9) cut
 * down to what a terminal row needs: one paragraph whose direction
 * is that of its first strong character, turned around inside the
 * columns it was written in (the blanks around it stay where they
 * are, so a Persian line after a prompt keeps its place), no
 * explicit embeddings or isolates, and the character classes of the
 * scripts that go right to left, of Latin text and of numbers.
 * Characters of other scripts are taken as left-to-right letters,
 * which is what most of them are.
 *
 * The cells themselves stay in the order the program wrote them, so
 * copying, searching and the cursor still work on that order; only
 * the drawing puts each glyph in its shown column.
 */

enum bidiclass {
	BD_L, BD_R, BD_AL, BD_EN, BD_AN, BD_ET, BD_ES, BD_CS,
	BD_ON, BD_WS, BD_NSM, BD_BN
};

static int
bidiclass(Rune r)
{
	if (r < 0x80) {
		if (BETWEEN(r, '0', '9'))
			return BD_EN;
		if (BETWEEN(r, 'A', 'Z') || BETWEEN(r, 'a', 'z'))
			return BD_L;
		if (r == ' ' || r == '\t')
			return BD_WS;
		if (r == '+' || r == '-')
			return BD_ES;
		if (r == ',' || r == '.' || r == '/' || r == ':')
			return BD_CS;
		if (r == '#' || r == '$' || r == '%')
			return BD_ET;
		return r < ' ' || r == 0x7f ? BD_BN : BD_ON;
	}
	/* marks that join the character before them */
	if (BETWEEN(r, 0x300, 0x36f) || BETWEEN(r, 0x591, 0x5bd) ||
	    r == 0x5bf || BETWEEN(r, 0x5c1, 0x5c2) ||
	    BETWEEN(r, 0x5c4, 0x5c7) || BETWEEN(r, 0x610, 0x61a) ||
	    BETWEEN(r, 0x64b, 0x65f) || r == 0x670 ||
	    BETWEEN(r, 0x6d6, 0x6dc) || BETWEEN(r, 0x6df, 0x6e4) ||
	    BETWEEN(r, 0x6e7, 0x6e8) || BETWEEN(r, 0x6ea, 0x6ed) ||
	    r == 0x711 || BETWEEN(r, 0x730, 0x74a) ||
	    BETWEEN(r, 0x7a6, 0x7b0) || BETWEEN(r, 0x7eb, 0x7f3) ||
	    BETWEEN(r, 0x8ca, 0x8e1) || BETWEEN(r, 0x8e3, 0x8ff) ||
	    BETWEEN(r, 0x1ab0, 0x1aff) || BETWEEN(r, 0x1dc0, 0x1dff) ||
	    BETWEEN(r, 0x20d0, 0x20ff) || BETWEEN(r, 0xfe20, 0xfe2f))
		return BD_NSM;
	/* Hebrew and the other scripts written right to left */
	if (BETWEEN(r, 0x5be, 0x5c6) || BETWEEN(r, 0x5d0, 0x5ea) ||
	    BETWEEN(r, 0x5ef, 0x5f4) || BETWEEN(r, 0x7c0, 0x7ea) ||
	    BETWEEN(r, 0x7f4, 0x7f5) || r == 0x7fa ||
	    BETWEEN(r, 0x7fe, 0x7ff) || BETWEEN(r, 0xfb1d, 0xfb28) ||
	    BETWEEN(r, 0xfb2a, 0xfb36) || BETWEEN(r, 0xfb38, 0xfb3c) ||
	    r == 0xfb3e || BETWEEN(r, 0xfb40, 0xfb41) ||
	    BETWEEN(r, 0xfb43, 0xfb44) || BETWEEN(r, 0xfb46, 0xfb4f))
		return BD_R;
	/* Arabic and its neighbours */
	if (r == 0x608 || r == 0x60b || r == 0x60d ||
	    BETWEEN(r, 0x61b, 0x64a) || BETWEEN(r, 0x66d, 0x66f) ||
	    BETWEEN(r, 0x671, 0x6d5) || BETWEEN(r, 0x6e5, 0x6e6) ||
	    BETWEEN(r, 0x6ee, 0x6ef) || BETWEEN(r, 0x6fa, 0x6ff) ||
	    BETWEEN(r, 0x700, 0x70d) || BETWEEN(r, 0x70f, 0x710) ||
	    BETWEEN(r, 0x712, 0x72f) || BETWEEN(r, 0x74d, 0x74f) ||
	    BETWEEN(r, 0x750, 0x77f) || BETWEEN(r, 0x780, 0x7a5) ||
	    r == 0x7b1 || BETWEEN(r, 0x8a0, 0x8c9) ||
	    BETWEEN(r, 0xfb50, 0xfbc2) || BETWEEN(r, 0xfbd3, 0xfd3d) ||
	    BETWEEN(r, 0xfd50, 0xfd8f) || BETWEEN(r, 0xfd92, 0xfdc7) ||
	    BETWEEN(r, 0xfdf0, 0xfdfc) || BETWEEN(r, 0xfe70, 0xfe74) ||
	    BETWEEN(r, 0xfe76, 0xfefc))
		return BD_AL;
	if (BETWEEN(r, 0x600, 0x605) || BETWEEN(r, 0x660, 0x669) ||
	    r == 0x66b || r == 0x66c || r == 0x6dd || r == 0x8e2)
		return BD_AN;
	if (BETWEEN(r, 0x6f0, 0x6f9) || BETWEEN(r, 0xff10, 0xff19))
		return BD_EN;
	if (r == 0x609 || r == 0x60a || r == 0x66a ||
	    BETWEEN(r, 0xa2, 0xa5) || BETWEEN(r, 0x20a0, 0x20bf))
		return BD_ET;
	if (r == 0x60c || r == 0xa0 || r == 0x202f)
		return BD_CS;
	if (r == 0x200e)
		return BD_L;
	if (r == 0x200f)
		return BD_R;
	if (r == 0x61c)
		return BD_AL;
	if (BETWEEN(r, 0x200c, 0x200d) || BETWEEN(r, 0x202a, 0x202e) ||
	    BETWEEN(r, 0x2060, 0x2064) || r == 0xad || r == 0xfeff)
		return BD_BN;
	if (r == 0x1680 || BETWEEN(r, 0x2000, 0x200a) ||
	    r == 0x205f || r == 0x3000)
		return BD_WS;
	/* letters of the scripts not named above, and what is left */
	return r < 0x2000 || BETWEEN(r, 0x3040, 0xd7ff) ||
	       BETWEEN(r, 0xf900, 0xfaff) || r >= 0x10000 ? BD_L : BD_ON;
}

/*
 * The shown order of one paragraph, runes[0, n): visual[v] is the character shown
 * v-th from the left, level[i] its embedding level (odd: written
 * right to left). type is room for n classes. 0 when nothing in it
 * goes right to left, and then visual and level are not set.
 */
static int
bidipara(const Rune *runes, int n, int *type, int *level, int *visual)
{
	int i, j, last, strong, dir, max, base, from, to;

	for (i = 0; i < n; i++)
		type[i] = bidiclass(runes[i]);
	/* the blanks around the text are not part of the paragraph */
	for (from = 0; from < n && type[from] == BD_WS; from++)
		;
	for (to = n; to > from && type[to - 1] == BD_WS; to--)
		;
	/* the paragraph goes the way of its first strong character */
	base = BD_L;
	for (i = from; i < to; i++) {
		if (type[i] == BD_R || type[i] == BD_AL) {
			base = BD_R;
			break;
		}
		if (type[i] == BD_L)
			break;
	}
	if (base == BD_L) {
		/* nothing right to left but perhaps a word of it: that
		 * is still turned around in its own columns */
		for (i = from; i < to; i++)
			if (type[i] == BD_R || type[i] == BD_AL)
				break;
		if (i == to)
			return 0;
	}
	for (i = 0; i < n; i++) {
		level[i] = 0;
		visual[i] = i;
	}
	/* the rest is the paragraph itself, from here on */
	runes += from, type += from, level += from, visual += from;
	n = to - from;
	for (i = 0; i < n; i++)
		visual[i] = i;

	/* W1: a mark, and a joiner or control, is as what is before it */
	for (i = 0; i < n; i++)
		if (type[i] == BD_NSM || type[i] == BD_BN)
			type[i] = i ? type[i - 1] : BD_ON;
	/* W2: a European number after Arabic letters is an Arabic one */
	for (i = 0, strong = base; i < n; i++) {
		if (type[i] == BD_L || type[i] == BD_R || type[i] == BD_AL)
			strong = type[i];
		else if (type[i] == BD_EN && strong == BD_AL)
			type[i] = BD_AN;
	}
	/* W3: Arabic letters are right-to-left like Hebrew ones */
	for (i = 0; i < n; i++)
		if (type[i] == BD_AL)
			type[i] = BD_R;
	/* W4: one separator between numbers of a kind is a number */
	for (i = 1; i + 1 < n; i++)
		if ((type[i] == BD_ES && type[i - 1] == BD_EN &&
		     type[i + 1] == BD_EN) ||
		    (type[i] == BD_CS && type[i - 1] == type[i + 1] &&
		     (type[i - 1] == BD_EN || type[i - 1] == BD_AN)))
			type[i] = type[i - 1];
	/* W5: terminators next to a European number are numbers */
	for (i = 0; i < n; i++) {
		if (type[i] != BD_ET)
			continue;
		for (j = i; j < n && type[j] == BD_ET; j++)
			;
		if ((i && type[i - 1] == BD_EN) ||
		    (j < n && type[j] == BD_EN))
			for (; i < j; i++)
				type[i] = BD_EN;
		i = j - 1;
	}
	/* W6: the separators and terminators that are left are neutral */
	for (i = 0; i < n; i++)
		if (type[i] == BD_ET || type[i] == BD_ES || type[i] == BD_CS)
			type[i] = BD_ON;
	/* W7: a European number after left-to-right text is left to right */
	for (i = 0, strong = base; i < n; i++) {
		if (type[i] == BD_L || type[i] == BD_R)
			strong = type[i];
		else if (type[i] == BD_EN && strong == BD_L)
			type[i] = BD_L;
	}
	/* N1 and N2: neutrals between two of a direction are that
	 * direction (a number counts as right to left here), the rest
	 * are the paragraph's */
	for (i = 0; i < n; i++) {
		if (type[i] != BD_ON && type[i] != BD_WS)
			continue;
		for (j = i; j < n && (type[j] == BD_ON || type[j] == BD_WS); j++)
			;
		last = i ? type[i - 1] : base;
		dir = j < n ? type[j] : base;
		if (last == BD_EN || last == BD_AN)
			last = BD_R;
		if (dir == BD_EN || dir == BD_AN)
			dir = BD_R;
		for (; i < j; i++)
			type[i] = last == dir ? last : base;
		i = j - 1;
	}
	/* I1 and I2: the levels, in a paragraph of either direction */
	max = 0;
	for (i = 0; i < n; i++) {
		level[i] = type[i] == BD_R ? 1 :
		           type[i] == BD_L && base == BD_L ? 0 : 2;
		max = MAX(max, level[i]);
	}
	/* L2: turn around every stretch at a level, from the highest
	 * down to the lowest odd one */
	for (; max >= 1; max--) {
		for (i = 0; i < n; i++) {
			if (level[visual[i]] < max)
				continue;
			for (j = i; j < n && level[visual[j]] >= max; j++)
				;
			for (last = j - 1; i < last; i++, last--) {
				dir = visual[i];
				visual[i] = visual[last];
				visual[last] = dir;
			}
			i = j - 1;
		}
	}
	for (i = 0; i < n; i++)
		visual[i] += from;
	return 1;
}

/*
 * The same for a row. The lines of a frame part it: what is on each side of
 * one is a paragraph of its own, so the panes of tmux and the columns of a
 * table stay where they are.
 */
static int
bidivisual(const Rune *runes, int n, int *type, int *level, int *visual)
{
	int i, j, k, turned;

	for (i = 0; i < n && !isrtl(runes[i]); i++)
		;
	if (i == n)
		return 0;
	for (i = 0; i < n; i = j + 1) {
		for (j = i; j < n && !BETWEEN(runes[j], 0x2500, 0x259f); j++)
			;
		turned = bidipara(runes + i, j - i, type + i, level + i,
		                  visual + i);
		for (k = i; k <= j && k < n; k++) {
			if (!turned || k == j) {
				visual[k] = k;
				level[k] = 0;
			} else {
				visual[k] += i;
			}
		}
	}
	return 1;
}

/*
 * The shown column of the cell in logical column at, and the logical
 * column of the cell shown in column at: width[i] is the cells
 * character i takes (0 for the second half of a wide one). The
 * cursor and a click are on the glyph they are on, inside a
 * right-to-left word too. type, level and visual are room for n.
 */
static int
bidishowncol(const Rune *runes, const int *width, int n, int at,
             int *type, int *level, int *visual)
{
	int i, col = 0;

	if (!bidivisual(runes, n, type, level, visual))
		return at;
	for (i = 0; i < n && visual[i] != at; i++)
		col += width[visual[i]];
	return i < n ? col : at;
}

static int
bidilogicalcol(const Rune *runes, const int *width, int n, int at,
               int *type, int *level, int *visual)
{
	int i, col = 0;

	if (!bidivisual(runes, n, type, level, visual))
		return at;
	for (i = 0; i < n; i++) {
		if (at < col + width[visual[i]])
			return visual[i];
		col += width[visual[i]];
	}
	return at;
}
