#!/bin/sh
# Model tests of the terminal core (term.c without a window) and checks of the
# Wayland picture routines against reference results. Run from the top
# folder: make check
set -e
cd "$(dirname "$0")/.."
[ -f config.h ] || cp config.def.h config.h
out=tests/bin
mkdir -p "$out"
cc=${CC:-cc}
flags='-O1 -w -I. -Itests -DVERSION=\"0\" -D_XOPEN_SOURCE=600'

# The programs are built at the same time, and then run at the same time: what
# each says is shown in order, and the first that fails ends this.
jobs=
build() { # name, extra flags and libraries
	name=$1; shift
	(eval "$cc $flags -o $out/$name tests/$name.c hot.c $* -lm -lutil -lz") >"$out/$name.log" 2>&1 &
	jobs="$jobs $!:$name"
}
run() { # name, what to run
	name=$1; shift
	(limit "$@") >"$out/$name.log" 2>&1 &
	jobs="$jobs $!:$name"
}
limit() { # one that stands still says where, if it was built to
	timeout -s ABRT -k 5 60 "$@" || { r=$?; [ $r != 124 ] || echo "stands still: $*"; return $r; }
}
finish() {
	bad=
	for j in $jobs; do
		wait "${j%%:*}" || bad="$bad ${j#*:}"
		cat "$out/${j#*:}.log"
	done
	jobs=
	[ -z "$bad" ] || { echo "failed:$bad" >&2; exit 1; }
}

build bidi
build model-stream
build model-history
build model-draw
build model-emoji
build model-join "-g -fsanitize=address,undefined"
build model-parse
build pump-check -pthread
build tty-check -pthread
build settle
sed -n '/^\/\* types used in config.h/,/^\/\* config.h for applying/p' front.h | grep -v '^#include\|^static.*(const Arg \*);\|^void search' >"$out/settings-types.h"
{ sed -n '/^static int boldbright/,/^static int wheellines/p' front.h; sed -n '/^match(/,/^}/p' front.c | sed '1i static int'; } >"$out/settings-vars.h"
build settings "-g -fsanitize=address,undefined -fno-sanitize-recover=undefined" \
	"-DHISTSIZE=$(sed -n 's/^HISTSIZE = //p' config.mk)" "$(pkg-config --cflags --libs fontconfig)"
build model-follow "-O1 -g -fsanitize=address,undefined"
build hot-check "-O1 -g -D_GNU_SOURCE -fsanitize=address,undefined"
build model-find "-g -fsanitize=address,undefined"
pix="$(pkg-config --cflags --libs pixman-1)"
sed -n '/^\/\* b over a by f of 256/,/^ \* The pixmap (pw x ph/p' wl-port/grwl.h | head -n -2 >"$out/scaler.h"
build scaler-check "$pix"
build over-row-check
sed -n '/^#define BOXES/,/^#if defined(WAYLAND)/p' front.c | head -n -1 >"$out/box.h"
build box-check "-g -fsanitize=address,undefined"
sed -n '/^wblend(/,/^#endif/{p}' wl-port/shim.c | sed '1i static inline uint32_t' >"$out/mask-row.h"
sed -n '/^grwl_lerp(/,/^ \* For `count` pixels/p' wl-port/grwl.h | sed '1i static inline uint32_t' | head -n -2 >>"$out/mask-row.h"
build mask-row-check
build model-graphics "-D_GNU_SOURCE -g -fsanitize=address,undefined -fno-sanitize-recover=undefined" \
	"$(pkg-config --cflags --libs pixman-1 libpng zlib)"

finish

# random escape-sequence streams: the screen must end the same as it always has
streams() {
	limit "$out/model-stream" 5000 >"$out/streams" || return 1
	[ "$(wc -l <"$out/streams")" = 5000 ] || { echo "model-stream: ended early"; return 1; }
	sum=$(md5sum <"$out/streams" | cut -d' ' -f1)
	want=$(cat tests/model-stream.md5)
	[ "$sum" = "$want" ] || { echo "model-stream: $sum, expected $want"; return 1; }
	echo "model-stream: 5000 streams as recorded"
}
(streams) >"$out/model-stream.log" 2>&1 &
jobs="$jobs $!:model-stream"
run upgrade sh tests/upgrade.sh
run bidi "$out/bidi"
run model-history "$out/model-history" 600
run model-draw "$out/model-draw" 1000
run model-emoji "$out/model-emoji"
run model-join env ASAN_OPTIONS=detect_leaks=0 "$out/model-join"
run model-parse "$out/model-parse"
run tty-check "$out/tty-check"
run settle "$out/settle"
run model-find "$out/model-find"
run model-follow env ASAN_OPTIONS=detect_leaks=0:handle_abort=1:detect_stack_use_after_return=0 "$out/model-follow"
for i in 1 2 3; do
	run hot-check$i env ASAN_OPTIONS=detect_leaks=0:detect_stack_use_after_return=0 "$out/hot-check" 150 $i
done
run settings "$out/settings"
run scaler-check "$out/scaler-check"
run over-row-check "$out/over-row-check"
run box-check "$out/box-check"
run model-graphics env ASAN_OPTIONS=hard_rss_limit_mb=2000 "$out/model-graphics"
finish
# (these two look at the clock)
run pump-check "$out/pump-check"
finish
run mask-row-check "$out/mask-row-check"
finish
echo "all checks passed"
