#!/bin/bash
# test-ebuild.sh: test of the ebuild of state_explorer before a release, without installation in the system: temporary
# overlay, DISTDIR and PORTAGE_TMPDIR in a new directory /tmp/state_explorer-test.*, ebuild and metadata.xml of the
# clone, digest (downloads the public CPM dependencies of SRC_URI), `ebuild … clean test install` with USE=test (build,
# tests of the package in src_test, image), then a check of the image: usr holds only the headers, one static library
# with its CMake package and the documentation.
# Source: the clone this script lies in (packaging/common/build-tar.sh, the same archive as for install-gentoo.sh); git
# is not run.
# Scope: only the new directory in /tmp.
# Usage: test-ebuild.sh (no arguments, a regular account).
# Way back: removal of the printed test directory.
set -euo pipefail

if [[ $# -ne 0 ]]; then
  echo "usage: test-ebuild.sh (no arguments; tests the ebuild with the files of the clone)" >&2
  exit 2
fi
clone="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
package="dev-cpp/state_explorer"

work="$(mktemp -d /tmp/state_explorer-test.XXXXXX)"
echo "test directory: $work"
mkdir -p "$work/overlay/metadata" "$work/overlay/profiles" "$work/overlay/$package" "$work/distfiles" "$work/tmp"
printf 'masters = gentoo\nthin-manifests = true\n' > "$work/overlay/metadata/layout.conf"
echo state_explorer-test > "$work/overlay/profiles/repo_name"
archive="$("$clone/packaging/common/build-tar.sh" "$work/distfiles")"
version="$(basename -- "$archive" .tar.gz)"
version="${version#state_explorer-}"
ebuild_name="state_explorer-$version.ebuild"
cp -- "$clone/packaging/gentoo/$package/$ebuild_name" "$clone/packaging/gentoo/$package/metadata.xml" \
  "$work/overlay/$package/"

gentoo_repo="$(portageq get_repo_path / gentoo)"
PORTAGE_REPOSITORIES="$(printf '[DEFAULT]\nmain-repo = gentoo\n[gentoo]\nlocation = %s\n[state_explorer-test]\nlocation = %s\nmasters = gentoo\n' \
  "$gentoo_repo" "$work/overlay")"
export PORTAGE_REPOSITORIES
export PORTAGE_TMPDIR="$work/tmp"
export DISTDIR="$work/distfiles"
# Files of the test image belong to the user running the test (as in the tests of Portage itself).
PORTAGE_INST_UID="$(id -u)"
PORTAGE_INST_GID="$(id -g)"
export PORTAGE_INST_UID PORTAGE_INST_GID
export USE="test"
export FEATURES="test"

ebuild "$work/overlay/$package/$ebuild_name" digest clean test install

image="$work/tmp/portage/$package-$version/image"
# lib64 is the library directory of the profiles of amd64
actual="$(cd "$image/usr" && find . -mindepth 1 -maxdepth 2 -not -path './share/*' -printf '%P\n' | LC_ALL=C sort | tr '\n' ' ')"
expected="include include/state_explorer lib64 lib64/cmake lib64/libstate_explorer.a share "
if [[ "$actual" != "$expected" ]]; then
  echo "test-ebuild.sh: usr in the image: '$actual', expected: '$expected'" >&2
  exit 1
fi
for file in include/state_explorer/explore.hpp lib64/cmake/state_explorer/state_explorerConfig.cmake \
  lib64/cmake/state_explorer/state_explorerConfigVersion.cmake; do
  if [[ ! -f "$image/usr/$file" ]]; then
    echo "test-ebuild.sh: no usr/$file in the image" >&2
    exit 1
  fi
done
echo "OK: state_explorer-$version, image $image"
