#!/bin/sh
# Build NiKom SRPM and binary RPM from the current git HEAD.
#
# Usage: ./scripts/build-rpm.sh [version]

set -eu

VERSION="${1:-2.6.1}"
REPO_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TOPDIR=$(mktemp -d /tmp/nikom-rpmbuild.XXXXXX)

mkdir -p "$TOPDIR/BUILD" "$TOPDIR/BUILDROOT" "$TOPDIR/RPMS" \
         "$TOPDIR/SOURCES" "$TOPDIR/SPECS" "$TOPDIR/SRPMS"

git -C "$REPO_DIR" archive --format=tar.gz --prefix="nikom-${VERSION}/" \
  -o "$TOPDIR/SOURCES/nikom-${VERSION}.tar.gz" HEAD

cp "$REPO_DIR/packaging/rpm/nikom.spec" "$TOPDIR/SPECS/nikom.spec"

GIT_HASH=$(git -C "$REPO_DIR" rev-parse --short HEAD)
rpmbuild --define "_topdir $TOPDIR" --define "git_hash $GIT_HASH" \
  -ba "$TOPDIR/SPECS/nikom.spec"

printf '\nBuilt packages in %s:\n' "$TOPDIR"
find "$TOPDIR/SRPMS" "$TOPDIR/RPMS" -type f | sort
