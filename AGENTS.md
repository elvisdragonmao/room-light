# Repository Guidelines

## Project Layout

- `room-light.ino` is the ESP32 firmware. It should stay API-focused and avoid embedding large HTML/CSS/JS payloads in flash.
- `platformio.ini` is the PlatformIO build entrypoint. Keep its partition scheme aligned with the Arduino CLI build instructions when firmware size changes.
- `web/` is the static GitHub Pages artifact and contains the browser control UI split into HTML, CSS, and JS. Do not add an extra `room-light/` directory under `web/`; the repository name already provides that path on GitHub Pages.
- `.github/workflows/pages.yml` deploys `web/` to GitHub Pages.

## Build And Validation

Use the Arduino IDE bundled CLI when it is not on `PATH`:

```
'/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli' compile --fqbn 'esp32:esp32:esp32:PartitionScheme=huge_app' /Users/em/uwu/room-light
```

The firmware currently requires the `huge_app` partition scheme with the Arduino ESP32 core. The default 1.2 MB app partition is too small once Wi-Fi, WebServer, Preferences, and FastLED are linked.

For frontend-only checks, run:

```
node --check web/app.js
git diff --check
```

If PlatformIO is available, `pio run` should use `board_build.partitions = huge_app.csv` from `platformio.ini`. Do not commit `.pio/` or other local build outputs.

## Firmware Guidance

- Keep default LED count and API limits consistent with `MAX_LEDS`.
- The ESP32 HTTP server exposes `/api/status` and `/api/set`; keep CORS and private-network headers on API responses so the external Pages UI can control a LAN device.
- Avoid adding test-only modes back into the runtime API unless the feature is explicitly requested. Use the all-on LED count control for physical strip length checks.
- When adding light effects, update both firmware mode validation/rendering and the frontend mode list/preview model.

## Web UI Guidance

- The public control URL is intended to be `http://g.elvismao.com/room-light?ip=192.168.1.134` or another LAN IP passed by query string.
- Keep the static frontend dependency-free unless there is a clear reason to introduce a build step.
- The page uses `body { min-height: 100dvh; display: flex; flex-direction: column; }` and child `min-height: 0` containers to avoid viewport overflow. Preserve that pattern when changing layout.
- Prefer immediate synchronization for controls. Do not reintroduce a required "apply" button for normal changes.
- Browser mixed-content and private-network rules can block HTTPS Pages from controlling an HTTP ESP32. Keep the user-facing warning path intact when changing connection logic.

## Commit And PR Guidance

Use Linux kernel/Git-style commit subjects with a concrete area, subsystem, component, directory, package, or file prefix:

```
area: imperative patch summary
sub/sys: imperative patch summary
```

The prefix should name the repository area primarily changed. Prefer specific prefixes such as a directory, package, file, subsystem, or component name.

Do not use generic Conventional Commit prefixes such as `fix:`, `feat:`, `chore:`, `docs:`, or `refactor:` unless they are actual repository areas in this repository. The prefix should describe where the change belongs, not what type of change it is.

Use an imperative verb in the summary after the colon, such as `fix`, `clarify`, `split`, `validate`, `rename`, `remove`, `add`, `update`, `document`, etc. Do not use past tense verbs like `fixed` or `added`.

When a patch spans multiple areas, choose the narrowest common area if one exists. If no clear common area exists, use the primary behavior changed rather than listing multiple unrelated prefixes.

The summary after the colon should briefly describe what the patch does, because it becomes the first line shown in the git changelog. Keep it short, imperative, and specific. Prefer subjects under 72 characters. Use lowercase for the first word after the colon unless it is a proper noun, and do not end the subject with a period.

Examples:

```
storybook: clarify build ownership
web/routes: split route-level chunks
ui/field: fix select menu positioning
server/auth: validate session cookie
githooks.txt: improve the intro section
```

Use a commit body when the reason for the change is not obvious from the diff. Explain why the change is needed, not just what changed.

PRs should describe the changed area, summarize the user-visible or developer-visible impact, list validation commands run, link related issues, and include screenshots for visible web UI changes.

If no validation was run, state that explicitly and explain why. Do not claim to have run commands that were not actually executed.

For UI changes that are not easily captured in a screenshot, describe the visual change and any manual checks performed.
