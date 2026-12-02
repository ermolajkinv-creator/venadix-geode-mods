#!/usr/bin/env bash
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
target=${1:?Pass an empty directory for the Android build}
mkdir -p "$target"
target=$(cd "$target" && pwd)
[[ -z "$(ls -A "$target")" ]]
flutter create --platforms android --project-name winterchat --org gmd.wintersnow --no-pub "$target"
cd "$target"
rm -f test/widget_test.dart analysis_options.yaml
mkdir -p lib/winter lib/frontend/widgets lib/core/storage
cp "$repo"/lib/winter/*.dart lib/winter/
cp "$repo"/lib/frontend/widgets/springy_tap.dart lib/frontend/widgets/
cp "$repo"/lib/core/storage/message_revisions.dart lib/core/storage/
cp "$repo"/winter_demo/pubspec.yaml .
cp "$repo"/winter_demo/test/*.dart test/
cp "$repo"/LICENSE LICENSE
cat > lib/main.dart <<'DART'
import 'winter/entry.dart' as app;
Future<void> main() => app.main();
DART
python3 - <<'PY'
from pathlib import Path
p=Path('android/app/src/main/AndroidManifest.xml')
s=p.read_text().replace('xmlns:android=', 'xmlns:tools="http://schemas.android.com/tools" xmlns:android=',1)
s=s.replace('<application','<uses-permission android:name="android.permission.INTERNET" tools:node="remove"/>\n    <application android:allowBackup="false"',1)
s=s.replace('android:label="winterchat"','android:label="Winter Chat"').replace('@mipmap/ic_launcher','@drawable/winter_icon')
p.write_text(s)
PY
cp "$repo"/winter_demo/winter_icon.xml android/app/src/main/res/drawable/winter_icon.xml
flutter pub get
