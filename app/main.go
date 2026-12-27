// The BIOS Deck app: edits the Deck's presets and installs its firmware. It shows a page in the browser,
// which only this computer can open, and stops when that page is closed.
package main

import (
	"bytes"
	"crypto/rand"
	"crypto/subtle"
	_ "embed"
	"encoding/hex"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"sync"
	"time"
)

//go:embed page.html
var page []byte

type app struct {
	pretend, uf2 string
	token, host  string

	mu       sync.Mutex
	pages    int       // open right now
	alone    time.Time // since when there's none
	busy     bool      // installing
	progress string
}

func (a *app) say(text string) {
	a.mu.Lock()
	a.progress = text
	a.mu.Unlock()
}

type status struct {
	Deck
	Busy     bool   `json:"busy"`
	Progress string `json:"progress"`
}

// Tells the page what's connected, whenever that changes
func (a *app) events(w http.ResponseWriter, r *http.Request) {
	flusher, ok := w.(http.Flusher)
	if !ok {
		return
	}
	a.mu.Lock()
	a.pages++
	a.mu.Unlock()
	defer func() {
		a.mu.Lock()
		a.pages--
		a.alone = time.Now()
		a.mu.Unlock()
	}()
	w.Header().Set("Content-Type", "text/event-stream")
	last := ""
	for n := 0; ; n++ {
		a.mu.Lock()
		s := status{Busy: a.busy, Progress: a.progress}
		a.mu.Unlock()
		s.Deck = findDeck(a.pretend)
		now, _ := json.Marshal(s)
		if string(now) != last || n%15 == 0 {
			last = string(now)
			if _, err := fmt.Fprintf(w, "data: %s\n\n", now); err != nil {
				return
			}
			flusher.Flush()
		}
		select {
		case <-r.Context().Done():
			return
		case <-time.After(time.Second):
		}
	}
}

func (a *app) load(*http.Request) (any, error) {
	d := findDeck(a.pretend)
	if d.Kind != "edit" {
		return nil, errors.New("the Deck isn't connected")
	}
	text, err := readPresets(d)
	if err != nil {
		return nil, err
	}
	p, bad := parse(text)
	if bad != nil {
		return nil, fmt.Errorf("PRESETS.TXT on the Deck has a mistake in %w", bad)
	}
	return p, nil
}

func body(r *http.Request, to any) error {
	return json.NewDecoder(http.MaxBytesReader(nil, r.Body, 100000)).Decode(to)
}

func (a *app) check(r *http.Request) (any, error) {
	var p Presets
	if err := body(r, &p); err != nil {
		return nil, err
	}
	return p.problems(), nil
}

func (a *app) text(r *http.Request) (any, error) {
	var p Presets
	if err := body(r, &p); err != nil {
		return nil, err
	}
	text, err := p.text()
	return map[string]string{"text": text}, err
}

func (a *app) parse(r *http.Request) (any, error) {
	var in struct{ Text string }
	if err := body(r, &in); err != nil {
		return nil, err
	}
	p, bad := parse(in.Text)
	if bad != nil {
		return nil, fmt.Errorf("that file has a mistake in %w", bad)
	}
	return p, nil
}

func (a *app) save(r *http.Request) (any, error) {
	var p Presets
	if err := body(r, &p); err != nil {
		return nil, err
	}
	text, err := p.text()
	if err != nil {
		return nil, err
	}
	d := findDeck(a.pretend)
	if d.Kind != "edit" {
		return nil, errors.New("the Deck isn't connected")
	}
	if old, err := readPresets(d); err == nil && old == text {
		return map[string]bool{"same": true}, nil
	}
	if err := writeFile(d.Path+string(os.PathSeparator)+"PRESETS.TXT", []byte(text)); err != nil {
		return nil, fmt.Errorf("couldn't write to the Deck: %w", err)
	}
	return map[string]bool{"same": false}, nil
}

// The page has another address at every start, so the browser can't remember this for it.
func (a *app) theme(r *http.Request) (any, error) {
	var name string
	if err := body(r, &name); err != nil || (name != "dark" && name != "light") {
		return nil, errors.New("no such theme")
	}
	if to := kept("theme.txt"); to != "" && os.MkdirAll(filepath.Dir(to), 0o755) == nil {
		os.WriteFile(to, []byte(name), 0o644) // if it can't, it's like the computer next time
	}
	return name, nil
}

func themed() []byte {
	name, _ := os.ReadFile(kept("theme.txt"))
	if s := string(name); s == "dark" || s == "light" {
		return bytes.Replace(page, []byte(`data-theme=""`), []byte(`data-theme="`+s+`"`), 1)
	}
	return page
}

func (a *app) firmware(*http.Request) (any, error) {
	f, err := newestFirmware(a.uf2)
	if err != nil {
		return nil, err
	}
	return map[string]any{"version": f.Version, "offline": f.Offline}, nil
}

func (a *app) install(*http.Request) (any, error) {
	a.mu.Lock()
	if a.busy {
		a.mu.Unlock()
		return nil, errors.New("it's already installing")
	}
	a.busy = true
	a.progress = "Getting the newest firmware..."
	a.mu.Unlock()
	defer func() {
		a.mu.Lock()
		a.busy, a.progress = false, ""
		a.mu.Unlock()
	}()
	f, err := newestFirmware(a.uf2)
	if err != nil {
		return nil, err
	}
	d := findDeck(a.pretend)
	if d.Kind == "none" {
		return nil, errors.New("the Deck isn't connected")
	}
	if err := install(a.pretend, d, f, a.say); err != nil {
		return nil, err
	}
	return map[string]string{"version": f.Version}, nil
}

// Only the page this app opened gets an answer: other web pages don't know the token, and can't
// pretend to be this address.
func (a *app) guard(h http.HandlerFunc) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		if r.Host != a.host || subtle.ConstantTimeCompare([]byte(r.URL.Query().Get("t")), []byte(a.token)) != 1 {
			http.Error(w, "Start the BIOS Deck app again to open this page.", http.StatusForbidden)
			return
		}
		w.Header().Set("Cache-Control", "no-store")
		w.Header().Set("Referrer-Policy", "no-referrer")
		h(w, r)
	}
}

func answer(method string, f func(*http.Request) (any, error)) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		if r.Method != method {
			http.Error(w, "", http.StatusMethodNotAllowed)
			return
		}
		out, err := f(r)
		w.Header().Set("Content-Type", "application/json")
		if err != nil {
			w.WriteHeader(http.StatusBadRequest)
			out = map[string]string{"error": err.Error()}
		}
		json.NewEncoder(w).Encode(out)
	}
}

func main() {
	a := &app{alone: time.Now().Add(2 * time.Minute)} // a slow browser gets some time to start
	flag.StringVar(&a.pretend, "drives", "", "for tests: a folder whose folders stand for drives")
	flag.StringVar(&a.uf2, "firmware", "", "a .uf2 file to install instead of the one on GitHub")
	quiet := flag.Bool("no-browser", false, "only print the address")
	flag.Parse()

	secret := make([]byte, 16)
	if _, err := rand.Read(secret); err != nil {
		complain(err.Error())
		os.Exit(1)
	}
	a.token = hex.EncodeToString(secret)
	listener, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		complain("The BIOS Deck app can't start: " + err.Error())
		os.Exit(1)
	}
	a.host = listener.Addr().String()

	mux := http.NewServeMux()
	mux.HandleFunc("/", a.guard(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
		w.Write(themed())
	}))
	mux.HandleFunc("/events", a.guard(a.events))
	mux.HandleFunc("/load", a.guard(answer("GET", a.load)))
	mux.HandleFunc("/firmware", a.guard(answer("GET", a.firmware)))
	mux.HandleFunc("/theme", a.guard(answer("POST", a.theme)))
	mux.HandleFunc("/check", a.guard(answer("POST", a.check)))
	mux.HandleFunc("/text", a.guard(answer("POST", a.text)))
	mux.HandleFunc("/parse", a.guard(answer("POST", a.parse)))
	mux.HandleFunc("/save", a.guard(answer("POST", a.save)))
	mux.HandleFunc("/install", a.guard(answer("POST", a.install)))
	go http.Serve(listener, mux)

	url := "http://" + a.host + "/?t=" + a.token
	fmt.Println(url)
	if !*quiet {
		if err := openPage(url); err != nil {
			complain("Open this in your browser: " + url)
		}
	}
	for {
		time.Sleep(time.Second)
		a.mu.Lock()
		done := a.pages == 0 && !a.busy && time.Since(a.alone) > 10*time.Second
		a.mu.Unlock()
		if done {
			return
		}
	}
}
