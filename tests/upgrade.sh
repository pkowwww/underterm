#!/bin/sh
# underterm --upgrade (upgrade.sh) with a home, a GitHub and package managers
# made up here: what it installs, and that it changes nothing when it must not.
cd "$(dirname "$0")/.." || exit 1
script=$PWD/upgrade.sh
top=$(mktemp -d) || exit 1
trap 'rm -rf "$top"' EXIT
real=$PATH bad=0 n=0

# a program that says its version, as underterm -v and --update do
prog() { # file, version
	printf '#!/bin/sh\n[ "$1" = --update ] && { echo "windows now run %s"; exit; }\necho "$0 %s" >&2; exit 1\n' "$2" "$2" >"$1"
	chmod 755 "$1"
}
# release VERSION: what GitHub has
release() {
	name=underterm-$1-linux-x86_64
	mkdir -p "$top/$name"
	prog "$top/$name/underterm" "$1"
	prog "$top/$name/underterm-x11" "$1"
	cat >"$top/$name/install.sh" <<'I'
here=$(dirname "$0")
for p in underterm underterm-x11; do cp "$here/$p" "$HOME/.local/bin/$p.new"; mv -f "$HOME/.local/bin/$p.new" "$HOME/.local/bin/$p"; done
I
	tar -C "$top" -cJf "$top/web/$name.tar.xz" "$name"
	(cd "$top/web" && sha256sum "$name.tar.xz" >"$name.tar.xz.sha256")
	echo "$1" >"$top/web/newest"
}
fresh() { # a home with 1.7.3, and tools that say what the web folder says
	rm -rf "$top/home" "$top/web" "$top/tools"
	mkdir -p "$top/home/.local/bin" "$top/web" "$top/tools"
	prog "$top/home/.local/bin/underterm" 1.7.3
	prog "$top/home/.local/bin/underterm-x11" 1.7.3
	cat >"$top/tools/curl" <<I
#!/bin/sh
for a; do last=\$a; done
case \$last in
*/latest) [ -f "$top/web/newest" ] || exit 6
	printf %s "https://github.com/tarilka0gg/underterm/releases/tag/v\$(cat "$top/web/newest")"; exit ;;
esac
while [ \$# -gt 0 ]; do [ "\$1" = -o ] && out=\$2; shift; done
cp "$top/web/\${last##*/}" "\$out" 2>/dev/null || exit 22
I
	printf '#!/bin/sh\necho %s\n' x86_64 >"$top/tools/uname"
	for p in pacman apk dpkg rpm; do printf '#!/bin/sh\nexit 1\n' >"$top/tools/$p"; done
	chmod 755 "$top/tools"/*
}
# try NAME STATUS TEXT VERSION-AFTER [file of the program] [changed config.h]
try() {
	n=$((n + 1))
	text=$(HOME=$top/home XDG_CACHE_HOME= PATH=$top/tools:$real sh -c "$(cat "$script")" underterm \
		1.7.3 "${5:-$top/home/.local/bin/underterm}" "${6:-0}" 2>&1)
	got=$?
	now=$("$top/home/.local/bin/underterm" -v 2>&1 | sed 's/.* //')
	left=$(ls -A "$top/home/.cache" 2>/dev/null)
	case $text in *"$3"*) ok=1 ;; *) ok=0 ;; esac
	[ $got = "$2" ] && [ $ok = 1 ] && [ "$now" = "$4" ] && [ -z "$left" ] && return
	bad=$((bad + 1))
	echo "upgrade: $1: status $got (expected $2), version $now (expected $4), left: $left"
	echo "$text"
}

fresh; release 1.8.0
try "a newer release" 0 "windows now run 1.8.0" 1.8.0
fresh; release 1.10.0
try "1.10 is newer than 1.7" 0 "installed in" 1.10.0
fresh; release 1.8.0
try "started as underterm-x11" 0 "installed in" 1.8.0 "$top/home/.local/bin/underterm-x11"
mv "$top/home" "$top/moved"; ln -s moved "$top/home"; prog "$top/home/.local/bin/underterm" 1.7.3
try "a home that is a link" 0 "installed in" 1.8.0 "$top/moved/.local/bin/underterm"
rm -rf "$top/moved"
fresh; release 1.7.3
try "the newest already" 0 "is the newest version" 1.7.3
fresh; release 1.6.9
try "newer than the release" 0 "is newer than" 1.7.3
fresh
try "no network" 1 "cannot be reached" 1.7.3
fresh; release 1.8.0; echo '<html>' >"$top/web/newest"
try "an answer without a version" 1 "did not say" 1.7.3
fresh; release 1.8.0; rm "$top/web/underterm-1.8.0-linux-x86_64.tar.xz.sha256"
try "no checksum" 1 "could not be downloaded" 1.7.3
fresh; release 1.8.0; : >"$top/web/underterm-1.8.0-linux-x86_64.tar.xz.sha256"
try "an empty checksum" 1 "damaged" 1.7.3
fresh; release 1.8.0; echo x >>"$top/web/underterm-1.8.0-linux-x86_64.tar.xz"
try "a damaged archive" 1 "damaged" 1.7.3
fresh; release 1.8.0
printf '#!/bin/sh\necho "libc.so.6: version GLIBC_2.38 not found" >&2; exit 1\n' >"$top/underterm-1.8.0-linux-x86_64/underterm"
tar -C "$top" -cJf "$top/web/underterm-1.8.0-linux-x86_64.tar.xz" underterm-1.8.0-linux-x86_64
(cd "$top/web" && sha256sum *.xz >underterm-1.8.0-linux-x86_64.tar.xz.sha256)
try "one that does not start here" 1 "does not start on this system" 1.7.3
fresh; release 1.8.0
try "a config.h of its own" 1 "git pull" 1.7.3 "" 1
prog "$top/tools/underterm" 1.7.3
try "not from install.sh" 1 "is not from install.sh" 1.7.3 "$top/tools/underterm"
try "Nix" 1 "nix profile upgrade" 1.7.3 /nix/store/abc-underterm-1.7.3/bin/underterm
printf '#!/bin/sh\necho riscv64\n' >"$top/tools/uname"
try "a processor without a release" 1 "no release for riscv64" 1.7.3
for p in pacman:"sudo pacman -U underterm-1.8.0-1-x86_64.pkg.tar.zst" \
	apk:"apk add --allow-untrusted ./underterm-1.8.0-r0-x86_64.apk" dpkg:"package of dpkg" rpm:"package of rpm"; do
	fresh; release 1.8.0
	printf '#!/bin/sh\nexit 0\n' >"$top/tools/${p%%:*}"
	try "${p%%:*}" 1 "${p#*:}" 1.7.3
done

[ $bad = 0 ] || exit 1
echo "upgrade: $n cases as they should be"
