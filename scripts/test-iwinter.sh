#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
D=build/iwinter
mkdir -p "$D/test"
javac --release 11 -d "$D/test" app/src/dev/iwinter/panel/{PhoneDisplay,SileoDownload,SileoBootstrap,IosFileTree}.java \
  tests/android/PhoneDisplayTest.java tests/host/SileoBootstrapTest.java
java -cp "$D/test" dev.iwinter.panel.SileoBootstrapTest
java -cp "$D/test" dev.iwinter.panel.PhoneDisplayTest modes > "$D/modes"
g++ -std=c++20 -O1 -Ikernel tests/host/dyldconfigtest.cpp -o "$D/dyldconfigtest"
"$D/dyldconfigtest"
g++ -std=c++20 -O1 -Ikernel tests/host/identitytest.cpp kernel/identity.cpp kernel/path.cpp kernel/darwin.cpp -o "$D/identitytest"
mapfile -t profiles < <(tr ' ' '\n' < "$D/modes" | sed '/^$/d')
"$D/identitytest" "${profiles[@]}" > "$D/identity.log"
python3 tests/host/test_iwinter.py
python3 scripts/check-translations.py --require-complete values-ru
python3 tests/android/test_translations.py
(umask 022; cd tools/fwprep; ./with-apfs.sh test ./...)
echo "iWinter tests passed."
