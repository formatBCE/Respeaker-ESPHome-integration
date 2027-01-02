#!/usr/bin/env bash
# Lays out the GitHub Pages site in public/. Each device gets the stable
# firmware in <device>/ and the incubator firmware in <device>/incubator/.
#   collect-sites.sh stable|incubator
# artifacts/site-<device>[-incubator]/ holds what this run built for its
# channel. A deploy replaces the whole site, so the other channel comes from
# the site archives of its latest GitHub release.
# <device>/beta/ gets the stable firmware too: there is no beta channel now, but
# a device with firmware up to 2027.1.0b4 can still read its manifest there.
# Needs GH_TOKEN and REPO. Run it from the repository root.
set -euo pipefail

[ $# -eq 1 ] || { echo "usage: $0 stable|incubator" >&2; exit 2; }
CHANNEL=$1
here=$(dirname "$0")

SRC_STABLE=$(bash "$here/latest-tag.sh" stable)
SRC_INCUBATOR=$(bash "$here/latest-tag.sh" incubator)
case "$CHANNEL" in
  stable) SRC_STABLE=artifacts ;;
  incubator) SRC_INCUBATOR=artifacts ;;
  *) echo "::error::Unknown channel '$CHANNEL'."; exit 1 ;;
esac
test -n "$SRC_STABLE" || { echo "::error::No stable release. Publish a stable release first."; exit 1; }

DEVICES=$(ls artifacts | sed -E 's/^site-//; s/-incubator$//' | sort -u)
test -n "$DEVICES" || { echo "::error::No site artifacts."; exit 1; }

# put <artifacts or a release tag> <subpath under each device> [-incubator]
put() {
  local d s
  for d in $DEVICES; do
    s=site-$d${3:-}
    mkdir -p "public/$d$2"
    if [ "$1" = artifacts ]; then
      cp -R "artifacts/$s/." "public/$d$2/"
      continue
    fi
    # The same release can serve two subpaths.
    if [ ! -f "releases/$1/$s.tar.gz" ]; then
      gh release download "$1" --repo "$REPO" --pattern "$s.tar.gz" --dir "releases/$1" \
        || { echo "::error::Release $1 has no $s.tar.gz."; exit 1; }
    fi
    tar -xzf "releases/$1/$s.tar.gz" -C "public/$d$2"
  done
}

mkdir public
cp site/index.html public/
echo "stable: $SRC_STABLE, incubator: $SRC_INCUBATOR"
put "$SRC_STABLE" ""
put "$SRC_STABLE" /beta
put "$SRC_INCUBATOR" /incubator -incubator
find public -type f | sort
