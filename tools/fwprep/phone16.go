// SPDX-License-Identifier: GPL-3.0-or-later
package main

import (
	"bytes"
	"crypto/rand"
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"

	"github.com/blacktop/go-plist"
)

// Public dyld cache format, UUID of the iPhone14,7 20G81 OS cryptex.
const phone16CacheUUID = "27d5ae9924ff3d2fa638299d9d9e7865"

func phone16Version(root string) bool {
	var version struct{ ProductVersion, ProductBuildVersion string }
	data, err := os.ReadFile(filepath.Join(root, "System/Library/CoreServices/SystemVersion.plist"))
	if err != nil {
		return false
	}
	_, err = plist.Unmarshal(data, &version)
	return err == nil && version.ProductVersion == "16.6.1" && version.ProductBuildVersion == "20G81"
}

func validatePhone16(root, cacheDir string) error {
	if !phone16Version(root) {
		return fmt.Errorf("expected iOS 16.6.1 (20G81) in system image")
	}
	f, err := os.Open(filepath.Join(cacheDir, "dyld_shared_cache_arm64e"))
	if err != nil {
		return err
	}
	defer f.Close()
	var uuid [16]byte
	if _, err = f.ReadAt(uuid[:], 0x58); err != nil {
		return err
	}
	if fmt.Sprintf("%x", uuid) != phone16CacheUUID {
		return fmt.Errorf("unexpected 20G81 dyld cache UUID")
	}
	return nil
}

// Only 20G81 needs this schema. Keep the phone's normal revision in the
// stamp so a later general registry change also refreshes this guest.
const phone16RegistryVersion = "20G81-" + registryVersion

// CoreBrightness in 20G81 reads three current values as CFNumbers before
// reading the luminance limits. A missing current-for-max-backlight led to
// CFNumberGetValue(NULL, ...) in backboardd (return PC 0x1b2075f60).
// D27 has a virtual OLED slider without LCD current tables. Use the same
// 16.16 unit scale as backlightService, so one virtual mA equals one nit.
// Only the slider position reaches Android. No physical current is set.
func calibratePhone16Backlight(v value) (bool, error) {
	var find func(value) vDict
	find = func(v value) vDict {
		node, children, _ := registryNodes(v)
		if class, _ := node.get("class"); class == vStr("AppleARMBacklight") {
			return node
		}
		for _, child := range children {
			if found := find(child); found != nil {
				return found
			}
		}
		return nil
	}
	dict := func(d vDict, key string) vDict {
		entry, _ := d.get(key)
		out, _ := entry.(vDict)
		return out
	}
	props := dict(find(v), "props")
	const key = "backlight-calibration-parameters"
	cal := dict(props, key)
	params := dict(props, "IODisplayParameters")
	amps := dict(params, "BrightnessMicroAmps")
	maxValue, _ := cal.get("lMaxPanel")
	midValue, _ := cal.get("lMidPanel")
	high, _ := maxValue.(vNum)
	mid, _ := midValue.(vNum)
	scale, _ := cal.get("milliAmps2NitsScaleFactor")
	if mid == 0 || mid >= high || high > 0xffffffff || scale != vNum(1<<16) || amps == nil {
		return false, fmt.Errorf("20G81: missing or invalid virtual backlight calibration")
	}
	changed := false
	set := func(d *vDict, name string, n vNum) {
		if old, _ := d.get(name); old != n {
			d.set(name, n)
			changed = true
		}
	}
	set(&cal, "current-for-max-backlight", high)
	set(&cal, "current-for-mid-backlight", mid)
	set(&cal, "hardware-max-current-limit", high)
	props.set(key, cal)
	set(&amps, "max", high*1000>>16)
	set(&amps, "value", mid*1000>>16)
	params.set("BrightnessMicroAmps", amps)
	return changed, nil
}

// dyld_cache_slide_info3 uses byte offsets for the page starts, and 8-byte
// units for the 11-bit distance between consecutive pointers. The cache is
// mapped at its preferred address. Like v5, no per-process slide is needed.
func applySlideV3(b []byte, m mapping) (int, error) {
	if !m.inFile(b) || m.sfsize < 24 {
		return 0, fmt.Errorf("invalid v3 mapping")
	}
	s := b[m.sfoff : m.sfoff+m.sfsize]
	pageSize, count, base := uint64(le.Uint32(s[4:])), uint64(le.Uint32(s[8:])), le.Uint64(s[16:])
	if (pageSize != 4096 && pageSize != 16384) || count*2+24 > m.sfsize || count*pageSize > m.size {
		return 0, fmt.Errorf("invalid v3 page table")
	}
	fixed := 0
	for page := uint64(0); page < count; page++ {
		off := uint64(le.Uint16(s[24+page*2:]))
		if off == pageAttrNoRebase {
			continue
		}
		for {
			if off%8 != 0 || off > pageSize-8 {
				return fixed, fmt.Errorf("invalid v3 chain at page %d offset %d", page, off)
			}
			ptr := b[m.foff+page*pageSize+off:]
			raw := le.Uint64(ptr)
			delta := (raw >> 51) & 0x7ff
			value := (raw & ((1 << 43) - 1)) | (((raw >> 43) & 0xff) << 56)
			if raw>>63 != 0 {
				value = base + uint64(uint32(raw))
				if value < base {
					return fixed, fmt.Errorf("v3 address overflow")
				}
			}
			le.PutUint64(ptr, value)
			fixed++
			if delta == 0 {
				break
			}
			off += delta * 8
		}
	}
	return fixed, nil
}

// The stock 20G81 IDS domain enables a network flow agent for interface
// groups which the virtual NIC does not supply. IDSGroupAgent asserts on
// interfaceName during registration. Leave the service, all other flags,
// and user-customized domains alone. Only run after validatePhone16.
const phone16IDSPath = "System/Library/FeatureFlags/Domain/IDS.plist"
const phone16IDSSHA = "64c3127cbecfe24217224312c3bf126fa08382ca80e65e15fdbbc7d47c60b5f7"

func phone16FlowAgent(root, stockSHA string) (string, error) {
	r, err := os.OpenRoot(root)
	if err != nil {
		return "", err
	}
	defer r.Close()
	st, err := r.Lstat(phone16IDSPath)
	if os.IsNotExist(err) {
		return "domain absent", nil
	}
	if err != nil {
		return "", err
	}
	if !st.Mode().IsRegular() || st.Size() > 65536 {
		return "custom domain unchanged", nil
	}
	data, err := r.ReadFile(phone16IDSPath)
	if err != nil {
		return "", err
	}
	var flags map[string]map[string]bool
	if _, err := plist.Unmarshal(data, &flags); err != nil {
		return "unknown domain unchanged", nil
	}
	flag := flags["IDSNWFlowAgent"]
	enabled, ok := flag["Enabled"]
	if ok && !enabled {
		return "disabled", nil
	}
	if !ok || fmt.Sprintf("%x", sha256.Sum256(data)) != stockSHA {
		return "custom domain unchanged", nil
	}
	flag["Enabled"] = false
	out, err := plist.Marshal(flags, plist.BinaryFormat)
	if err != nil {
		return "", err
	}
	// Android can deny linkat even in app-private storage. Keep an
	// independent verified copy. Reuse an identical interrupted backup
	// (including one made by 0.10.14) without replacing unknown data.
	const backup = phone16IDSPath + ".iwinter-original"
	if err := createIDSFile(r, backup, data, 0600); err != nil && !os.IsExist(err) {
		return "", fmt.Errorf("save IDS backup: %w", err)
	}
	info, err := r.Lstat(backup)
	if err != nil {
		return "", err
	}
	if !info.Mode().IsRegular() || info.Size() != int64(len(data)) {
		return "existing backup unchanged", nil
	}
	saved, err := r.ReadFile(backup)
	if err != nil {
		return "", err
	}
	if !bytes.Equal(saved, data) {
		return "existing backup unchanged", nil
	}

	// Only the checked guest plist is replaced. A failed write must
	// never truncate the live domain. Ignore stale staging files.
	tmp := phone16IDSPath + ".iwinter-" + rand.Text()
	if err := createIDSFile(r, tmp, out, st.Mode().Perm()); err != nil {
		return "", fmt.Errorf("stage IDS domain: %w", err)
	}
	defer r.Remove(tmp)
	if err := r.Rename(tmp, phone16IDSPath); err != nil {
		return "", err
	}
	return "disabled", nil
}

// The guest is stopped. Never follow or overwrite a pre-existing entry.
func createIDSFile(r *os.Root, path string, data []byte, mode os.FileMode) error {
	f, err := r.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, mode)
	if err != nil {
		return err
	}
	if _, err = f.Write(data); err == nil {
		// The host app's umask may otherwise strip guest read bits.
		err = f.Chmod(mode)
	}
	if err == nil {
		err = f.Sync()
	}
	if e := f.Close(); err == nil {
		err = e
	}
	if err != nil {
		_ = r.Remove(path)
	}
	return err
}
