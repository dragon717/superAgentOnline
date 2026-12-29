#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/inspection
make -j 4 BUILD="$dir" "$dir/af_inspect"
"$dir/af_inspect" "$@"
