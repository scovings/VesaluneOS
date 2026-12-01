#!/bin/sh
set -eu

archive=$1
digest=$2
url=$3
temporary=$(mktemp -- "${archive}.part.XXXXXX")
download_pid=

cleanup() {
    if [ -n "$download_pid" ]; then
        kill "$download_pid" 2>/dev/null || :
        wait "$download_pid" 2>/dev/null || :
    fi
    rm -f -- "$temporary"
}

trap cleanup EXIT
trap 'exit 1' HUP INT TERM

# Use all-error retries so HTTP 618 gets the same bounded retries as
# ordinary transient HTTP and transport errors.
curl -fL --retry 3 --retry-all-errors --retry-max-time 90 \
    --connect-timeout 10 --max-time 30 -o "$temporary" "$url" &
download_pid=$!
status=0
wait "$download_pid" || status=$?
download_pid=
[ "$status" -eq 0 ] || exit "$status"

printf '%s  %s\n' "$digest" "$temporary" | sha256sum -c -
mv -f -- "$temporary" "$archive"
