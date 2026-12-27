package main

import (
	"fmt"
	"strings"
)

// What's in PRESETS.TXT. The rules are the firmware's (firmware/src/presets.c), so nothing is sent that
// the Deck would refuse. presets_test.go compares the two.

type Preset struct {
	Name  string `json:"name"`
	Left  string `json:"left"`
	Right string `json:"right"`
	Knob  string `json:"knob"`
}

type PC struct {
	Name string `json:"name"`
	Bios string `json:"bios"`
	Boot string `json:"boot"`
}

type Presets struct {
	Presets []Preset `json:"presets"`
	PCs     []PC     `json:"pcs"`
}

const (
	maxPresets = 16
	maxPCs     = 8
	maxSteps   = 64
	maxLine    = 160
	maxText    = 4000
)

type wrong struct {
	Line int
	Why  string
}

func (w *wrong) Error() string { return fmt.Sprintf("line %d: %s", w.Line, w.Why) }

var mods = map[string]bool{"CTRL": true, "SHIFT": true, "ALT": true, "WIN": true, "SUPER": true, "ALTGR": true}

var keys = map[string]bool{}
var shortName = map[string]string{"ESC": "ESC", "DEL": "DEL", "ENTER": "ENT", "TAB": "TAB", "INS": "INS"}

func init() {
	for _, k := range strings.Fields("ENTER ESC BACKSPACE TAB SPACE CAPSLOCK PRTSC SCRLK PAUSE INS HOME PGUP DEL END PGDN RIGHT LEFT DOWN UP MENU") {
		keys[k] = true
	}
	for f := 1; f <= 24; f++ {
		name := fmt.Sprintf("F%d", f)
		keys[name] = true
		if f <= 12 {
			shortName[name] = name
		}
	}
	for _, c := range "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-=[]\\;'`,./" {
		keys[string(c)] = true
	}
}

// Only a-z, like the firmware: it knows nothing of other alphabets
func upper(s string) string {
	b := []byte(s)
	for i, c := range b {
		if c >= 'a' && c <= 'z' {
			b[i] = c - 32
		}
	}
	return string(b)
}

func isGap(c byte) bool { return c == ' ' || c == '\t' }

func checkAction(t string) string {
	steps := 0
	for i := 0; i < len(t); {
		if isGap(t[i]) {
			i++
			continue
		}
		if t[i] == '"' {
			for i++; ; i++ {
				if i == len(t) {
					return "missing quote"
				}
				if t[i] == '"' {
					break
				}
				if t[i] == '\\' && i+1 < len(t) {
					i++
				}
				if t[i] < ' ' || t[i] > '~' {
					return "can't type that"
				}
				if steps++; steps > maxSteps {
					return "too many keys"
				}
			}
			i++
			continue
		}
		start := i
		for i < len(t) && !isGap(t[i]) {
			i++
		}
		word := upper(t[start:i])
		if word != "WAIT" {
			parts := strings.Split(word, "+")
			for k, part := range parts {
				if !mods[part] && !(k == len(parts)-1 && keys[part]) {
					return "unknown key"
				}
			}
		}
		if steps++; steps > maxSteps {
			return "too many keys"
		}
	}
	if steps == 0 {
		return "no key"
	}
	return ""
}

func fields(t string) []string {
	return strings.FieldsFunc(t, func(r rune) bool { return r == ' ' || r == '\t' })
}

func checkPCKeys(t string) string {
	wide, count := len("BIOS:"), 0
	for _, word := range fields(t) {
		short := shortName[upper(word)]
		if short == "" {
			return "unknown key"
		}
		if count++; count > 3 {
			return "3 keys at most"
		}
		wide += 1 + len(short)
	}
	if wide > 16 {
		return "too many keys"
	}
	if count == 0 {
		return "no key"
	}
	return ""
}

func checkName(t string) string {
	if t == "" {
		return "no name"
	}
	if len(t) > 8 {
		return "name: 8 letters"
	}
	for i := 0; i < len(t); i++ {
		if t[i] < ' ' || t[i] > '~' {
			return "odd letter"
		}
	}
	return ""
}

func parse(text string) (*Presets, *wrong) {
	p := &Presets{Presets: []Preset{}, PCs: []PC{}}
	text = strings.TrimPrefix(text, "\xEF\xBB\xBF")
	lines := strings.Split(text, "\n")
	if lines[len(lines)-1] == "" {
		lines = lines[:len(lines)-1]
	}
	var preset *Preset
	var pc *PC
	for i, line := range lines {
		line = strings.TrimLeft(strings.TrimRight(line, "\r \t"), " \t")
		if line == "" || line[0] == '#' {
			continue
		}
		fail := func(why string) (*Presets, *wrong) { return nil, &wrong{i + 1, why} }
		if len(line) > maxLine {
			return fail("line too long")
		}
		word, rest := line, ""
		if at := strings.IndexAny(line, " \t"); at >= 0 {
			word, rest = line[:at], strings.TrimLeft(line[at:], " \t")
		}
		word = upper(word)
		if (word == "PRESET" || word == "PC" || word == "END") && pc != nil && (pc.Bios == "" || pc.Boot == "") {
			return fail("needs both keys")
		}
		why := ""
		set := func(to *string, check func(string) string) {
			if *to != "" {
				why = "is there twice"
			} else if why = check(rest); why == "" {
				*to = rest
			}
		}
		switch {
		case word == "END":
			return p, nil
		case word == "PRESET":
			if len(p.Presets) == maxPresets {
				return fail("16 presets max")
			}
			p.Presets = append(p.Presets, Preset{Name: rest})
			preset, pc = &p.Presets[len(p.Presets)-1], nil
			why = checkName(rest)
		case word == "PC":
			if len(p.PCs) == maxPCs {
				return fail("8 PCs at most")
			}
			p.PCs = append(p.PCs, PC{Name: rest})
			preset, pc = nil, &p.PCs[len(p.PCs)-1]
			why = checkName(rest)
		case preset != nil && word == "LEFT":
			set(&preset.Left, checkAction)
		case preset != nil && word == "RIGHT":
			set(&preset.Right, checkAction)
		case preset != nil && word == "KNOB":
			set(&preset.Knob, checkAction)
		case pc != nil && word == "BIOS":
			set(&pc.Bios, checkPCKeys)
		case pc != nil && word == "BOOT":
			set(&pc.Boot, checkPCKeys)
		default:
			why = "unknown word"
		}
		if why != "" {
			return fail(why)
		}
	}
	return nil, &wrong{len(lines) + 1, `no "end" line`}
}

// What's wrong with one field of the page, in words for a person. Empty: nothing.
func (p *Presets) problems() map[string]string {
	out := map[string]string{}
	add := func(where, value string, optional bool, check func(string) string) {
		if strings.ContainsAny(value, "\r\n") {
			out[where] = "one line only"
		} else if len(value) > 140 {
			out[where] = "too long"
		} else if strings.TrimSpace(value) == "" && optional {
		} else if why := check(strings.Trim(value, " \t")); why != "" {
			out[where] = why
		}
	}
	for i, x := range p.Presets {
		at := fmt.Sprintf("preset.%d.", i)
		add(at+"name", x.Name, false, checkName)
		add(at+"left", x.Left, true, checkAction)
		add(at+"right", x.Right, true, checkAction)
		add(at+"knob", x.Knob, true, checkAction)
	}
	for i, x := range p.PCs {
		at := fmt.Sprintf("pc.%d.", i)
		add(at+"name", x.Name, false, checkName)
		add(at+"bios", x.Bios, false, checkPCKeys)
		add(at+"boot", x.Boot, false, checkPCKeys)
	}
	return out
}

func (p *Presets) text() (string, error) {
	var b strings.Builder
	b.WriteString("# What the Deck's keys do, and your own PCs. The BIOS Deck app edits this for you.\r\n\r\n")
	line := func(word, value string) {
		if value = strings.Trim(value, " \t"); value != "" {
			fmt.Fprintf(&b, "  %-5s %s\r\n", word, value)
		}
	}
	for _, x := range p.Presets {
		fmt.Fprintf(&b, "preset %s\r\n", strings.Trim(x.Name, " \t"))
		line("left", x.Left)
		line("right", x.Right)
		line("knob", x.Knob)
		b.WriteString("\r\n")
	}
	for _, x := range p.PCs {
		fmt.Fprintf(&b, "pc %s\r\n", strings.Trim(x.Name, " \t"))
		line("bios", x.Bios)
		line("boot", x.Boot)
		b.WriteString("\r\n")
	}
	b.WriteString("end\r\n")
	text := b.String()
	if _, bad := parse(text); bad != nil {
		return "", bad
	}
	if len(text) > maxText {
		return "", fmt.Errorf("that's %d characters too many for the Deck: shorten some texts", len(text)-maxText)
	}
	return text, nil
}
