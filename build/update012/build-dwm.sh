#!/bin/sh
set -eu
# Run inside the extracted upstream dwm 6.8 source tree with compiler and X11 development headers.
cp config.def.h config.h
sed -i 's/"st", NULL/"kitty", NULL/' config.h
make
