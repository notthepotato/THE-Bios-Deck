package main

import (
	"errors"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"time"
)

// Finding the Deck. While editing it's a drive called BIOSDECK; waiting for firmware, it's the RP2040's
// own drive, RPI-RP2.

type Deck struct {
	Kind    string `json:"kind"` // "none", "edit" or "boot"
	Version string `json:"version"`
	Path    string `json:"path"`
}

var infoVersion = regexp.MustCompile(`^BIOS Deck ([0-9]+\.[0-9]+)`)

func look(folder string) Deck {
	if info, err := os.ReadFile(filepath.Join(folder, "INFO.TXT")); err == nil {
		if m := infoVersion.FindSubmatch(info); m != nil {
			return Deck{"edit", string(m[1]), folder}
		}
	}
	if info, err := os.ReadFile(filepath.Join(folder, "INFO_UF2.TXT")); err == nil && strings.Contains(string(info), "RPI-RP2") {
		return Deck{"boot", "", folder}
	}
	return Deck{Kind: "none"}
}

func findDeck(pretend string) Deck {
	var folders []string
	if pretend != "" { // for tests: each folder in it stands for a drive
		entries, _ := os.ReadDir(pretend)
		for _, e := range entries {
			folders = append(folders, filepath.Join(pretend, e.Name()))
		}
	} else {
		folders = drives()
	}
	found := Deck{Kind: "none"}
	for _, folder := range folders {
		if d := look(folder); d.Kind == "edit" || (d.Kind == "boot" && found.Kind == "none") {
			found = d
		}
	}
	return found
}

func readPresets(d Deck) (string, error) {
	data, err := os.ReadFile(filepath.Join(d.Path, "PRESETS.TXT"))
	return string(data), err
}

// writeFile only returns once it's on the drive, as far as the system says
func writeFile(path string, data []byte) error {
	f, err := os.OpenFile(path, os.O_CREATE|os.O_WRONLY|os.O_TRUNC, 0o644)
	if err != nil {
		return err
	}
	_, err = f.Write(data)
	if e := f.Sync(); err == nil {
		err = e
	}
	if e := f.Close(); err == nil {
		err = e
	}
	flush(filepath.Dir(path))
	return err
}

func waitFor(pretend, kind string, limit time.Duration) (Deck, bool) {
	for end := time.Now().Add(limit); time.Now().Before(end); time.Sleep(300 * time.Millisecond) {
		if d := findDeck(pretend); d.Kind == kind {
			return d, true
		}
	}
	return Deck{}, false
}

func install(pretend string, d Deck, f *Firmware, say func(string)) error {
	if d.Kind == "edit" {
		say("Asking the Deck to get ready...")
		// The Deck goes away as soon as it sees this, so an error here means little
		writeFile(filepath.Join(d.Path, "UPDATE"), []byte("Get ready for new firmware\r\n"))
		var ok bool
		if d, ok = waitFor(pretend, "boot", 30*time.Second); !ok {
			return errors.New("the Deck didn't get ready. Unplug it, hold both of its keys while you plug it in again, then click Install once more")
		}
	}
	if d.Kind != "boot" {
		return errors.New("the Deck isn't connected any more")
	}
	say("Installing version " + f.Version + "...")
	// The Deck restarts right after the last piece, often before the system has finished with the file.
	// So what counts is that its drive goes away.
	err := writeFile(filepath.Join(d.Path, "bios-deck.uf2"), f.Data)
	for end := time.Now().Add(20 * time.Second); time.Now().Before(end); time.Sleep(300 * time.Millisecond) {
		if findDeck(pretend).Path != d.Path {
			return nil
		}
	}
	if err != nil {
		return errors.New("couldn't write the firmware: " + err.Error())
	}
	return errors.New("the firmware was sent, but the Deck didn't restart. Unplug it, hold both of its keys while you plug it in again, then click Install once more")
}
