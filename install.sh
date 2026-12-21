#!/usr/bin/env bash
set -euo pipefail

DEPS_ONLY=0
BUILD_WLROOTS=0
for arg in "$@"; do
  case "$arg" in
    --deps-only) DEPS_ONLY=1 ;;
    --build-wlroots) BUILD_WLROOTS=1 ;;
  esac
done

echo "==> Detecting Linux package manager..."
if command -v pacman >/dev/null 2>&1; then
  sudo pacman -S --needed --noconfirm \
    gcc make pkgconf wayland wayland-protocols wlroots0.20 \
    pixman libxkbcommon gdk-pixbuf2 cairo \
    gtk4 glib2 librsvg \
    networkmanager bluez bluez-utils pipewire wireplumber \
    playerctl cava curl wl-clipboard \
    ttf-jetbrains-mono-nerd adobe-source-han-sans-cn-fonts
elif command -v apt-get >/dev/null 2>&1; then
  sudo apt-get update
  sudo apt-get install -y \
    gcc make pkg-config meson ninja-build \
    libwayland-dev wayland-protocols \
    libpixman-1-dev libxkbcommon-dev libgdk-pixbuf-2.0-dev libcairo2-dev \
    libgtk-4-dev libglib2.0-dev librsvg2-dev \
    network-manager bluez pipewire wireplumber \
    playerctl cava curl wl-clipboard fonts-noto-cjk
elif command -v dnf >/dev/null 2>&1; then
  sudo dnf install -y \
    gcc make pkgconf-pkg-config meson ninja-build \
    wayland-devel wayland-protocols-devel \
    pixman-devel libxkbcommon-devel gdk-pixbuf2-devel cairo-devel \
    gtk4-devel glib2-devel librsvg2-devel \
    NetworkManager bluez pipewire wireplumber \
    playerctl cava curl wl-clipboard google-noto-sans-cjk-fonts
elif command -v zypper >/dev/null 2>&1; then
  sudo zypper install -y \
    gcc make pkg-config meson ninja \
    wayland-devel wayland-protocols-devel \
    libpixman-1-0-devel libxkbcommon-devel gdk-pixbuf-devel cairo-devel \
    gtk4-devel glib2-devel librsvg-devel \
    NetworkManager bluez pipewire wireplumber \
    playerctl cava curl wl-clipboard noto-sans-cjk-fonts
elif command -v apk >/dev/null 2>&1; then
  sudo apk add \
    gcc make pkgconf meson ninja \
    wayland-dev wayland-protocols \
    pixman-dev libxkbcommon-dev gdk-pixbuf-dev cairo-dev \
    gtk4.0-dev glib-dev librsvg-dev \
    networkmanager bluez pipewire wireplumber \
    playerctl cava curl wl-clipboard font-noto-cjk
else
  echo "Unsupported package manager. Install GTK4, Cairo, Wayland, wlroots-0.20 and runtime tools manually."
  exit 1
fi

if ! pkg-config --exists wlroots-0.20; then
  echo "==> Notice: wlroots-0.20 not found via pkg-config."
  if [ "$BUILD_WLROOTS" -eq 1 ]; then
    echo "==> Building wlroots 0.20 from source..."
    TMPW="$(mktemp -d)"
    trap 'rm -rf "$TMPW"' EXIT
    git clone --depth 1 --branch 0.20.0 https://gitlab.freedesktop.org/wlroots/wlroots.git "$TMPW/wlroots"
    meson setup "$TMPW/build" "$TMPW/wlroots" --prefix=/usr/local
    ninja -C "$TMPW/build"
    sudo ninja -C "$TMPW/build" install
    sudo ldconfig
  else
    echo "    Re-run with: ./install.sh --build-wlroots"
    exit 1
  fi
fi

if [ "$DEPS_ONLY" -eq 0 ]; then
  echo "==> Building SH70..."
  make -j"$(nproc)"
  echo "==> Done! Binaries: kasumi, kasumi-bar, kasumi-files"
fi
