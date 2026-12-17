// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"bytes"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"

	"github.com/blacktop/go-plist"
)

// Optional real input is read only. The test runs both the old prune and the
// upgrade in a temporary directory, just as on an already installed phone.
func TestStartup16(t *testing.T) {
	t.Run("generated", func(t *testing.T) {
		jobs := map[string]any{"unrelated": map[string]any{"Label": "unrelated", "MachServices": map[string]any{"service": true}}}
		for _, l := range startup16Labels {
			j := map[string]any{"Label": l, "LaunchEvents": map[string]any{"com.apple.xpc.activity": map[string]any{"sample": map[string]any{"Priority": "Maintenance"}}}}
			if l == "com.apple.chronod" {
				j["RunAtLoad"] = false
			}
			jobs["/System/Library/LaunchDaemons/"+l+".plist"] = j
		}
		extensions := map[string]any{
			aegir16Key: map[string]any{"_executablePath": aegir16Key + "/AegirPoster"},
			"other":    map[string]any{"_executablePath": "/OtherPoster"},
		}
		raw, err := plist.Marshal(map[string]any{"LaunchDaemons": jobs, "AppExtensions": extensions}, plist.BinaryFormat)
		if err != nil {
			t.Fatal(err)
		}
		checkStartup16(t, raw, strings.TrimSpace(launchdChecksum(raw)))
	})
	t.Run("20G81", func(t *testing.T) {
		p := os.Getenv("IWINTER_16_JOBS")
		if p == "" {
			t.Skip("set IWINTER_16_JOBS to the original 20G81 launchd.plist")
		}
		raw, err := os.ReadFile(p)
		if err != nil {
			t.Fatal(err)
		}
		checkStartup16(t, raw, phone16JobsSHA)
	})
}

func checkStartup16(t *testing.T, raw []byte, sha string) {
	root := t.TempDir()
	path := filepath.Join(root, "System/Library/xpc/launchd.plist")
	write := func(p string, data []byte) {
		if err := os.MkdirAll(filepath.Dir(p), 0755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(p, data, 0755); err != nil {
			t.Fatal(err)
		}
	}
	read := func(p string) []byte {
		b, e := os.ReadFile(p)
		if e != nil {
			t.Fatal(e)
		}
		return b
	}
	parse := func(b []byte) map[string]any {
		var doc map[string]any
		if _, e := plist.Unmarshal(b, &doc); e != nil {
			t.Fatal(e)
		}
		return doc["LaunchDaemons"].(map[string]any)
	}
	write(path, raw)
	version, _ := plist.Marshal(map[string]any{"ProductVersion": "16.6.1", "ProductBuildVersion": "20G81"}, plist.BinaryFormat)
	write(filepath.Join(root, "System/Library/CoreServices/SystemVersion.plist"), version)
	if err := pruneLaunchdCache(root); err != nil {
		t.Fatal(err)
	}
	old := read(path)
	before := parse(old)
	const photo = "/System/Library/LaunchDaemons/com.apple.photoanalysisd.plist"
	if before[photo].(map[string]any)["LaunchEvents"] != nil {
		t.Fatal("did not reproduce v15 pruning")
	}
	if _, err := startup16Jobs(root, "wrong"); err == nil || !bytes.Equal(old, read(path)) {
		t.Fatal("unrecognized original accepted")
	}
	write(path, append(old, 1))
	if _, err := startup16Jobs(root, sha); err == nil || !bytes.Equal(append(old, 1), read(path)) {
		t.Fatal("modified file overwritten")
	}
	write(path, old)
	if s, e := startup16Jobs(root, sha); e != nil || !strings.Contains(s, "home_monitor=false aegir=omitted") {
		t.Fatal(s, e)
	}
	if parse(read(path))[home16Key] != nil {
		t.Fatal("registered missing helper")
	}
	write(filepath.Join(root, home16Path), []byte("test only"))
	if s, e := startup16Jobs(root, sha); e != nil || !strings.Contains(s, "home_monitor=true") {
		t.Fatal(s, e)
	}
	after := read(path)
	// Simulate upgrading a root which already has all the 0.10.17
	// startup jobs, but still lists the crashing provider.
	var origDoc, doc map[string]any
	if _, err := plist.Unmarshal(raw, &origDoc); err != nil {
		t.Fatal(err)
	}
	if _, err := plist.Unmarshal(after, &doc); err != nil {
		t.Fatal(err)
	}
	extensions := doc["AppExtensions"].(map[string]any)
	original := origDoc["AppExtensions"].(map[string]any)
	aegir, ok := original[aegir16Key]
	if !ok {
		t.Fatal("missing factory Aegir entry")
	}
	delete(original, aegir16Key)
	if !reflect.DeepEqual(original, extensions) {
		t.Fatal("other extensions changed or Aegir still registered")
	}
	extensions[aegir16Key] = aegir
	previous, err := plist.Marshal(doc, plist.BinaryFormat)
	if err != nil || writeLaunchdCache(path, previous) != nil {
		t.Fatal("could not stage old startup cache")
	}
	if s, e := startup16Jobs(root, sha); e != nil || !strings.Contains(s, "home_monitor=true aegir=omitted") {
		t.Fatal(s, e)
	}
	after = read(path)
	var updated map[string]any
	if _, err := plist.Unmarshal(after, &updated); err != nil || !reflect.DeepEqual(updated["AppExtensions"], original) {
		t.Fatal("extension-only upgrade failed", err)
	}
	fixed, stock := parse(after), parse(raw)
	if !reflect.DeepEqual(fixed[home16Key], home16Job()) || len(fixed) != len(before)+1 {
		t.Fatal("unexpected job list")
	}
	if !reflect.DeepEqual(fixed[photo], stock[photo]) {
		t.Fatal("photo XPC criteria")
	}
	for key, v := range before {
		l := v.(map[string]any)["Label"]
		expected := v
		for _, name := range startup16Labels {
			if name == l {
				expected = stock[key]
			}
		}
		if l == "com.apple.chronod" {
			expected.(map[string]any)["RunAtLoad"] = true
		}
		if !reflect.DeepEqual(expected, fixed[key]) {
			t.Fatalf("unexpected change to %s", key)
		}
	}
	if _, err := startup16Jobs(root, sha); err != nil || !bytes.Equal(after, read(path)) || !bytes.Equal(raw, read(path+".orig")) {
		t.Fatal("repeated refresh", err)
	}
	t.Logf("%d jobs, original preserved, second refresh unchanged", len(fixed))
	extensions[aegir16Key] = map[string]any{"_executablePath": aegir16Key + "/AegirPoster", "user": true}
	custom, err := plist.Marshal(doc, plist.BinaryFormat)
	if err != nil || writeLaunchdCache(path, custom) != nil {
		t.Fatal("could not stage custom extension")
	}
	if s, e := startup16Jobs(root, sha); e != nil || !strings.Contains(s, "aegir=custom") || !bytes.Equal(custom, read(path)) {
		t.Fatal("overwrote a custom entry", s, e)
	}
}
