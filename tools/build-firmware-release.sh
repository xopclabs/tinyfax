#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 || ! $1 =~ ^[a-zA-Z0-9][a-zA-Z0-9._-]{0,30}$ ]]; then
    printf 'Usage: %s <release-tag> <output-directory>\n' "$0" >&2
    exit 2
fi

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
mkdir -p -- "$2"
output=$(cd -- "$2" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$repo/firmware"
IDF_TARGET=esp32s3 IDF_COMPONENT_MANAGER=1 idf.py -B "$work/build" -DSDKCONFIG="$work/sdkconfig" \
    -DTINYFAX_RELEASE_TAG="$1" -DTINYFAX_USB_PREVIEW=OFF build
install -m 0644 "$work/build/tinyfax.bin" "$output/tinyfax-esp32s3.bin"
