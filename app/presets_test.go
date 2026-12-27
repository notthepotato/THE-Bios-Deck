package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math/rand"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
)

const sample = "# note\r\npreset COPY\r\n  left  Ctrl+C\r\n  right \"Hi, \\\"Bob\\\"!\" Wait Enter\r\n  knob  alt+f4\r\npc My PC\r\n  bios F2 del\r\n  boot F12\r\nend\r\n"

// The app and the firmware must agree on every text, or the Deck would refuse what the app sends.
func TestSameAsFirmware(t *testing.T) {
	cc, err := exec.LookPath("cc")
	if err != nil {
		t.Skip("no C compiler")
	}
	src := filepath.Join("..", "firmware", "src")
	check := filepath.Join(t.TempDir(), "check")
	if out, err := exec.Command(cc, "-std=c11", "-I"+src, "presets_check.c", filepath.Join(src, "presets.c"), filepath.Join(src, "brands.c"), "-o", check).CombinedOutput(); err != nil {
		t.Fatalf("%s", out)
	}
	bits := []string{"\n", "\n", " ", "\"", "+", "\\", "#", "\t", "\r", "end\n", "preset ", "pc ", "left ", "bios ", "boot ", "knob ", "Ctrl", "F1", "F25", "Wait", "Tab", "A", "!", "\xc3\xa9", "Home", "Enter", "123456789", "Alt+", "é", "\x00"}
	r := rand.New(rand.NewSource(1))
	var in bytes.Buffer
	var texts []string
	for i := 0; i < 30000; i++ {
		text := sample
		for k := r.Intn(5); k > 0; k-- {
			at := r.Intn(len(text) + 1)
			to := at + r.Intn(min(12, len(text)-at+1))
			text = text[:at] + bits[r.Intn(len(bits))] + text[to:]
		}
		if i%500 == 0 {
			text = strings.Repeat("preset A\nleft \""+strings.Repeat("x", r.Intn(80))+"\"\n", 15+r.Intn(3)) + "end"
		}
		texts = append(texts, text)
		binary.Write(&in, binary.LittleEndian, uint32(len(text)))
		in.WriteString(text)
	}
	file := filepath.Join(t.TempDir(), "texts")
	if err := os.WriteFile(file, in.Bytes(), 0o644); err != nil {
		t.Fatal(err)
	}
	out, err := exec.Command(check, file).Output()
	if err != nil {
		t.Fatal(err)
	}
	good := 0
	answers := strings.Split(strings.ReplaceAll(string(out), "\r\n", "\n"), "\n")
	for i, text := range texts {
		mine := "0 "
		if _, bad := parse(text); bad != nil {
			mine = fmt.Sprintf("%d %s", bad.Line, bad.Why)
		} else {
			good++
		}
		if mine != answers[i] {
			t.Fatalf("%q\nthe app says %q, the firmware %q", text, mine, answers[i])
		}
	}
	if good < 1000 || good > 29000 {
		t.Fatalf("%d of the texts are right: a poor test", good)
	}
}

func TestText(t *testing.T) {
	p, bad := parse(sample)
	if bad != nil {
		t.Fatal(bad)
	}
	text, err := p.text()
	if err != nil {
		t.Fatal(err)
	}
	again, bad := parse(text)
	if bad != nil || fmt.Sprint(again) != fmt.Sprint(p) || len(p.problems()) != 0 {
		t.Fatalf("%v became %v", p, again)
	}
	p.Presets[0].Left = "A\nend"
	p.PCs[0].Boot = ""
	if x := p.problems(); len(x) != 2 || x["preset.0.left"] == "" || x["pc.0.boot"] == "" {
		t.Fatalf("problems: %v", x)
	}
}

func TestUF2(t *testing.T) {
	data, err := os.ReadFile(filepath.Join("..", "firmware", "prebuilt", "bios-deck.uf2"))
	if err != nil {
		t.Fatal(err)
	}
	f, err := checkUF2(data)
	if err != nil {
		t.Fatal(err)
	}
	config, _ := os.ReadFile(filepath.Join("..", "firmware", "src", "config.h"))
	config = bytes.ReplaceAll(config, []byte("\r\n"), []byte("\n"))
	parts := strings.Split(f.Version, ".")
	if !strings.Contains(string(config), "VERSION_MAJOR     "+parts[0]+"\n") || !strings.Contains(string(config), "VERSION_MINOR     "+parts[1]+"\n") {
		t.Fatalf("firmware/prebuilt/bios-deck.uf2 is version %s, which isn't config.h's", f.Version)
	}
	release, _ := os.ReadFile("version.txt")
	if v := strings.TrimSpace(string(release)); v != f.Version && !strings.HasPrefix(v, f.Version+".") {
		t.Fatalf("app/version.txt says %s: it has to start with the firmware's version, %s", v, f.Version)
	}
	if _, err := checkUF2(data[:len(data)-512]); err == nil {
		t.Fatal("a cut off file is fine?")
	}
	high := bytes.Clone(data)
	binary.LittleEndian.PutUint32(high[12:], 0x101FF000)
	if _, err := checkUF2(high); err == nil {
		t.Fatal("overwriting the presets is fine?")
	}
}
