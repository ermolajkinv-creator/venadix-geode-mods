"""Apply the Winter Loader source overlay to the pinned upstream Android launcher."""
from pathlib import Path
import shutil
import subprocess
import sys

UPSTREAM = "9178cc219226289515ad484484d53833812916c9"
here = Path(__file__).resolve().parent
root = Path(sys.argv[1]).resolve()
if subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip() != UPSTREAM:
    raise SystemExit("Incorrect upstream launcher revision")

def replace(path, old, new):
    file = root / path
    text = file.read_text()
    if text.count(old) != 1:
        raise ValueError(f"{path}: upstream context changed")
    file.write_text(text.replace(old, new))

package = "app/src/main/java/com/geode/launcher/"
replace("app/build.gradle.kts", 'applicationId = "com.geode.launcher"', 'applicationId = "dev.venadix.winterloader"')
replace("app/build.gradle.kts", 'versionName = "1.9.1"', 'versionName = "1.1.0"')
replace("app/src/main/res/values/strings.xml", 'translatable="false">Geode</string>', 'translatable="false">Winter Loader</string>')
replace("app/src/main/res/values/strings.xml", 'name="launcher_title">Geode<', 'name="launcher_title">Winter Loader<')
# Independently installed launchers must not compete for each other's deep links.
manifest = root / "app/src/main/AndroidManifest.xml"
manifest.write_text(manifest.read_text().replace('android:scheme="geode-launcher"', 'android:scheme="winter-loader"').replace('android:allowBackup="true"', 'android:allowBackup="false"'))
replace(package+"updater/ReleaseManager.kt",
        'return try {\n            releaseRepository.getLatestLauncherRelease()\n        } catch (e: Exception) {\n            sendError(e)\n            return null\n        }',
        'return null // Winter Loader distributes its APK separately from the Geode engine.')
replace(package+"MainActivity.kt", '            launchViewModel.beginLaunchFlow()','')
replace(package+"MainActivity.kt", '                        AltMainScreen(launchViewModel)', '''                        var startingGame by androidx.compose.runtime.saveable.rememberSaveable {
                            mutableStateOf(restartImmediately || launchArguments?.forceLaunch == true || loadFailureInfo != null)
                        }
                        if (startingGame) {
                            androidx.activity.compose.BackHandler {
                                launchViewModel.cancelLaunch(true)
                                startingGame = false
                            }
                            launchViewModel.beginLaunchFlow()
                            AltMainScreen(launchViewModel)
                        } else {
                            WinterHome(onPlay = { startingGame = true })
                        }''')
for path in (here / "src").glob("*"):
    shutil.copyfile(path, root / package / path.name)
assets = root / "app/src/main/assets"
assets.mkdir(exist_ok=True, parents=True)
shutil.copyfile(here.parent / "venadix-installer/packages/venadix.winter-loader.bundle", assets / "venadix.winter-loader.geode")
replace(package+"preferences/ApplicationIconActivity.kt", '${context.packageName.removeSuffix(".play")}.${iconData.component}', 'com.geode.launcher.${iconData.component}')
replace(package+"preferences/SettingsActivity.kt", 'geode-launcher://main/launch', 'winter-loader://main/launch')
tests = root / "app/src/test/java/com/geode/launcher"
tests.mkdir(parents=True,exist_ok=True)
shutil.copyfile(here/"test/ProfileTransferTest.kt", tests/"ProfileTransferTest.kt")
replace("app/build.gradle.kts", '    debugImplementation ("androidx.compose.ui:ui-tooling")', '    testImplementation("junit:junit:4.13.2")\n    debugImplementation ("androidx.compose.ui:ui-tooling")')
