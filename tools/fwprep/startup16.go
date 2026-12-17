// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"fmt"
	"os"
	"path/filepath"
	"reflect"

	"github.com/blacktop/go-plist"
)

// Stock iPhone14,7 / 20G81 job cache, saved verbatim by pruneLaunchdCache.
const phone16JobsSHA = "4c09a730c076e3bab1200cab8b1848fc8782fed5a64ba2507abaca3458da9f51"
const home16Path = "/usr/libexec/iwinter-home16"
const home16Key = "/System/Library/LaunchDaemons/dev.iwinter.home16.plist"

// Unlike the staged poster apps in data.go, this 20G81 provider is
// registered directly by launchd from CoreServices. Aegir needs an XR
// render target the guest driver cannot provide. With software rendering
// the extension repeatedly aborts during startup (nil array element).
// Leave the bundle and saved poster data intact. Only omit this one
// registration when it is identical to the validated factory entry.
const aegir16Key = "/System/Library/CoreServices/AegirProxyApp.app/PlugIns/AegirPoster.appex"

func omitAegir16(live, stock map[string]any) (string, bool) {
	extensions, _ := live["AppExtensions"].(map[string]any)
	original, _ := stock["AppExtensions"].(map[string]any)
	known, _ := original[aegir16Key].(map[string]any)
	if known["_executablePath"] != aegir16Key+"/AegirPoster" || extensions == nil {
		return "unavailable", false
	}
	entry, found := extensions[aegir16Key]
	if !found {
		return "omitted", false
	}
	if !reflect.DeepEqual(entry, known) {
		return "custom", false
	}
	delete(extensions, aegir16Key)
	return "omitted", true
}

func home16Job() map[string]any {
	return map[string]any{"Label": "dev.iwinter.home16", "ProgramArguments": []any{home16Path},
		"RunAtLoad": true, "ProcessType": "Background", "UserName": "mobile"}
}

// 20G81 PhotoAnalysis copies its XPC activity criteria and sets DASData
// in the resulting dictionary (return PC 0x1c45ef498). Pruning LaunchEvents
// leaves it without the criteria. Keep the system's own schedules, including
// the intentionally empty turboanalysis entry. dasd also schedules the
// initial poster store. Preserve the first-unlock/migration dependencies
// described in launchd.go and the old spelling of the font server label.
var startup16Labels = []string{
	"com.apple.photoanalysisd", "com.apple.dasd", "com.apple.managedconfiguration.profiled",
	"com.apple.nanoregistryd", "com.apple.fontservicesd", "com.apple.chronod",
}

func startup16Jobs(root, originalSHA string) (string, error) {
	base := filepath.Join(root, "System/Library/xpc")
	path := filepath.Join(base, "launchd.plist")
	original, err := os.ReadFile(path + ".orig")
	if err != nil {
		return "", err
	}
	if launchdChecksum(original) != originalSHA+"\n" {
		return "", fmt.Errorf("unknown original job cache")
	}
	raw, err := os.ReadFile(path)
	if err != nil {
		return "", err
	}
	var live, stock map[string]any
	if _, err = plist.Unmarshal(raw, &live); err != nil {
		return "", err
	}
	if _, err = plist.Unmarshal(original, &stock); err != nil {
		return "", err
	}
	jobs, ok := live["LaunchDaemons"].(map[string]any)
	source, valid := stock["LaunchDaemons"].(map[string]any)
	if !ok || !valid {
		return "", fmt.Errorf("incomplete job cache")
	}
	// Limit the migration to exact, known old definitions. Leave every
	// unrelated entry alone, including jobs local to an existing installation.
	aegir, changed := omitAegir16(live, stock)
	for _, label := range startup16Labels {
		key := "/System/Library/LaunchDaemons/" + label + ".plist"
		orig, ok := source[key].(map[string]any)
		if !ok || orig["Label"] != label {
			return "", fmt.Errorf("missing stock job %s", label)
		}
		before := make(map[string]any, len(orig))
		for k, v := range orig {
			before[k] = v
		}
		if label == "com.apple.chronod" {
			// launchdEagerLabels assumes RunAtLoad is already true. On 16 it is false.
			orig["RunAtLoad"] = true
		} else {
			delete(before, "KeepAlive")
			delete(before, "LaunchEvents")
			delete(before, "RunAtLoad")
		}
		if reflect.DeepEqual(jobs[key], orig) {
			continue
		}
		if !reflect.DeepEqual(jobs[key], before) {
			return "", fmt.Errorf("custom job %s", label)
		}
		jobs[key] = orig
		changed = true
	}
	helper, err := os.Lstat(filepath.Join(root, home16Path))
	haveHome := err == nil && helper.Mode().IsRegular() && helper.Mode()&0111 != 0
	want := home16Job()
	if old, ok := jobs[home16Key]; ok {
		if !reflect.DeepEqual(old, want) {
			return "", fmt.Errorf("custom Home job")
		}
		if !haveHome {
			delete(jobs, home16Key)
			changed = true
		}
	} else if haveHome {
		jobs[home16Key] = want
		changed = true
	}
	if changed {
		digest, err := os.ReadFile(filepath.Join(base, launchdCacheSumFile))
		if err != nil || string(digest) != launchdChecksum(raw) {
			return "", fmt.Errorf("modified live job cache")
		}
		out, err := plist.Marshal(live, plist.BinaryFormat)
		if err != nil {
			return "", err
		}
		var check map[string]any
		if _, err = plist.Unmarshal(out, &check); err != nil || !reflect.DeepEqual(check, live) {
			return "", fmt.Errorf("job cache round trip failed")
		}
		if err = writeLaunchdCache(path, out); err != nil {
			return "", err
		}
	}
	return fmt.Sprintf("XPC activities restored, chronod eager, home_monitor=%t aegir=%s", haveHome, aegir), nil
}
