# MouseMend

Fix a worn-out mouse on Windows:

- Stops the scroll wheel jumping the wrong way.
- Stops one click turning into a double click.

Any mouse. Free and open source.

**[Download MouseMend.exe](https://github.com/igorfyago/MouseMend/releases/latest/download/MouseMend.exe)** · [Website](https://igorfyago.github.io/MouseMend/)

## How to use

1. Download MouseMend.exe. If your browser says it isn't commonly downloaded, choose **Keep**.
2. Put it in a folder you keep, not Downloads, and run it. Windows starts it from there. If Windows says "Windows protected your PC", click **More info**, then **Run anyway**.
3. That's it. It runs in the system tray and starts with Windows. The first time, the Tuner opens too.

Both warnings are because MouseMend is new and not code-signed. The code is all here.

To update: right click the MouseMend icon, click **Quit**, replace MouseMend.exe with the new one, and run it.

Used fly-by-wire, this program's name up to 1.0.2? Run MouseMend: it closes fly-by-wire and takes over its settings and its Start with Windows entry. Then delete fly-by-wire.exe.

## The Tuner

Optional. Click the MouseMend icon by the clock to open it (it may be behind the ^ arrow), or run MouseMend.exe again. It opens in your browser but runs on your own PC, usually at http://127.0.0.1:8479.

- **Two mice?** Pick the worn one at the top, so the other one is left alone.
- **Overview** shows your click intervals and recent events. Try the three-second hold test. It measures the hold the browser received. It cannot tell when your finger physically lifted.
- **Tests** distinguish likely switch bounce from long drops. A long drop means a filtered re-press lasted at least 60 ms. It may have interrupted a drag or hidden a click. A single interrupted drag can cause several drops.
- **Drags letting go halfway?** Try **Rules → UnDrag → 20 ms**. A quick re-press from the same mouse keeps a moving left drag continuous. The normal rule covers holds of at least 120 ms. With click protection on, especially straight movement after a 300 ms break can also protect a 5–24 ms or 30–65 ms press. Early protection never exceeds the shorter of 20 ms and the click guard. A real release during motion can land later and farther along the path. Stationary taps keep their normal timing. The default is off (0).
- **Fixed release delay** applies to every release of the chosen button. It can cover stationary holds too. The longer applicable window wins. Keep it at 0 to use only UnDrag.
- **Events** lets you filter the recent history by input and result. Pause the view to inspect a burst without pausing the guard.

### Drag diagnostics

The whole-press estimate looks for sustained directional motion. A diagonal sweep qualifies a little sooner than a straight one. Pausing before releasing still counts. The log distinguishes `likely_drag`, `diagonal` and `down_suppressed` so a hidden drag can be investigated separately from a broken hold. These estimates do not change input or identify what you selected.

The Rules tab counts left releases during steady motion. MouseMend observes relative mouse travel in short windows before and after the release. The detector never sends or delays input. A browser hold test measures what reached the page, while these diagnostics describe the input observed by the guard.

The daily CSV keeps the original event rows. Each `# drag-v1` comment is keyed by device and release time in milliseconds. Use `steady` for pre-release evidence, `continued` for similar direction and pace afterwards, and `next_down_ms` for the next press of that same button within 48 ms. A negative gap means no such press was observed in the available window. A steady release with a re-press inside 20 ms is a possible join. A release followed by continued movement without a re-press is inconclusive. The counts estimate what a delay could cover. They cannot establish intent or whether a game accepted the drag.
- **Want every scroll notch kept?** On the Rules tab, turn on Send corrected ticks: a wrong-way tick is then turned round instead of dropped, and the first notch of a turn is kept too. Leave it off if you play games that read the mouse directly, as they would get some ticks twice.

## Good to know

- When you reverse the wheel, the first notch is ignored: on its own it looks just like a misread.
- Works in games like Age of Empires II. Some games, often shooters, read the mouse directly and still see the faults.
- Programs running as administrator get the fixes only if MouseMend runs as administrator too.
- Macros your mouse plays itself work, Alt, Shift and Ctrl clicks included, as long as each click lasts longer than the Press bounce window (5 ms by default) and that button's Release delay is 0.
- A macro that clicks the same button twice needs a pause longer than that button's value under Clicks (20 ms by default, 150 for Middle, the wheel button) between letting go and the next press, or the second click is dropped as a bounce.
- **Guard** in the tray menu switches the fixes off and on. Ctrl+Alt+Shift+F11 switches them off from anywhere.
- Nothing leaves your PC: no account, no internet, no tracking. MouseMend records the timing of every click and wheel tick, never keys or cursor positions, in %LOCALAPPDATA%\MouseMend, and deletes those recordings after 14 days.

## Remove it

Right click the MouseMend icon by the clock, untick **Start with Windows**, click **Quit**. Then delete MouseMend.exe and the folder %LOCALAPPDATA%\MouseMend.

## How it works

MouseMend sits between the mouse and your apps.

- **Wheel:** it remembers which way you scroll. A single tick the other way is a misread and is dropped. Two in a row the other way means you turned the wheel, and it scrolls that way from the second one.
- **Clicks.** By default, MouseMend treats a second left or right press less than 20 ms after release as a bounce. This can also filter an intentional rapid press. The wheel button gets 150 ms. If you double click the wheel on purpose, lower Middle (wheel) under Clicks.

## Build from source

Needs 64-bit Windows 10 or 11 and the free [Build Tools for Visual Studio](https://visualstudio.microsoft.com/downloads/) (2019 or newer) with "Desktop development with C++".

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

This runs the tests, then builds `build\MouseMend.exe`. The rules are in `src/filter.h`, their tests in `tests/`. `python tools/make_icon.py` redraws the icons.

For the optional browser checks, run `node tests/page_test.js web/index.html` and `python tests/tuner_ui_test.py` with Playwright and its Chromium browser installed. The latter uses a fake local server and synthetic input in a headless browser. It never changes your guard settings.

Not affiliated with any mouse maker. MIT license, see [LICENSE](LICENSE).
