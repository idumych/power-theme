#!/bin/sh
# Build powertheme_<version>-1_<arch>.deb on VitruvianOS (V\OS), a BeOS-like
# OS based on Linux.
#
#   make && sh packaging/deb/build-deb.sh <icons-dir> [<version>]
#
# <icons-dir> is the ClassicOS 2000 icon theme (tools/build-icon-theme.py).
#
# The window decorators and control looks use private classes of app_server
# and libbe, so they only fit the V\OS build they were compiled for. The
# package has them built for the V\OS it is built on (prebuilt/BUILT_FOR
# names it), which Power Theme uses on that build only; on any other, such
# as a nightly, its "Build add-ons..." builds them from the source here.
set -eu

icons=${1:?usage: build-deb.sh <icons-dir> [<version>]}
version=${2:-1.3.3}
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
build=$root/build/vos
arch=$(dpkg --print-architecture)
export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-$(git -C "$root" log -1 --format=%ct 2>/dev/null || date +%s)}"

for f in "$build/PowerTheme" "$build/PowerShelf" \
		"$build/data/PowerTheme/build-decorators.sh" "$icons/index.theme"; do
	[ -e "$f" ] || { echo "missing $f (run make first)" >&2; exit 1; }
done
for tool in rc xres resattr dpkg-deb python3; do
	command -v "$tool" >/dev/null 2>&1 || { echo "no $tool" >&2; exit 1; }
done
vos=$(dpkg-query -W -f='${Version}' vos | sed 's/-[^-]*$//')

# the add-ons, built for this V\OS
prebuilt=$build/prebuilt
rm -rf "$prebuilt"
sh "$build/data/PowerTheme/build-decorators.sh" --dest="$prebuilt" \
	| grep -E '^(ERROR|STEP 100)' || true
[ -d "$prebuilt/decorators" ] && [ -d "$prebuilt/control_look" ] \
	|| { echo "the add-ons didn't build" >&2; exit 1; }
echo "$vos" > "$prebuilt/BUILT_FOR"

pkg=$build/deb/powertheme_${version}-1_$arch
rm -rf "$build/deb"
data=$pkg/system/data
mkdir -p "$pkg/DEBIAN" "$pkg/system/apps" "$pkg/usr/bin" \
	"$data/deskbar/menu/Applications" "$data/themes" "$data/icons" \
	"$pkg/usr/share/fonts/truetype/powertheme" \
	"$pkg/usr/share/powertheme" "$pkg/usr/share/doc/powertheme"
install -m 0755 "$build/PowerTheme" "$build/PowerShelf" "$pkg/system/apps/"
ln -s /system/apps/PowerTheme "$pkg/usr/bin/powertheme"
ln -s /system/apps/PowerTheme "$data/deskbar/menu/Applications/Power Theme"
cp -R "$root/data/themes/." "$data/themes/"
# keeps the icon theme's aliases as symbolic links
cp -R "$icons" "$data/icons/ClassicOS2000"
cp -R "$root/data/icons/NineIconsRedux" "$root/data/icons/elementary" \
	"$root/data/icons/NeXT" "$root/data/icons/Workbench" "$data/icons/"
# the Amiga theme's pixel font; V\OS's app_server reads /usr/share/fonts
cp "$root"/data/fonts/*.ttf "$pkg/usr/share/fonts/truetype/powertheme/"
cp -R "$build/data/PowerTheme" "$data/PowerTheme"
cp "$root/data/PowerTheme/icon-map" "$data/PowerTheme/"
cp -R "$prebuilt" "$data/PowerTheme/prebuilt"

# dpkg drops extended attributes, where V\OS keeps the apps' signatures:
# empty stand-ins carry them in a tarball, for postinst to copy over
stage=$build/deb/attrs
mkdir -p "$stage/system/apps"
type=534d494d$(printf '%s' application/x-vnd.Be-elfexecutable | od -A n -t x1 | tr -d ' \n')00
for app in PowerTheme:Themes PowerShelf:PowerShelf; do
	rsrc=$build/${app#*:}.rsrc
	app=${app%%:*}
	: > "$stage/system/apps/$app"
	resattr -O -o "$stage/system/apps/$app" "$rsrc"
	python3 -c 'import os,sys; os.setxattr(sys.argv[1], "user.beos.BEOS:TYPE", bytes.fromhex(sys.argv[2]))' \
		"$stage/system/apps/$app" "$type"
done
tar --xattrs --xattrs-include='user.*' --owner=0 --group=0 --numeric-owner \
	--mtime="@$SOURCE_DATE_EPOCH" -cf "$pkg/usr/share/powertheme/apps_attrs.tar" \
	-C "$stage" ./system/apps/PowerTheme ./system/apps/PowerShelf

cp "$root/LICENSE" "$pkg/usr/share/doc/powertheme/copyright"
gzip -9n -c "$root/README.md" > "$pkg/usr/share/doc/powertheme/README.md.gz"
install -m 0755 "$here/postinst" "$pkg/DEBIAN/postinst"

size=$(du -sk --apparent-size --exclude=DEBIAN "$pkg" | cut -f1)
cat > "$pkg/DEBIAN/control" <<EOF
Package: powertheme
Version: ${version}-1
Architecture: $arch
Maintainer: idumych <idumych@users.noreply.github.com>
Installed-Size: $size
Depends: vos (>= 0.6.3), vos (<< 0.7~), libc6, libstdc++6, attr
Recommends: g++, git
Section: x11
Priority: optional
Homepage: https://github.com/idumych/power-theme
Description: theme manager with window borders, controls and icon themes
 Power Theme switches the look of VitruvianOS, a BeOS-like OS based on
 Linux, between themes, and back: window borders, controls, colours,
 fonts, wallpaper and freedesktop icon themes. It reads Theme Manager
 themes too.
 .
 The window borders and controls come built for VitruvianOS $vos. On
 any other build, such as a nightly, Power Theme's "Build add-ons..."
 builds them for it, with g++ and git.
EOF
(cd "$pkg" && find . -type f ! -path './DEBIAN/*' -printf '%P\0' \
	| sort -z | xargs -0 md5sum) > "$pkg/DEBIAN/md5sums"
find "$pkg" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +
chmod -R u+rwX,go+rX,go-w "$pkg"

out=$root/powertheme_${version}-1_$arch.deb
dpkg-deb --root-owner-group -Zxz --build "$pkg" "$out"
echo "$out (add-ons built for vos $vos)"
