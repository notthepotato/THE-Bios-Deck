package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"syscall"
	"unsafe"
)

var (
	kernel32      = syscall.NewLazyDLL("kernel32.dll")
	logicalDrives = kernel32.NewProc("GetLogicalDrives")
	driveType     = kernel32.NewProc("GetDriveTypeW")
	messageBox    = syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW")
)

func drives() []string {
	bits, _, _ := logicalDrives.Call()
	var out []string
	for i := 2; i < 26; i++ { // not A: and B:, which may be floppy drives
		if bits>>i&1 == 0 {
			continue
		}
		root := string(rune('A'+i)) + `:\`
		p, _ := syscall.UTF16PtrFromString(root)
		if kind, _, _ := driveType.Call(uintptr(unsafe.Pointer(p))); kind == 2 { // removable
			out = append(out, root)
		}
	}
	return out
}

func flush(string) {} // Windows writes to USB drives at once

// In a window of its own if there's Edge, which is part of Windows; or else in the browser.
func openPage(url string) error {
	for _, folder := range []string{os.Getenv("ProgramFiles(x86)"), os.Getenv("ProgramFiles")} {
		edge := filepath.Join(folder, `Microsoft\Edge\Application\msedge.exe`)
		if _, err := os.Stat(edge); folder != "" && err == nil {
			if exec.Command(edge, "--app="+url, "--window-size=1000,860").Start() == nil {
				return nil
			}
		}
	}
	return exec.Command("rundll32", "url.dll,FileProtocolHandler", url).Start()
}

func complain(text string) {
	t, _ := syscall.UTF16PtrFromString(text)
	title, _ := syscall.UTF16PtrFromString("BIOS Deck")
	messageBox.Call(0, uintptr(unsafe.Pointer(t)), uintptr(unsafe.Pointer(title)), 0x30)
}
