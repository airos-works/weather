# Validation

## Native desktop, beta1-5

On an x86_64 air/OS QEMU guest (hrev60207+3246), the desktop opened a live
Hobart forecast. The seven-day table, hourly chart and precipitation chart
were inspected in the running window. The same chart changed its background
when Screen preferences switched between light and dark.

- `build/layout_test --theme` exercises first-run and failed requests, all
  three tabs at widths of 400, 620 and 940 pixels, unit changes, selection
  persistence and visible plot pixels after an appearance change.
- `build/native_test --live` passed the settings and rendering checks and
  fetched 168 hours of weather and ten geocoding matches.
- `build/workflow_test` passed city search, save, switch and remove, unit
  conversion and refresh limiting with zero IP-location requests.
- `build/mobile_test` passed the phone, tablet and desktop transition checks.
  The portable sanitizer tests and the ARM64 cross-build also passed.

[Desktop screenshot](screenshots/weather-native-desktop.png)

## Workstation and hardware, 15 November 2026

The desktop application has been exercised on an x86_64 air/OS workstation
running Haiku hrev60207+2712. ARM64 builds use the existing Raspberry Pi 4 air/OS
cross-toolchain and the Pi build's `libdevice` with `BAuxDisplay` support.

## Passing checks

- `make check-host`: portable forecast parsing and formatting with AddressSanitizer
  and UndefinedBehaviorSanitizer. Covers a real Open-Meteo fixture, missing/null
  fields, invalid coordinates, URL encoding, timezone conversion, unit conversion,
  city disambiguation, approximate-location response parsing, precipitation summaries,
  missing precipitation and stale forecasts.
- Native application build and `build/native_test --live`: real HTTPS forecast
  fetch (168 hourly entries, seven days), real city search (ten matches), settings
  round-trip, corrupt settings preservation, and native rendering.
- Desktop rendering at 980×840 and panel rendering at 800×480 and 480×320,
  including stale data. The desktop and 800×480 images have been visually inspected.
- First-launch permission dialog was shown. Choosing **Choose city** left consent
  false, zero location requests and zero forecast requests. Searching for Hobart
  returned city/region/country results without making an IP-location request.
- `build/workflow_test` against a disposable application settings directory:
  live search and addition of London, saved-city switching, rapid selection while
  requests are in flight, Celsius/Fahrenheit switching, removal, repeat-refresh
  limiting, and permission revocation. IP-location request count remained zero.
- Restarting the disposable instance retained its chosen city and denied/revoked
  permission without asking again. The cached forecast was loaded and refreshed.
- ARM64 application cross-build links successfully against the actual auxiliary
  display library. All artwork is bundled and loads through the Translation Kit.
- Native install and Deskbar symlink verified; installed binary SHA-256 matches
  the tested build. Beta packages were generated and their architecture/version
  metadata inspected for both x86_64 and ARM64.
- The installed executable was launched with `--panel` on a workstation without
  an auxiliary device. It opened its desktop window, fetched live weather and
  reported `No available auxiliary display` with `panel=false`, without crashing.

The live tests deliberately use Hobart and London as test locations; they do not
infer the operator's location. The IP-location success response is covered by
parser tests; live permission approval has not been granted on the user's behalf.

## Raspberry Pi 4 / Waveshare DSI

After receiving the updated MCP connection details, hardware validation passed on
the actual Raspberry Pi 4 (air/OS arm64, hrev60207+2692):

- Installed the ARM64 `.hpkg` through the native package manager. Its plan touched
  only Weather. AirTop was quit normally to release the screen; boot settings and
  drivers were left unchanged.
- The driver identifies **Waveshare 3.5-inch DSI LCD (E), 640×480**, RGB32,
  2560-byte stride, two 1,228,800-byte buffers, approximately 60 Hz.
- `Weather --panel` fetched live Hobart weather. Scripting reported `valid=true`,
  `stale=false`, `panel=true`, the correct display name and advancing frame counts
  (3 initially, 25 after workflow exercises).
- Captured the driver's **currently shown buffer**, using its read-only dump
  operation, and decoded the BGRA pixels into
  [weather-pi-dsi.png](screenshots/weather-pi-dsi.png). Inspected the 640×480 result:
  large temperature and condition, daily range/feels-like, and one precipitation
  summary, without the desktop charts and tables.
- Ran the same native settings/render tests and live workflow tests on the Pi.
  Both passed. This includes 168-hour forecast retrieval, ten city search matches,
  adding/switching/removing locations, unit changes, rapid selection, refresh
  limiting, corrupt-file preservation, and stale-data rendering.
- Found and fixed the panel-only application's handling of `B_SILENT_RELAUNCH`.
  Relaunch through the registrar then opened one desktop window; closing it left
  zero desktop windows with `panel=true` and advancing frames.
- While Weather was presenting, driver flags were `0x19` (including the powered-on
  bit). After a normal Quit, the job exited with status 0 and flags returned to
  `0x09`, confirming panel power-off.

The hardware tests used `/tmp/weather-dsi-validation` for app settings, preserving
first-launch consent in the normal user settings. No live IP-location request was
made on the user's behalf during these tests.

## Repeating native workflow tests

Quit any ordinary Weather instance before using the test signature. Launch a
disposable instance, decline location permission if prompted, then select the
explicit test city:

```sh
WEATHER_SETTINGS_DIR=/tmp/weather-workflow ./build/Weather --location -42.88 147.33 'Hobart, Tasmania'
# In another Terminal:
make build/workflow_test
build/workflow_test
hey Weather get WeatherState
```

The workflow test refuses to run without `WEATHER_SETTINGS_DIR` in the running
app. It expects one saved Hobart location and no location permission. It leaves
one saved Hobart location, Celsius units, and permission revoked. Native settings
tests use their own temporary directory and preserve simulated corrupt data until
the test explicitly cleans it up.

## Responsive layout and appearance update (beta1-3)

- Fixed resize artifacts by repainting the complete forecast view after its
  dimensions change, and leaving viewport sizing to the native scroll layout.
- `build/layout_test --theme` passed on the user's x86_64 desktop. It exercises
  21 width/height combinations (420–1400 wide, 320–1100 high), compares the visible
  pixels after each resize against a forced full repaint, checks the narrow
  breakpoint, and scrolls to the bottom before expanding and checking clamping.
- The same test switches the actual Screen light/dark flag, observes native
  color-change notifications and redraws, checks visible background pixels,
  and restores the original preference. It uses a separate application signature
  and forecast fixture without touching Weather settings or making network calls.
- Visually inspected [light](screenshots/weather-live-light.png),
  [dark](screenshots/weather-live-dark.png), and
  [narrow](screenshots/weather-narrow-light.png) rendering. Cards stack below 800
  viewport units, grow with taller windows, and retain scroll access at small sizes.
  Attribution and model-guidance text remain in About instead of the main canvas.
- Native settings/rendering tests pass with additional light/dark and narrow
  snapshots on both the x86_64 desktop and the Raspberry Pi. Portable ASan/UBSan
  checks and the ARM64 cross-build also pass.
- Installed beta1-3 on both machines; each installed executable hash matches its
  tested build. The desktop shortcut opens the new app, the desktop retained its
  three saved locations, and the Pi retained its selected city and active Waveshare
  panel. Appearance preference, location consent and window position were preserved.

To repeat the live window test on an air/OS desktop with room for a 1400×1100
window:

```sh
make build/layout_test
build/layout_test          # resizing and scrolling only
build/layout_test --theme  # also switches and restores Screen appearance
```

## Phones and tablets (beta1-4)

The touch layout was validated on 2 December 2026. The x86_64 air/OS workstation
(hrev60207+2966) built the app and ran the native tests. A QEMU x86_64 air/OS
machine (hrev60207+2797, 1920×1200) ran the live window tests. Neither runs the
real MobileShell: the workstation's display was in use by other work, and the
VM image predates the shell. `build/mobile_test` stands in for it instead. It
answers Mobile Kit's prepare request exactly as the shell does, then drives the
window the way the shell does. Touch input on a real phone or tablet has not
been tested.

- `build/native_test` renders the touch layout as a 390-wide phone, light and
  dark, a 320-wide phone, a 1040×720 tablet, and the empty state. Layout checks
  from 280 to 1600 wide keep every card inside the screen, never narrower than
  a 320-unit phone's, in one column on phones and two on tablets. Inspected all
  five images.
- The desktop and panel renders (eight images) are byte-identical to beta1-3's.
- `build/mobile_test build/Weather` passed. It launches a disposable Weather
  with its own settings directory and an explicit test city, and checks:
  - one prepare request at launch, and the window filling the shell's area,
    borderless, in the phone form, with the forecast scrolling between the bars;
  - the Locations page, ten search results and clearing the search;
  - a resize to a tablet area: sidebar, two columns, Celsius and Fahrenheit set
    rather than toggled;
  - a resize straight from the tablet to the phone and back;
  - the shell returning the window to the desktop (titled look, the desktop
    frame and forecast kept), then to the phone again at run time;
  - after each change, that the touch layout exactly fills the window.
- Driving the phone form through the VM's pointer: opened Locations, typed
  "Paris" and tapped the first of ten results. The city was saved and shown, with
  a "Paris saved" notice. °F converted the forecast. **More** opened the action
  sheet, and **About Weather** opened the About alert and closed the sheet.
  **Edit** showed delete controls on saved cities only. Deleting Hobart removed
  it, with a notice. **My location** showed the permission alert. **Choose city**
  opened Locations with the search field focused. Consent stayed false and no
  IP-location request was made.
- Testing found and fixed three problems:
  - The form was chosen from the touch layout's own width, but the tablet
    layout's minimum width (679) is above the 675 threshold, so a tablet never
    became a phone again. The form is now chosen from the window's size.
  - The divider between the sidebar and the forecast held the layout at its
    tallest height, which hid the bottom of the forecast below the window.
  - **My location**'s description was truncated in a tablet's sidebar; it is
    shorter now.
- Portable ASan/UBSan checks and the ARM64 cross-build pass. The ARM64 binary
  carries the `MOBV` resource.

`build/layout_test` does not pass in the QEMU machine at beta1-3 or beta1-4. Both
report 101 stale pixels on the first 420×320 resize, while the two captures they
save are identical. It is the same result before and after this change, and
in this VM only: it is not a regression from the touch layout. The desktop's
earlier pass is recorded above.

To repeat the touch layout test on an air/OS machine that is not running
MobileShell, with a screen of at least 1920×1080:

```sh
make build/Weather build/mobile_test
build/mobile_test build/Weather
```

It refuses to start while Weather or MobileShell is running. It needs the
network for the forecast and one city search, and while it runs, other
applications that open a Mobile Kit window would also go mobile.
