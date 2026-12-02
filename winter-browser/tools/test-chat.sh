set -eu
cd winter-browser
if test -f ../.github/qa-localmind/source.zip; then
    pkg=com.localmind.chat.beta
    adb install -r "$RUNNER_TEMP/localmind/app/build/outputs/apk/debug/app-debug.apk"
    adb push "$RUNNER_TEMP/smoke.gguf" /data/local/tmp/smoke.gguf
    adb shell "run-as $pkg mkdir -p files/models shared_prefs"
    adb shell "run-as $pkg sh -c 'cat > files/models/test.gguf' < /data/local/tmp/smoke.gguf"
    echo '<map><string name="mode">FILE</string><string name="format">gguf</string><string name="modelId">test</string></map>' |
        adb shell "run-as $pkg sh -c 'cat > shared_prefs/models.xml'"
    ./gradlew -PgeckoAbi=x86_64 -Pandroid.testInstrumentationRunnerArguments.paired=true :app:connectedDebugAndroidTest
else
    ./gradlew -PgeckoAbi=x86_64 :app:connectedDebugAndroidTest
fi
