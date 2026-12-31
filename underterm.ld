/*
 * The writable globals of the terminal itself, in two sections of their own.
 * The server keeps a copy of these for every terminal and puts one in place
 * when that terminal runs, so one process can host many terminals.
 */
SECTIONS {
	.tu_data : {
		__tu_data_start = .;
		wlobj/wl.o(.data .data.rel .data.rel.local .sdata)
		wlobj/term.o(.data .data.rel .data.rel.local .sdata)
		wlobj/graphics.o(.data .data.rel .data.rel.local .sdata)
		wlobj/hot.o(.data .data.rel .data.rel.local .sdata)
		__tu_data_end = .;
	}
	.tu_bss (NOLOAD) : {
		__tu_bss_start = .;
		wlobj/wl.o(.bss .sbss)
		wlobj/term.o(.bss .sbss)
		wlobj/graphics.o(.bss .sbss)
		wlobj/hot.o(.bss .sbss)
		__tu_bss_end = .;
	}
} INSERT AFTER .bss;
