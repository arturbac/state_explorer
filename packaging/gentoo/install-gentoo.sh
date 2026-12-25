#!/bin/bash
# install-gentoo.sh: installation as a system package from the clone this script lies in, in the version of the clone.
# Usage: install-gentoo.sh (as root, no arguments).
# Steps: source archive of the clone into DISTDIR (packaging/common/build-tar.sh), ebuild and metadata.xml into the
# overlay, digest (downloads the public CPM dependencies of SRC_URI missing in DISTDIR), binary copy of another
# installed version (quickpkg, the way back), emerge of exactly this version (emerge asks before the installation),
# check of the installed version.
# A new version: git pull (or checkout of a tag) in the clone and this script again. Git is not run here.
# Scope: DISTDIR, PKGDIR, /usr/local/portage/overlay/dev-cpp/state_explorer, installation of the package.
# The ebuild has KEYWORDS="~amd64": without accepting ~amd64 for the package emerge reports it as masked.
# Way back: emerge --unmerge dev-cpp/state_explorer (first installation), or the command with the
# binary copy printed before emerge.
set -euo pipefail

if [[ $# -ne 0 ]]; then
  echo "usage: install-gentoo.sh (as root, no arguments; installs the version of the clone)" >&2
  exit 2
fi
overlay=/usr/local/portage/overlay
package=dev-cpp/state_explorer
clone="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
if [[ "$(id -u)" -ne 0 ]]; then
  echo "install-gentoo.sh: run as root; nothing changed" >&2
  exit 2
fi
if [[ ! -d "$overlay/metadata" ]]; then
  echo "install-gentoo.sh: no overlay $overlay (directory metadata/ missing); nothing changed" >&2
  exit 2
fi

work="$(mktemp -d -t state_explorer.XXXXXX)"
trap 'rm -rf -- "$work"' EXIT
archive="$("$clone/packaging/common/build-tar.sh" "$work")"
name="$(basename -- "$archive")"
version="${name#state_explorer-}"
version="${version%.tar.gz}"
ebuild_name="state_explorer-$version.ebuild"
source_dir="$clone/packaging/gentoo/$package"
target_dir="$overlay/$package"
if [[ ! -f "$source_dir/$ebuild_name" ]]; then
  echo "install-gentoo.sh: no $source_dir/$ebuild_name for the version of CMakeLists.txt; nothing changed" >&2
  exit 3
fi

distdir="$(portageq distdir)"
if [[ -e "$distdir/$name" ]] && ! cmp -s "$archive" "$distdir/$name"; then
  echo "install-gentoo.sh: $distdir/$name was made from other files of the same version; nothing changed." \
    "After a deliberate change of the clone remove that file and run the script again" >&2
  exit 3
fi
install -m 644 -- "$archive" "$distdir/$name"
echo "archive: $distdir/$name"

mkdir -p "$target_dir"
install -m 644 -- "$source_dir/$ebuild_name" "$source_dir/metadata.xml" "$target_dir/"
echo "ebuild: $target_dir/$ebuild_name"
ebuild "$target_dir/$ebuild_name" digest

# portageq best_version prints an empty line when the package is not installed
installed="$(portageq best_version / "$package")"
if [[ -n "$installed" && "$installed" != "$package-$version" ]]; then
  if ! quickpkg "=$installed"; then
    echo "install-gentoo.sh: binary copy of $installed failed; emerge not run, installation unchanged" >&2
    exit 3
  fi
  echo "way back to the previous version: emerge --usepkgonly --oneshot =$installed"
fi

emerge -av "=$package-$version"

installed="$(portageq best_version / "$package")"
if [[ "$installed" != "$package-$version" ]]; then
  echo "install-gentoo.sh: installed: '$installed', expected '$package-$version'" >&2
  exit 3
fi
echo "installed: $installed"
