#!/bin/sh
set -eu
cd -- "$(dirname -- "$0")"
make
exec ../blastem/blastem doom_bsp.md "$@"
