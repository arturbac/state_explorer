#!/bin/bash
# Build of the state_explorer package on Arch Linux from a clone of the repository; the installation is
# a separate pacman -U of the built package (the script installs nothing).
#
# Usage: build-arch.sh (no arguments), as a regular account (makepkg refuses root). The source tree is the clone
# holding this script (two levels above packaging/arch).
#
# Steps: packaging/arch/PKGBUILD is copied into a temporary directory; the source tree is packed without .git and
# build into the local archive state_explorer-VERSION.tar of PKGBUILD (git is not run, so a clone of
# another account works and uncommitted changes of the clone are part of the build); missing dependencies of
# PKGBUILD (depends, makedepends, checkdepends; pacman -T) end the script with exit code 1 and one line
# `pacman -S --needed PACKAGES`; makepkg downloads the archives of the CPM dependencies of PKGBUILD into the cache
# when missing, checks their sums and builds the package with its tests (check) without network. The output of the
# build goes to the terminal and to CACHE/logs/VERSION-TIME.log; the log stays when the build fails (its path is
# printed) and is removed after a successful build. The built package goes to CACHE and the last line is the
# command of its installation. The package of the previous version stays in CACHE as the way back
# (pacman -U CACHE/FILE). The version comes from pkgver and pkgrel of PKGBUILD.
# CACHE: ${XDG_CACHE_HOME:-$HOME/.cache}/state_explorer (built packages; sources-arch: downloaded archives of
# PKGBUILD; logs: logs of failed builds). The build runs in a temporary directory, removed at the end.
set -euo pipefail

if [[ $# -ne 0 ]]; then
  echo "usage: build-arch.sh (no arguments; the source tree is the clone holding this script)" >&2
  exit 2
fi
package=state_explorer
source_tree="$(realpath -- "$(dirname -- "$(realpath -- "${BASH_SOURCE[0]}")")/../..")"

cache="${XDG_CACHE_HOME:-$HOME/.cache}/$package"
mkdir -p "$cache/sources-arch" "$cache/logs"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT

# 1. PKGBUILD, its version and its dependencies
cp -- "$source_tree/packaging/arch/PKGBUILD" "$work/PKGBUILD"
version="$(bash -c 'source "$1"; printf "%s-%s" "$pkgver" "$pkgrel"' _ "$work/PKGBUILD")"
pkgver="${version%-*}"
mapfile -t dependencies < <(bash -c \
  'source "$1"; printf "%s\n" "${depends[@]}" "${makedepends[@]}" "${checkdepends[@]}"' _ "$work/PKGBUILD")

# 2. Copy of the source tree as the local archive of PKGBUILD
mkdir -p "$work/tree/$package-$pkgver"
tar -C "$source_tree" --exclude-vcs --exclude=./build --exclude=./CMakeUserPresets.json -cf - . | tar -C "$work/tree/$package-$pkgver" -xf -
tar -C "$work/tree" -cf "$work/$package-$pkgver.tar" "$package-$pkgver"
rm -rf -- "$work/tree"

# 3. Dependencies: the missing ones as one pacman line
missing="$(pacman -T "${dependencies[@]}" | tr '\n' ' ' | sed -E 's/ $//' || true)"
if [[ -n "$missing" ]]; then
  echo "build-arch.sh: missing dependencies; nothing built. Installation of them:" >&2
  echo "pacman -S --needed $missing" >&2
  exit 1
fi

# 4. Build with the tests; the log stays only after a failure
log="$cache/logs/$version-$(date +%Y%m%d-%H%M%S).log"
if ! (cd "$work" && SRCDEST="$cache/sources-arch" PKGDEST="$work/packages" makepkg --noconfirm) 2>&1 \
  | tee -- "$log"; then
  echo "build-arch.sh: build of $package $version failed; nothing built; log: $log" >&2
  exit 1
fi
rm -- "$log"

# 5. The package in the cache and the command of its installation (makepkg may also build a -debug package; only
# the program package goes to the cache)
built="$(cd "$work" && PKGDEST="$work/packages" makepkg --packagelist | grep -F -- "/$package-$version-")"
file="$(basename -- "$built")"
cp -- "$built" "$cache/$file"
echo "build-arch.sh: $package $version built: $cache/$file"
echo "installation: pacman -U $cache/$file"
