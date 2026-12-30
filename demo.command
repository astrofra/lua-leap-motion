#!/bin/sh
set -eu
cd "$(dirname "$0")"
for dir in . ../install/lua-leap-motion installs; do
    if [ -f "$dir/leap.so" ]; then
        cd "$dir"
        break
    fi
done
if [ ! -f leap.so ]; then
    echo "Run demo.command from the CMake install folder containing leap.so." >&2
    exit 1
fi

# Prefer the adjacent HARFANG runtime in a shared install directory.
for host in ../lua/hg_lua/lua lua5.4 lua; do
    if "$host" -E -e 'assert(_VERSION == "Lua 5.4")' >/dev/null 2>&1; then
        exec "$host" -E examples/hands.lua "$@"
    fi
done
echo "Lua 5.4 is required. Put lua5.4 on PATH or run examples/hands.lua with your Lua 5.4 host." >&2
exit 1
