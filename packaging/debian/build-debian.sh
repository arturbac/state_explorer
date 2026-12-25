#!/bin/bash
# Build of the package libstate-explorer-dev on Debian with libstdc++ 15 or newer (Debian 13 has 14), clang 22 and Boost
# 1.91 from a clone of the repository; the installation is a separate apt-get install of the built package (the script
# installs nothing).
#
# Usage: build-debian.sh (no arguments). The source tree is the clone holding this script (two levels above
# packaging/debian).
#
# Steps: the source tree is copied without .git and build into a temporary directory (git is not run, so a clone
# of another account works and uncommitted changes of the clone are part of the build); the archives of the
# dependencies listed in packaging/debian/dependencies.sha256 (sum, component, address) are downloaded into the cache
# directory when missing, checked by their sums and unpacked into the component directories of the copy; missing
# build dependencies (dpkg-checkbuilddeps, and Boost: libboost*-dev of any version, the version is checked by configure)
# end the script with exit code 1 and one line `apt-get install PACKAGES`; dpkg-buildpackage -b builds the package with
# its tests without network. The output of the build goes to the terminal and to CACHE/logs/VERSION-TIME.log; the log
# stays when the build fails (its path is printed) and is removed after a successful build. The built package goes to
# CACHE and the last line is the command of its installation (the same version already installed: --reinstall). The
# package of the previous version stays in CACHE as the way back (apt-get install --allow-downgrades CACHE/FILE.deb).
# The version comes from packaging/debian/changelog.
# CACHE: ${XDG_CACHE_HOME:-$HOME/.cache}/state_explorer (built packages; dependencies: downloaded archives, named by
# their sum; logs: logs of failed builds). The build runs in a temporary directory, removed at the end.
set -euo pipefail

if [[ $# -ne 0 ]]; then
  echo "usage: build-debian.sh (no arguments; the source tree is the clone holding this script)" >&2
  exit 2
fi
package=libstate-explorer-dev
source_tree="$(realpath -- "$(dirname -- "$(realpath -- "${BASH_SOURCE[0]}")")/../..")"

cache="${XDG_CACHE_HOME:-$HOME/.cache}/state_explorer"
mkdir -p "$cache/dependencies" "$cache/logs"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT

# 1. Copy of the source tree, debian/ from packaging/debian
tree="$work/$package"
mkdir -p "$tree"
tar -C "$source_tree" --exclude-vcs --exclude=./build --exclude=./CMakeUserPresets.json -cf - . | tar -C "$tree" -xf -
cp -r -- "$tree/packaging/debian" "$tree/debian"
deb_version="$(dpkg-parsechangelog -l "$tree/debian/changelog" -S Version)"

# 2. Dependencies: download when missing, check the sum (also of a file already in the cache)
while read -r sum component url; do
  file="$cache/dependencies/$sum"
  if [[ ! -f "$file" ]]; then
    curl -fsSL --proto '=https' -o "$file.part" -- "$url"
    mv -- "$file.part" "$file"
  fi
  if ! printf '%s  %s\n' "$sum" "$file" | sha256sum -c --quiet -; then
    echo "build-debian.sh: $url differs from its sum $sum ($file); nothing built" >&2
    exit 1
  fi
  mkdir -p "$tree/$component"
  if [[ "$url" == *.tar.gz ]]; then
    tar -xzf "$file" -C "$tree/$component" --strip-components=1
  else
    # a single file (CPM.cmake)
    cp -- "$file" "$tree/$component/$(basename -- "$url")"
  fi
done < "$tree/packaging/debian/dependencies.sha256"

# 3. Build dependencies: the missing ones as one apt-get line (names without versions, restrictions, alternatives)
missing=""
boost_status="$(dpkg-query -W -f='${Status}\n' libboost-dev 'libboost[0-9]*-dev' 2>/dev/null || true)"
if [[ "$boost_status" != *"install ok installed"* ]]; then
  missing="libboost-dev"
fi
if ! checked="$(cd "$tree" && dpkg-checkbuilddeps 2>&1)"; then
  # Debian 13 reports "error: unmet build dependencies:"; the capital U form is accepted as well
  unmet="$(sed -n 's/.*[Uu]nmet build dependencies: //p' <<< "$checked")"
  if [[ -z "$unmet" ]]; then
    echo "$checked" >&2
    echo "build-debian.sh: dpkg-checkbuilddeps failed; nothing built" >&2
    exit 1
  fi
  names="$(sed -E -e 's/\([^)]*\)//g' -e 's/<[^>]*>//g' -e 's/\[[^]]*\]//g' -e 's/[[:space:]]*\|[[:space:]]*[^[:space:]]+//g' \
    <<< "$unmet" | tr -s '[:space:]' ' ' | sed -E 's/^ //; s/ $//')"
  missing="${missing:+$missing }$names"
fi
if [[ -n "$missing" ]]; then
  echo "build-debian.sh: missing build dependencies; nothing built. Installation of them:" >&2
  echo "apt-get install $missing" >&2
  exit 1
fi

# 4. Build with the tests; the log stays only after a failure
log="$cache/logs/$deb_version-$(date +%Y%m%d-%H%M%S).log"
if ! (cd "$tree" && dpkg-buildpackage -b -uc) 2>&1 | tee -- "$log"; then
  echo "build-debian.sh: build of $package $deb_version failed; nothing built; log: $log" >&2
  exit 1
fi
rm -- "$log"

# 5. The package in the cache and the command of its installation
deb="${package}_${deb_version}_$(dpkg-architecture -q DEB_HOST_ARCH).deb"
cp -- "$work/$deb" "$cache/$deb"
installed="$(dpkg-query -W -f='${Version}' "$package" 2>/dev/null || true)"
reinstall=""
if [[ "$installed" == "$deb_version" ]]; then
  reinstall="--reinstall "
fi
echo "build-debian.sh: $package $deb_version built: $cache/$deb"
echo "installation: apt-get install $reinstall$cache/$deb"
echo "(a note N: of apt about the user _apt and the unsandboxed download is expected for a package in the home directory)"
