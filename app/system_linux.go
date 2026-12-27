package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"time"
)

var lastMount = map[string]time.Time{}

// drives lists where USB drives are mounted. A desktop does that by itself; elsewhere, udisks is asked to.
func drives() []string {
	mounts, _ := os.ReadFile("/proc/self/mounts")
	var out []string
	mounted := map[string]bool{}
	for _, line := range strings.Split(string(mounts), "\n") {
		f := strings.Fields(line)
		if len(f) < 3 || f[2] != "vfat" {
			continue
		}
		mounted[f[0]] = true
		out = append(out, strings.NewReplacer(`\040`, " ", `\011`, "\t", `\134`, `\`).Replace(f[1]))
	}
	for _, label := range []string{"BIOSDECK", "RPI-RP2"} {
		device, err := filepath.EvalSymlinks("/dev/disk/by-label/" + label)
		if err != nil {
			delete(lastMount, label)
			continue
		}
		// Give the desktop three seconds to do it first
		if since, seen := lastMount[label]; mounted[device] || (seen && time.Since(since) < 3*time.Second) {
			continue
		} else if lastMount[label] = time.Now(); !seen {
			continue
		}
		exec.Command("udisksctl", "mount", "--no-user-interaction", "-b", device).Run()
	}
	return out
}

func flush(folder string) {
	number := map[string]uintptr{"amd64": 306, "arm64": 267}[runtime.GOARCH] // syncfs
	f, err := os.Open(folder)
	if err != nil || number == 0 {
		return
	}
	defer f.Close()
	syscall.Syscall(number, f.Fd(), 0, 0)
}

func openPage(url string) error { return exec.Command("xdg-open", url).Start() }

func complain(text string) { os.Stderr.WriteString(text + "\n") }
