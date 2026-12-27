#!/usr/bin/env python3
"""Uses the app in a browser, with folders that stand for the Deck's drives:
pip install playwright && playwright install chromium && python3 app/app_test.py path/to/the/app [pictures]"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request

from playwright.sync_api import sync_playwright

here = pathlib.Path(__file__).resolve().parent
uf2 = here.parent / "firmware" / "prebuilt" / "bios-deck.uf2"
exe = pathlib.Path(sys.argv[1]).resolve()
pictures = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else None
failed = []


def check(ok, what, why=""):
    print(("ok    " if ok else "FAIL  ") + what + ("" if ok else f"   {why}"))
    if not ok:
        failed.append(what)


def until(ok, seconds=15):
    end = time.time() + seconds
    while time.time() < end:
        if ok():
            return True
        time.sleep(0.1)
    return False


def remove(folder):
    """Windows refuses while the app has one of the files open"""
    until(lambda: shutil.rmtree(folder, ignore_errors=True) or not folder.exists())


with tempfile.TemporaryDirectory() as tmp, sync_playwright() as p:
    drives = pathlib.Path(tmp) / "drives"
    drives.mkdir()
    deck, boot = drives / "deck", drives / "boot"

    def plug_in():
        made = pathlib.Path(tmp) / "new"
        made.mkdir()
        (made / "INFO.TXT").write_bytes(b"BIOS Deck 1.1\r\n")
        (made / "PRESETS.TXT").write_bytes(b"preset COPY\r\n left Ctrl+C\r\n right Ctrl+V\r\npc LAB\r\n bios F1\r\n boot F10 Esc\r\nend\r\n")
        made.rename(deck)

    # Its own place to keep things, on both systems
    env = {**os.environ, "XDG_CACHE_HOME": tmp, "LocalAppData": tmp}
    app = subprocess.Popen([exe, "-no-browser", "-drives", drives, "-firmware", uf2], stdout=subprocess.PIPE, text=True, env=env)
    url = app.stdout.readline().strip()
    for bad, what in ((url[:-1] + "x", "a wrong token"), (url.split("?")[0] + "load", "no token")):
        try:
            urllib.request.urlopen(bad)
            check(False, f"{what} is refused")
        except urllib.error.HTTPError as e:
            check(e.code == 403, f"{what} is refused", e.code)
    try:
        urllib.request.urlopen(urllib.request.Request(url, headers={"Host": "example.com"}))
        check(False, "another host name is refused")
    except urllib.error.HTTPError as e:
        check(e.code == 403, "another host name is refused", e.code)

    path = next((x for x in ("/usr/bin/google-chrome",) if pathlib.Path(x).exists()), None)
    browser = p.chromium.launch(executable_path=path)
    page = browser.new_page(viewport={"width": 1000, "height": 860})
    page.on("pageerror", lambda e: failed.append(str(e)) or print("FAIL ", e))
    page.on("dialog", lambda d: d.accept())
    page.goto(url)

    def says(where, words, what, seconds=15):
        try:
            page.wait_for_function("([w, t]) => document.querySelector(w).textContent.includes(t)", arg=[where, words], timeout=seconds * 1000)
            check(True, what)
        except Exception:
            check(False, what, f"{where} says {page.text_content(where)!r}")

    def picture(name):
        if pictures:
            pictures.mkdir(parents=True, exist_ok=True)
            page.screenshot(path=pictures / f"{name}.png", full_page=True)

    says("#deck", "Connect the Deck", "starts without a Deck")
    says("#version", "Newest version: 1.", "knows the newest firmware")
    check(page.is_disabled("#save") and page.is_disabled("#install"), "nothing to save to yet")
    picture("no-deck")
    plug_in()
    says("#deck", "The Deck is connected", "notices the Deck")
    page.wait_for_selector("#presets .card")
    check(page.input_value("[data-at='preset.0.left']") == "Ctrl+C" and page.input_value("[data-at='pc.0.boot']") == "F10 Esc", "shows what's on it")

    page.click("[aria-label='Record: Knob']")
    page.keyboard.press("Control+Shift+KeyX")
    check(page.input_value("[data-at='preset.0.knob']") == "Ctrl+Shift+X", "records keys", page.input_value("[data-at='preset.0.knob']"))
    page.click("#addPreset")
    page.fill("[data-at='preset.1.name']", "HELLO")
    page.fill("[data-at='preset.1.left']", 'Win+R Wait "note')
    says("#presets .card:nth-child(2)", "A quote is missing", "says what's wrong")
    check(page.is_disabled("#save"), "... and doesn't save that")
    picture("mistake")
    page.fill("[data-at='preset.1.left']", 'Win+R Wait "notepad" Enter')
    page.wait_for_function("!document.getElementById('save').disabled")
    page.click("#save")
    says("#said", "Sent.", "saves")
    text = (deck / "PRESETS.TXT").read_bytes().decode()
    check('left  Win+R Wait "notepad" Enter\r\n' in text and "knob  Ctrl+Shift+X" in text and "pc LAB" in text and text.endswith("end\r\n"), "all of it is on the Deck", text)
    page.click("#save")
    says("#said", "already", "knows when there's nothing new")
    picture("connected")

    with page.expect_download() as d:
        page.click("#keep")
    kept = pathlib.Path(tmp) / "kept.txt"
    d.value.save_as(kept)
    check(kept.read_bytes().decode() == text, "saves to a file")
    page.click("#presets .card:nth-child(2) >> text=Remove")
    check(page.locator("#presets .card").count() == 1, "removes a preset")
    page.set_input_files("#file", kept)
    page.wait_for_function("document.querySelectorAll('#presets .card').length === 2")
    check(True, "opens a file")

    # A pretend Deck that goes into its bootloader, takes the firmware and restarts
    got = []

    def bootloader():
        if not until((deck / "UPDATE").exists):
            return
        time.sleep(0.5)
        remove(deck)
        made = pathlib.Path(tmp) / "new"
        made.mkdir()
        (made / "INFO_UF2.TXT").write_text("UF2 Bootloader v3.0\nModel: Raspberry Pi RP2\nBoard-ID: RPI-RP2\n")
        made.rename(boot)
        file, size = boot / "bios-deck.uf2", uf2.stat().st_size
        if until(lambda: file.exists() and file.stat().st_size == size):
            time.sleep(0.5)
            got.append(file.read_bytes())
            remove(boot)

    thread = threading.Thread(target=bootloader)
    thread.start()
    page.click("#install")
    says("#installed", "is installed", "installs new firmware", 40)
    thread.join()
    check(got == [uf2.read_bytes()], "the whole file, unchanged")
    says("#deck", "Connect the Deck", "and the Deck is a keyboard again")
    def back():
        return page.evaluate("getComputedStyle(document.body).backgroundColor")

    light = back()
    check(page.text_content("#theme") == "Dark mode", "light, like the computer")
    page.click("#theme")
    check(back() != light and page.text_content("#theme") == "Light mode", "dark mode")
    until((pathlib.Path(tmp) / "BIOS Deck" / "theme.txt").exists)
    page.reload()
    says("#version", "Newest version: 1.", "opened again")
    check(back() != light, "... still dark")
    picture("dark")
    page.click("#theme")
    check(back() == light, "and light again")
    page.emulate_media(color_scheme="dark")
    check(back() == light, "the switch wins over the computer's own")
    page.set_viewport_size({"width": 400, "height": 800})
    check(page.evaluate("document.documentElement.scrollWidth") <= 400, "fits a narrow window")
    browser.close()
    try:
        check(app.wait(20) == 0, "stops when its page is closed")
    except subprocess.TimeoutExpired:
        app.kill()
        check(False, "stops when its page is closed")

sys.exit(f"{len(failed)} failed" if failed else 0)
