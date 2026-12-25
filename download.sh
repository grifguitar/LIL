#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
data="$root/data"
mirror=https://www.cse.cuhk.edu.hk/mlsys/gre
checksum() {
    case "$1" in
        books64) echo c71eb78eebb746f0e525e47d3d7e6b097f680c45cf17f1ead1d1f22a8950f939 ;;
        osm64) echo 1d1f5681cbfcd3774de112533dccc4065b58b74adf09684e9ad47298d1caa9e0 ;;
        wiki64) echo 097f218d6fc55d93ac3b5bdafc6f35bb34f027972334e929faea3da8198ea34d ;;
        fb64) echo 22d5fd6f608e528c2ab60b77d4592efa5765516b75a75350f564feb85d573415 ;;
        *) return 1 ;;
    esac
}

if [[ $# == 1 && $1 == all ]]; then
    set -- books64 osm64 wiki64 fb64
fi
if (( $# == 0 )); then
    echo "Usage: $0 all | books64 osm64 wiki64 fb64" >&2
    exit 2
fi
for id in "$@"; do
    checksum "$id" >/dev/null || { echo "Unknown dataset: $id" >&2; exit 2; }
done

verify() {
    local result
    if command -v sha256sum >/dev/null; then
        result=$(sha256sum < "$2") || return 1
    else
        result=$(shasum -a 256 < "$2") || return 1
    fi
    [[ ${result%% *} == "$(checksum "$1")" ]]
}

download() (
    local id=$1 target="$data/$1"
    if [[ -f "$target" ]] && verify "$id" "$target"; then
        echo "$id OK"
        exit 0
    fi
    tmp=$(mktemp "$data/.$id.XXXXXXXX")
    trap 'rm -f -- "$tmp"' EXIT
    curl --proto '=https' --fail --location --retry 3 --progress-bar "$mirror/${id%64}" -o "$tmp"
    if ! verify "$id" "$tmp"; then
        echo "SHA-256 mismatch: $id" >&2
        exit 1
    fi
    [[ ! -d "$target" ]] || { echo "Directory exists: $target" >&2; exit 1; }
    mv -f "$tmp" "$target"
    echo "$id OK"
)

mkdir -p "$data"
for id in "$@"; do
    download "$id"
done
