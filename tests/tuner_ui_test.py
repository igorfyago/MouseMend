"""Headless Tuner checks. Only the fake server below receives requests."""
import json
from pathlib import Path
from playwright.sync_api import sync_playwright

HTML = Path(__file__).resolve().parents[1] / "web" / "index.html"
BASE = "http://tuner.test"
SAMPLE = dict(binMs=2, bins=[0, 3, 5, 0, 1] + [0] * 95, over=9)


def check():
    flags = dict(clickGuard=True, wheelGuard=True, wheelResend=True, wheelFlip=True)
    config = dict(flags, bounceLeft=20, bounceRight=20, bounceMiddle=150, bounceSide=20,
                  holdLeft=0, holdRight=0, unDragMs=0, blipMs=5, reverseMs=70, confirmMs=200,
                  turnMs=1000, firstMs=40, keepDays=14)
    counters = dict(presses=[101, 80, 5, 1, 0], bounces=[7, 0, 0, 0, 0],
                    bridged=2, ticks=24, longDrops=[2, 0, 0, 0, 0], ticksTurned=2,
                    reversalsDropped=1, reversalsConfirmed=8, otherMice=3,
                    unknownMouse=0, otherPrograms=0, lateEvents=0)
    state = dict(seq=1, now=123458, recording=True, rawInput=True, config=config, hotkey=True,
                 build="Test build", counters=counters, hook=dict(wheelQueueFull=0), test=dict(active=False),
                 enabled=True, mouse="1234:0001", devices=[dict(name="Example mouse", id="1234:0001")],
                 runs=[], hist={k: SAMPLE for k in ("pressLeft", "pressRight", "pressMiddle",
                                                  "pressSide", "reverse", "hold", "same")},
                 events=[dict(s=1, t=54.1, k=0, b=0, d=0, w=0, v=2, g=108, x=1, dev=1, j=1, src=0, st=0)])
    source = HTML.read_text(encoding="utf-8")
    errors, changes = [], []

    def serve(route):
        req = route.request
        if not req.url.startswith(BASE + "/"):
            errors.append("Unexpected request to a non-test host")
            route.abort()
        elif req.url == BASE + "/":
            route.fulfill(content_type="text/html; charset=utf-8", body=source,
                          headers={"Content-Security-Policy": "default-src 'none'; script-src 'unsafe-inline'; "
                                   "style-src 'unsafe-inline'; connect-src 'self'; img-src data:"})
        elif req.url.startswith(BASE + "/api/state?since="):
            since = int(req.url.split("=")[-1])
            route.fulfill(json=dict(state, events=[r for r in state["events"] if r["s"] > since]))
        elif req.method == "POST":
            assert req.headers["x-mousemend"] == "1"
            data = req.post_data_json
            changes.append(data)
            if req.url.endswith("/test"):
                state["test"] = dict(active=data["action"] == "start", name=data.get("test"), good=5, wrong=1,
                                     longDrops=2, caught=1, target=data.get("target", 0))
            elif req.url.endswith("/config"):
                for key, value in data.items():
                    (state if key in ("mouse", "enabled") else config)[key] = value
            route.fulfill(json={"ok": True})
        else:
            route.abort()

    with sync_playwright() as pw:
        browser = pw.chromium.launch(channel="chromium", headless=True,
                args=["--mute-audio", "--disable-background-networking", "--disable-gpu"])
        page = browser.new_page(viewport={"width": 1366, "height": 900})
        page.set_default_timeout(4500)
        page.route("**/*", serve)
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.goto(BASE + "/")
        page.locator('#connection', has_text='Live').wait_for()
        assert page.inner_text("#metric-press") == "187"
        assert page.inner_text("#metric-loss") == "2"
        assert "Long drop" in page.inner_text("#recent")
        page.select_option("#overviewButton", "pressMiddle")
        assert "150 ms" in page.inner_text("#thresholdText")
        page.hover("#overviewChart")
        page.wait_for_selector("#chartTip")
        page.hover("#holdZone")
        page.mouse.down()
        page.mouse.move(5, 5)
        page.locator('#holdState', has_text='3 s reached').wait_for()
        page.mouse.up()
        assert "released" in page.inner_text("#holdLabel")
        assert changes == []
        page.click("#viewAll")
        page.select_option("#filterEvent", "long")
        assert page.locator("#events tr").count() == 1
        page.click("#freeze")
        state["events"].append(dict(state["events"][0], s=2))
        state["seq"] = 2
        page.wait_for_timeout(600)
        assert page.locator("#events tr").count() == 1
        page.click("#freeze")
        assert page.locator("#events tr").count() == 2
        page.click('[data-tab="tests"]')
        for n in ("clicks", "up", "down", "wheel"):
            card = page.locator('[data-test="' + n + '"]')
            card.locator(".start").click()
            card.locator(".stop").wait_for()
            assert changes[-1]["test"] == n
            if n == "clicks":
                assert card.locator(".long-drops").inner_text() == "2"
            card.locator(".stop").click()
            card.locator(".start").wait_for()
        page.click('[data-tab="guard"]')
        page.fill('[data-key="unDragMs"]', "20")
        page.press('[data-key="unDragMs"]', "Tab")
        page.wait_for_timeout(550)
        assert config["unDragMs"] == 20 and config["holdLeft"] == 0
        page.fill('[data-key="holdLeft"]', "20")
        page.press('[data-key="holdLeft"]', "Tab")
        page.wait_for_timeout(550)
        assert config["holdLeft"] == 20
        page.select_option("#mouse", "")
        page.wait_for_timeout(550)
        assert state["mouse"] == ""
        page.click("#guard")
        page.locator('#guardText', has_text='Guard off').wait_for()
        for width in (1440, 1024, 810, 390, 320):
            page.set_viewport_size(dict(width=width, height=860))
            for section in ("overview", "guard", "events", "tests"):
                page.click('[data-tab="' + section + '"]')
                assert page.locator("#tab-" + section).is_visible()
                assert page.evaluate("document.documentElement.scrollWidth <= innerWidth"), (width, section)
        state.update(seq=0, now=10, events=[])
        page.goto(BASE + "/#events")
        page.locator('#events .empty').wait_for()
        assert not errors, errors
        browser.close()
        print("PASS offline overview, drag, filtering, pause, 4 tests, settings and 5 widths")


if __name__ == "__main__":
    check()
