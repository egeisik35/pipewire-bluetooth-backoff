#!/bin/sh
# Build the patched Bluetooth plugin for the installed PipeWire: ./install.sh [remove]
set -eu
here=$(cd "$(dirname "$0")" && pwd)
dir=$HOME/.local/lib/bluez5-backoff
unit=$HOME/.config/systemd/user/wireplumber.service.d
plugin=bluez5/libspa-bluez5.so
restart="To apply it now: systemctl --user restart wireplumber"

if [ "${1-}" = remove ]; then
	rm -rf "$dir" "$unit/bluez5-backoff.conf"
	systemctl --user daemon-reload
	echo "Removed. $restart"
	exit
fi

version=$(pkg-config --modversion libpipewire-0.3)
system=$(pkg-config --variable=plugindir libspa-0.2)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
echo "Building the Bluetooth plugin of PipeWire $version"
curl -sfL -o source.tar "https://gitlab.freedesktop.org/pipewire/pipewire/-/archive/$version/pipewire-$version.tar.gz"
tar xf source.tar --strip-components=1

patched=
for patch in "$here"/patches/*.patch; do
	if patch -p1 --dry-run -s < "$patch" > /dev/null; then
		patch -p1 -s < "$patch"
		patched=yes
		break
	fi
done
if [ -z "$patched" ]; then
	echo "The patch does not fit PipeWire $version, nothing was changed." >&2
	exit 1
fi

if ! command -v meson > /dev/null; then
	python3 -m venv venv
	venv/bin/pip -q --disable-pip-version-check install meson
	PATH=$work/venv/bin:$PATH
fi
cp "$here"/src/* spa/plugins/bluez5/
meson setup build -Dbuildtype=release -Dauto_features=disabled -Dsession-managers='[]' \
	-Dexamples=disabled -Dtests=disabled -Dspa-plugins=enabled -Ddbus=enabled \
	-Dlibusb=enabled -Dudev=enabled -Dbluez5=enabled \
	-Dbluez5-backend-hsp-native=enabled -Dbluez5-backend-hfp-native=enabled \
	-Dc_args=-D_FORTIFY_SOURCE=3 -Dc_link_args=-Wl,-z,now > build.log 2>&1 &&
	ninja -C build "spa/plugins/$plugin" >> build.log 2>&1 || {
	tail -20 build.log >&2
	exit 1
}
strip --strip-unneeded "build/spa/plugins/$plugin"

rm -rf "$dir"
mkdir -p "$dir/plugins/bluez5" "$unit"
for path in "$system"/*; do
	[ "$path" = "$system/bluez5" ] || ln -s "$path" "$dir/plugins/"
done
ln -s "$system"/bluez5/* "$dir/plugins/bluez5/"
rm "$dir/plugins/$plugin"
install -m755 "build/spa/plugins/$plugin" "$dir/plugins/$plugin"
install -m755 "$here/run" "$dir/run"
echo "$here" > "$dir/source"
sha256sum "$system/$plugin" > "$dir/system.sha256"
printf '[Service]\nExecStart=\nExecStart=%%h/.local/lib/bluez5-backoff/run\n' > "$unit/bluez5-backoff.conf"
systemctl --user daemon-reload
echo "Installed for PipeWire $version. $restart"
