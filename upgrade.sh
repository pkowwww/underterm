# underterm --upgrade: the newest release from GitHub, put in place of this one.
# It is inside the programs (upgrade.h) and starts only when it is asked for.
# $1 this version, $2 this program's file, $3 whether config.h was changed
have=$1 exe=$2 own=$3
url=https://github.com/tarilka0gg/underterm

say() { printf '%s\n' "$*"; }
fail() { say "underterm --upgrade: $*" >&2; exit 1; }
can() { command -v "$1" >/dev/null 2>&1; }

if can curl; then
	newest() {
		curl -fsS --proto =https --connect-timeout 15 --max-time 30 \
			-o /dev/null -w '%{redirect_url}' "$url/releases/latest"
	}
	get() {
		curl -fL --proto =https --connect-timeout 15 --speed-limit 1 --speed-time 30 \
			-sS -o "$2" "$1"
	}
elif can wget; then
	newest() { wget -T 15 -S --spider "$url/releases/latest" 2>&1; }
	get() { wget -T 30 -q -O "$2" "$1"; }
else
	fail "needs curl or wget to download"
fi

# github.com/.../releases/latest leads to .../releases/tag/vNEWEST
new=$(newest) || fail "GitHub cannot be reached, nothing was changed"
new=$(printf '%s\n' "$new" | sed -n 's|.*/underterm/releases/tag/v\([0-9][0-9.]*\).*|\1|p' | head -n 1)
[ -n "$new" ] || fail "GitHub did not say which version is the newest, nothing was changed"

# whether version $1 is older than $2
older() {
	[ "$1" != "$2" ] && awk -v a="$1" -v b="$2" 'BEGIN {
		n = split(a, x, "."); m = split(b, y, ".")
		for (i = 1; i <= n || i <= m; i++)
			if (x[i] + 0 != y[i] + 0)
				exit !(x[i] + 0 < y[i] + 0)
		exit 1
	}'
}
if ! older "$have" "$new"; then
	[ "$have" = "$new" ] && say "underterm $have is the newest version" ||
		say "underterm $have is newer than the newest release, $new"
	exit 0
fi

# What a package manager put there is for the package manager to change.
arch=$(uname -m)
byhand() {
	say "underterm $new is out, this is $have. $1"
	shift
	for line; do say "    $line"; done
	say "Open windows then go on as the new version with: underterm --update"
	exit 1
}
case $exe in
/nix/store/*)
	byhand "It came with Nix, which updates it:" "nix profile upgrade underterm" \
		"(or, in the folder of your flake: nix flake update underterm, and rebuild)" ;;
esac
if can pacman && pacman -Qqo "$exe" >/dev/null 2>&1; then
	f=underterm-$new-1-$arch.pkg.tar.zst
	[ "$arch" = x86_64 ] || byhand "It is a package of pacman; build the new one as this one was."
	byhand "It is a package of pacman, which updates it:" \
		"curl -LO $url/releases/download/v$new/$f" "sudo pacman -U $f"
elif can apk && apk info -q --who-owns "$exe" >/dev/null 2>&1; then
	f=underterm-$new-r0-$arch.apk
	byhand "It is a package of apk, which updates it:" \
		"wget $url/releases/download/v$new/$f" "doas apk add --allow-untrusted ./$f"
elif can dpkg && dpkg -S "$exe" >/dev/null 2>&1; then
	byhand "It is a package of dpkg: update it the way you installed it."
elif can rpm && rpm -qf "$exe" >/dev/null 2>&1; then
	byhand "It is a package of rpm: update it the way you installed it."
fi

# Only what install.sh installs is replaced, at the place it installs it.
bin=$HOME/.local/bin
[ "$exe" -ef "$bin/underterm" ] || [ "$exe" -ef "$bin/underterm-x11" ] ||
	byhand "This one, $exe, is not from install.sh, which puts it in $bin. The new version:" \
		"$url/releases/latest"
[ "$own" = 0 ] ||
	byhand "This one was built with a config.h of its own, which a release does not have. In its source:" \
		"git pull && make" "(then install it as before)"
case $arch in
x86_64 | aarch64) ;;
*) byhand "There is no release for $arch; build it from the source:" "$url#build" ;;
esac
for p in tar xz sha256sum; do
	can $p || fail "needs $p, nothing was changed"
done

name=underterm-$new-linux-$arch
mkdir -p "${XDG_CACHE_HOME:=$HOME/.cache}" &&
	tmp=$(mktemp -d "$XDG_CACHE_HOME/underterm-upgrade.XXXXXX") ||
	fail "no folder to download to, nothing was changed"
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

say "underterm $have -> $new"
say "downloading $name.tar.xz"
for f in "$name.tar.xz" "$name.tar.xz.sha256"; do
	get "$url/releases/download/v$new/$f" "$tmp/$f" ||
		fail "$f could not be downloaded, nothing was changed"
done
want=$(sed -n '1s/^\([0-9a-f]\{64\}\) .*/\1/p' "$tmp/$name.tar.xz.sha256")
is=$(sha256sum "$tmp/$name.tar.xz" | cut -d ' ' -f 1)
[ -n "$want" ] && [ "$want" = "$is" ] ||
	fail "the download is damaged (its SHA-256 is another), nothing was changed"
tar -xJf "$tmp/$name.tar.xz" -C "$tmp" || fail "the archive cannot be unpacked, nothing was changed"

starts() { "$1" -v 2>&1 | grep -q 'underterm[-x1]* [0-9][0-9.]*$'; }

# Each program that starts here now has to start as the new version too: it may
# need a newer glibc or a library that is not there.
for p in underterm underterm-x11; do
	starts "$bin/$p" || continue
	out=$("$tmp/$name/$p" -v 2>&1)
	case $out in
	*" $new") ;;
	*) say "$out" >&2; fail "$p $new does not start on this system, nothing was changed; it can be built here: $url#build" ;;
	esac
done

sh "$tmp/$name/install.sh" >"$tmp/log" 2>&1 || { cat "$tmp/log" >&2; fail "install.sh failed"; }
say "installed in $bin; what is new: $url/releases/tag/v$new"
if starts "$bin/underterm"; then
	"$bin/underterm" --update
fi
