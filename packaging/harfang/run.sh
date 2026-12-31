#!/bin/sh
set -eu
cd -P -- "$(dirname -- "$0")"
script="$PWD/input_leap_motion.lua"
cd "Harfang Leap Motion.app/Contents/Resources"
exec ../MacOS/lua -E -e '
    local dir = arg[0]:match("^(.*/)")
    package.path = dir .. "?.lua;" .. dir .. "?/init.lua"
    package.cpath = "../Frameworks/?.so"
    print("HARFANG 3D  /  Hand tracking by Ultraleap")
' "$script" "$@"
