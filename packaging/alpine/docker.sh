#!/bin/sh
# Builds the package in a clean Alpine and tries it there:
#   docker run --rm -v "$PWD:/src" alpine:3.22 sh /src/packaging/alpine/docker.sh
# The oldest Alpine still supported: what is built there runs on the newer ones.
# The packages end up in packaging/alpine/out.
set -e
apk add -q alpine-sdk
adduser -D build
addgroup build abuild
mkdir /home/build/src
tar -C /src --exclude=./.git --exclude=./packaging/alpine/out -cf - . | tar -C /home/build/src -xf -
chown -R build /home/build
su build -c 'abuild-keygen -an' 2>/dev/null
find /home/build -name '*.rsa.pub' -exec cp {} /etc/apk/keys/ \;
su build -c 'cd ~/src/packaging/alpine && abuild -r'
mkdir -p /src/packaging/alpine/out
for f in $(find /home/build -name 'underterm*.apk'); do
	n=$(basename "$f" .apk)
	cp "$f" "/src/packaging/alpine/out/$n-$(apk --print-arch).apk"
done
apk add -q --allow-untrusted /src/packaging/alpine/out/underterm-[0-9]*.apk
apk add -q xvfb font-liberation
Xvfb :7 -screen 0 800x600x24 2>/dev/null &
sleep 2
DISPLAY=:7 timeout 30 underterm -e sh -c 'stty size >/tmp/size; readlink /proc/$PPID/exe >>/tmp/size'
cat /tmp/size
grep -q '^[1-9]' /tmp/size && grep -q underterm-x11 /tmp/size
ls -l /src/packaging/alpine/out
