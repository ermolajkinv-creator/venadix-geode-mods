// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"bytes"
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"testing"

	apfs "github.com/blacktop/go-apfs"
	"github.com/blacktop/go-plist"
)

func TestSlideV3(t *testing.T) {
	b := make([]byte, 8192+28)
	m := mapping{size: 8192, sfoff: 8192, sfsize: 28}
	s := b[8192:]
	le.PutUint32(s, 3)
	le.PutUint32(s[4:], 4096)
	le.PutUint32(s[8:], 2)
	le.PutUint64(s[16:], 0x180000000)
	le.PutUint16(s[24:], 16)
	le.PutUint16(s[26:], 0xffff)
	le.PutUint64(b[16:], (1<<63)|(3<<51)|0x7654)
	le.PutUint64(b[40:], (0xa5<<43)|0x181234567)
	n, err := applySlide(b, m)
	if err != nil || n != 2 || le.Uint64(b[16:]) != 0x180007654 || le.Uint64(b[40:]) != 0xa500000181234567 {
		t.Fatal(n, err)
	}
	for _, off := range []uint16{3, 4096, 4088} {
		le.PutUint16(s[24:], off)
		le.PutUint64(b[4088:], 1<<51)
		if _, err := applySlide(b, m); err == nil {
			t.Fatalf("accepted malformed chain at %d", off)
		}
	}
}

func TestPhone16IPSWPlan(t *testing.T) {
	f := firmwares[phone16Device]
	parts := f.members()
	if len(parts) != 4 || parts[0].size != 49769 || parts[1].stored || parts[2].stored || !parts[3].stored || f.ipswSize != 6767482449 {
		t.Fatal(parts)
	}
	if !firmwares[phoneDevice].members()[1].stored {
		t.Fatal("modern OS image must still be stored")
	}
	if l, ok := patchesByCache[phone16CacheUUID]; !ok || len(l) != 0 {
		t.Fatal("20G81 needs its own patch selection")
	}
}

// Optional integration test. Inputs stay read-only and outside the source tree.
// The system subset keeps the test small. Both cryptexes and the actual cache
// preparation are exercised in full. No ARM executable runs on the test host.
func TestPhone16Components(t *testing.T) {
	dir := os.Getenv("IWINTER_16_IMAGES")
	if dir == "" {
		t.Skip("set IWINTER_16_IMAGES to the directory of unpacked 20G81 members")
	}
	fw := firmwares[phone16Device]
	work, err := os.MkdirTemp(os.Getenv("IWINTER_16_TMP"), "iwinter-test-")
	if err != nil {
		t.Fatal(err)
	}
	defer os.RemoveAll(work)
	root := filepath.Join(work, "root")
	keep := []string{
		"sbin/launchd", "sbin/newfs_apfs", "usr/lib/dyld",
		"System/Library/Filesystems/apfs.fs/newfs_apfs",
		"System/Library/CoreServices/SystemVersion.plist",
		"System/Library/CoreServices/SpringBoard.app/SpringBoard",
		"System/Library/xpc/launchd.plist", "System/Cryptexes/App", "System/Cryptexes/OS",
	}
	options := extractOptions{filter: func(rel string, entries []apfs.Entry) []apfs.Entry {
		return slices.DeleteFunc(entries, func(e apfs.Entry) bool {
			name := filepath.Join(rel, e.Name)
			for _, k := range keep {
				if name == k || strings.HasPrefix(k, name+"/") {
					return false
				}
			}
			return true
		})
	}}
	unpack := func(name, dst string, opts extractOptions) {
		im, err := openImage(filepath.Join(dir, name))
		if err != nil {
			t.Fatal(err)
		}
		defer im.Close()
		if err = extract(im, "", dst, opts, nil); err != nil {
			t.Fatal(err)
		}
		t.Log("read", name)
	}
	unpack(fw.systemImage, root, options)
	osdir := filepath.Join(root, "private/preboot/Cryptexes/OS")
	cache := filepath.Join(osdir, iosCacheDir)
	unpack(fw.cryptexImage, osdir, installOptions(osdir, false, iosCacheDir))
	unpack(fw.appCryptexImage, filepath.Join(root, "private/preboot/Cryptexes/App"), extractOptions{})
	for _, k := range keep {
		if _, err := os.Stat(filepath.Join(root, k)); err != nil {
			t.Fatal(err)
		}
	}
	if err := validatePhone16(root, cache); err != nil {
		t.Fatal(err)
	}
	header, err := os.Open(filepath.Join(cache, "dyld_shared_cache_arm64e"))
	if err != nil {
		t.Fatal(err)
	}
	buf := make([]byte, 512)
	_, err = header.ReadAt(buf, 0)
	header.Close()
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("dyld header %#x, dyld %#x, entry %#x, dynamic %#x + %#x", le.Uint32(buf[16:]),
		le.Uint64(buf[0x78:]), le.Uint64(buf[0x80:]), le.Uint64(buf[0x1f0:]), le.Uint64(buf[0x1f8:]))
	if err := patchCache(cache); err != nil {
		t.Fatal(err)
	}
	if len(activePatches) > 0 {
		t.Fatal("cross-version patches")
	}
	if err := installRegistry(root, filepath.Join(dir, fw.deviceTree)); err != nil {
		t.Fatal(err)
	}
	id, err := os.ReadFile(filepath.Join(root, registryDir, identityFile))
	if err != nil || !strings.Contains(string(id), "os_build=20G81") {
		t.Fatal("missing identity", err)
	}
	registry, err := os.ReadFile(filepath.Join(root, registryDir, registryFile))
	if err != nil || !strings.Contains(string(registry), "Darwin Kernel Version 22.6.0") {
		t.Fatal("wrong registry version", err)
	}
	// Exercise the host portion of Data preparation on a pre-existing disk fixture.
	// Formatting a new disk via newfs_apfs requires the ARM64 runtime on Android.
	disks := filepath.Join(work, "disks")
	if err := os.Mkdir(disks, 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(disks, "disk0s1"), []byte("fixture"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := prepareData(root, "", false); err != nil {
		t.Fatal(err)
	}
	migration, err := os.ReadFile(filepath.Join(root, "private/var/mobile/Library/Preferences/com.apple.migration.plist"))
	if err != nil || !strings.Contains(string(migration), "20G81") {
		t.Fatal("wrong migration build", err)
	}
}

func TestPhone16FlowAgent(t *testing.T) {
	root := t.TempDir()
	path := filepath.Join(root, phone16IDSPath)
	if err := os.MkdirAll(filepath.Dir(path), 0755); err != nil {
		t.Fatal(err)
	}
	domain := map[string]map[string]bool{"IDSNWFlowAgent": {"Enabled": true}, "Other": {"Enabled": true}}
	original, err := plist.Marshal(domain, plist.BinaryFormat)
	if err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(path, original, 0644); err != nil {
		t.Fatal(err)
	}
	if s, err := phone16FlowAgent(root, phone16IDSSHA); err != nil || s != "custom domain unchanged" {
		t.Fatal(s, err)
	}
	hash := fmt.Sprintf("%x", sha256.Sum256(original))
	// Android denies creation of hard links to app files. A separate
	// inode also protects a backup from future in-place edits.
	before, err := os.Stat(path)
	if err != nil {
		t.Fatal(err)
	}
	const suffix = ".iwinter-original"
	for range 2 {
		if s, err := phone16FlowAgent(root, hash); err != nil || s != "disabled" {
			t.Fatal(s, err)
		}
		data, err := os.ReadFile(path)
		if err != nil {
			t.Fatal(err)
		}
		var got map[string]map[string]bool
		if _, err := plist.Unmarshal(data, &got); err != nil {
			t.Fatal(err)
		}
		if value, ok := got["IDSNWFlowAgent"]["Enabled"]; !ok || value || !got["Other"]["Enabled"] || len(got) != 2 {
			t.Fatal(got)
		}
		if b, err := os.ReadFile(path + ".iwinter-original"); err != nil || !bytes.Equal(b, original) {
			t.Fatal("original not preserved")
		}
	}
	backup, err := os.Stat(path + suffix)
	if err != nil || os.SameFile(before, backup) {
		t.Fatal("backup must be an independent copy", err)
	}
	// A crash after writing a complete backup is safe to retry.
	if err := os.WriteFile(path, original, 0644); err != nil {
		t.Fatal(err)
	}
	if s, err := phone16FlowAgent(root, hash); err != nil || s != "disabled" {
		t.Fatal(s, err)
	}

	// Preserve unrelated backups, even of identical length, and refuse links.
	if err := os.WriteFile(path, original, 0644); err != nil {
		t.Fatal(err)
	}
	other := bytes.Clone(original)
	other[len(other)-1] ^= 1
	if err := os.WriteFile(path+suffix, other, 0600); err != nil {
		t.Fatal(err)
	}
	if s, err := phone16FlowAgent(root, hash); err != nil || s != "existing backup unchanged" {
		t.Fatal(s, err)
	}
	if b, err := os.ReadFile(path + suffix); err != nil || !bytes.Equal(b, other) {
		t.Fatal("foreign backup overwritten")
	}
	if err := os.Remove(path + suffix); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink("IDS.plist", path+suffix); err != nil {
		t.Fatal(err)
	}
	if s, err := phone16FlowAgent(root, hash); err != nil || s != "existing backup unchanged" {
		t.Fatal(s, err)
	}
	if b, err := os.ReadFile(path); err != nil || !bytes.Equal(b, original) {
		t.Fatal("original replaced without a backup")
	}
	if err := os.Remove(path + suffix); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(path+suffix, original, 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.Remove(path); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink("IDS.plist.iwinter-original", path); err != nil {
		t.Fatal(err)
	}
	if s, err := phone16FlowAgent(root, hash); err != nil || s != "custom domain unchanged" {
		t.Fatal(s, err)
	}
}
