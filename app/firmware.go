package main

import (
	"bytes"
	"crypto/sha1"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"time"
)

// The newest bios-deck.uf2 from the repo's firmware/prebuilt folder, checked. So new firmware needs no
// new app.

const (
	repo      = "notthepotato/THE-Bios-Deck"
	uf2Folder = "https://api.github.com/repos/" + repo + "/contents/firmware/prebuilt?ref=master"
	uf2Raw    = "https://raw.githubusercontent.com/" + repo + "/master/firmware/prebuilt/bios-deck.uf2"
)

type Firmware struct {
	Data    []byte
	Version string
	Offline bool // GitHub couldn't be reached: the last one downloaded
}

var versionMark = regexp.MustCompile(`BIOSDECK-FIRMWARE ([0-9]+\.[0-9]+)\x00`)

// checkUF2 makes sure it's whole, for this chip, and leaves the presets at the end of the flash alone.
func checkUF2(data []byte) (*Firmware, error) {
	bad := errors.New("the downloaded file isn't BIOS Deck firmware")
	if len(data) == 0 || len(data)%512 != 0 {
		return nil, bad
	}
	var flash []byte
	u32 := func(at int) uint32 { return binary.LittleEndian.Uint32(data[at:]) }
	total := len(data) / 512
	for i := 0; i < total; i++ {
		at := i * 512
		address, size := u32(at+12), u32(at+16)
		if u32(at) != 0x0A324655 || u32(at+4) != 0x9E5D5157 || u32(at+508) != 0x0AB16F30 ||
			u32(at+28) != 0xE48BFF56 || size != 256 || address < 0x10000000 || address+size > 0x101FC000 ||
			int(u32(at+20)) != i || int(u32(at+24)) != total {
			return nil, bad
		}
		flash = append(flash, data[at+32:at+32+256]...)
	}
	mark := versionMark.FindSubmatch(flash)
	if mark == nil {
		return nil, errors.New("the firmware on GitHub is older than this app")
	}
	return &Firmware{Data: data, Version: string(mark[1])}, nil
}

func get(url, accept string) ([]byte, error) {
	request, err := http.NewRequest("GET", url, nil)
	if err != nil {
		return nil, err
	}
	request.Header.Set("User-Agent", "BIOS-Deck-App")
	if accept != "" {
		request.Header.Set("Accept", accept)
	}
	response, err := (&http.Client{Timeout: 30 * time.Second}).Do(request)
	if err != nil {
		return nil, err
	}
	defer response.Body.Close()
	if response.StatusCode != 200 {
		return nil, fmt.Errorf("GitHub says %s", response.Status)
	}
	data, err := io.ReadAll(io.LimitReader(response.Body, 8<<20))
	if err == nil && response.ContentLength > 0 && int64(len(data)) != response.ContentLength {
		err = io.ErrUnexpectedEOF
	}
	return data, err
}

func keptFile() string { return kept("bios-deck.uf2") }

// kept says where the app keeps a file between runs
func kept(name string) string {
	dir, err := os.UserCacheDir()
	if err != nil {
		return ""
	}
	return filepath.Join(dir, "BIOS Deck", name)
}

func gitSha(data []byte) string {
	sum := sha1.Sum(append([]byte(fmt.Sprintf("blob %d\x00", len(data))), data...))
	return hex.EncodeToString(sum[:])
}

func download() ([]byte, error) {
	var files []struct{ Name, Sha string }
	if list, err := get(uf2Folder, "application/vnd.github+json"); err == nil && json.Unmarshal(list, &files) == nil {
		for _, f := range files {
			if f.Name != "bios-deck.uf2" {
				continue
			}
			if kept, err := os.ReadFile(keptFile()); err == nil && gitSha(kept) == f.Sha {
				return kept, nil
			}
			// By its hash: right after a push, the plain address still gives the old one for minutes
			data, err := get("https://api.github.com/repos/"+repo+"/git/blobs/"+f.Sha, "application/vnd.github.raw")
			if err == nil && gitSha(data) == f.Sha {
				return data, nil
			}
		}
	}
	return get(uf2Raw, "") // GitHub allows only 60 of the others an hour
}

func newestFirmware(file string) (*Firmware, error) {
	if file != "" { // for tests
		data, err := os.ReadFile(file)
		if err != nil {
			return nil, err
		}
		return checkUF2(data)
	}
	data, err := download()
	if err != nil {
		if kept, e := os.ReadFile(keptFile()); e == nil {
			if f, e := checkUF2(kept); e == nil {
				f.Offline = true
				return f, nil
			}
		}
		return nil, errors.New("couldn't get the firmware from GitHub. Check the internet connection")
	}
	f, err := checkUF2(data)
	if err != nil {
		return nil, err
	}
	if to := keptFile(); to != "" {
		if old, _ := os.ReadFile(to); !bytes.Equal(old, data) && os.MkdirAll(filepath.Dir(to), 0o755) == nil {
			if os.WriteFile(to+".part", data, 0o644) == nil {
				os.Rename(to+".part", to)
			}
		}
	}
	return f, nil
}
