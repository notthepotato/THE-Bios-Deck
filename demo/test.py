#!/usr/bin/env python3
"""Uses the demo in a browser: pip install playwright && playwright install chromium && python3 demo/test.py"""
import pathlib
import sys

from playwright.sync_api import sync_playwright

page_url = (pathlib.Path(__file__).resolve().parent / "index.html").as_uri()
failed = []
with sync_playwright() as p:
    browser = p.chromium.launch()
    page = browser.new_page(viewport={"width": 390, "height": 900})
    page.on("pageerror", lambda e: failed.append(str(e)))
    page.goto(page_url)

    def expect(what, where, words, timeout=9000):
        try:
            page.wait_for_function("([w, t]) => document.getElementById(w).textContent.includes(t)", arg=[where, words], timeout=timeout)
        except Exception:
            failed.append(f"{what}: #{where} says {page.text_content('#' + where)!r}, not {words!r}")

    expect("at the start", "say", "Turn the knob")
    for _ in range(6):
        page.click("#right")   # to Dell
    page.click("#knob")
    expect("after a press", "say", "It is ready")
    page.wait_for_timeout(1500)
    if "Typed" in page.text_content("#screen"):
        failed.append("it typed into the running system")
    page.click("#restart")
    expect("after a restart", "screen", "BIOS SETUP")
    page.click("#knob")
    expect("after stopping", "say", "That was it")
    page.click("#keyR")
    page.click("#restart")
    expect("the right key", "screen", "BOOT MENU")
    page.click("#knob")
    page.select_option("#pc", label="HP")   # the Deck is still on Dell
    page.click("#knob")
    expect("the wrong brand", "say", "got past the BIOS", 12000)
    page.locator("#keyL").click(delay=900)
    expect("holding it", "screen", "Typed into the running system")
    page.click("#knob")
    page.locator("#knob").click(delay=900)
    expect("holding the knob", "say", "Turn the knob to what you want")
    page.click("#right")
    page.click("#knob")
    expect("in the menu", "say", "Turn the knob to a preset")
    page.click("#keyL")
    expect("a preset", "screen", "The Deck pressed Ctrl+C")
    if page.evaluate("document.documentElement.scrollWidth") > 390:
        failed.append("it's wider than a phone")
    browser.close()
if failed:
    sys.exit("FAILED:\n  " + "\n  ".join(failed))
print("The demo works")
