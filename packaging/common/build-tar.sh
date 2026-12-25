#!/bin/bash
# build-tar.sh: source archive state_explorer-VERSION.tar.gz of the tree of the clone this script lies in,
# for the ebuild; used by install-gentoo.sh and test-ebuild.sh. VERSION is the VERSION of project() in CMakeLists.txt.
# Git is not run: the archive reflects the files of the clone without .git, build and CMakeUserPresets.json (local
# files of the clone). Reproducible: sorted names, fixed times, owners and modes, so the same files give the same sum.
# Scope: writes only DIR/state_explorer-VERSION.tar.gz and prints its path.
# Usage: build-tar.sh DIR
set -euo pipefail

if [[ $# -ne 1 || ! -d "$1" ]]; then
  echo "usage: build-tar.sh DIR (an existing directory for the archive)" >&2
  exit 2
fi
clone="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
version="$(sed -n 's/^ *VERSION \([0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\)$/\1/p' "$clone/CMakeLists.txt" | head -n 1)"
if [[ -z "$version" ]]; then
  echo "build-tar.sh: no line 'VERSION N.N.N' in $clone/CMakeLists.txt" >&2
  exit 3
fi
top="state_explorer-$version"
tar --create --directory="$clone" --format=gnu --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner \
  --mode=u=rwX,go=rX --no-acls --no-xattrs --no-selinux --anchored --exclude=./.git \
  --exclude=./build --exclude=./CMakeUserPresets.json \
  --transform="flags=r;s,^\\.,$top," . | gzip -n -9 > "$1/$top.tar.gz"
echo "$1/$top.tar.gz"
