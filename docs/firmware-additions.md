# Mk IV firmware additions

This documents the features this firmware adds to the stock Mk IV firmware. It describes the
`rollup` branch, which is what the ready-to-flash images in `qspi/output` are built from. That build
carries version `0.0.5+<build>` on the time board and `0.0.2+<build>` on the date board; nothing here
should be read as describing any other 0.0.5 build. Everything is opt-in: with none of the new
config keys set, and a stock date board, behaviour is that of the stock firmware, apart from the
fixes listed in the [readme](../readme.md).

## Recommended settings

Nothing here is switched on for you. These are the additions this fork's author runs with, as
`config.txt` lines:

```
significance_fade = on
freq_hold = on
tc_learn = on
tc_apply = on
tc_persist = on
colon_balance = on
ms_align = on
watchdog = on
config_write = on
```

Two more depend on how the clock is used:

- `seg_balance = on` together with `zone_gate = on`, for a clock that stays in one place. With the
  stock once-a-second timezone lookup still running, `seg_balance` may show a faint once-a-second
  flicker on the fast digits (see `zone_gate`). That combination has not been checked on a clock.
- `pps = on` if a computer running PCC is attached, which reads the timing sentence.
- `zone_gate = on` for any clock with a computer attached, whether or not it uses `seg_balance`.
  A read from the computer that lands in a timezone lookup fails (see `zone_gate`).

`ms_align` is on the list with a caveat: it has been checked in the emulator and against one clock's
own timing reports, but not yet filmed on a clock. On a clock that does not need it, it does nothing.

## New modes

As before, modes are enabled from `config.txt` and the buttons cycle through the enabled set. The new
modes fall into two groups: date-row read-outs, where the payload shows on the 10-character date row
while the clock keeps running on the time row (the same pattern as `MODE_SATVIEW`), and alternate
timebases, which take over the time row itself.

Most of these need to know where the clock is. A GPS fix provides that automatically; indoors you can
set `fake_latitude` / `fake_longitude` (decimal degrees, north and east positive) instead. With
neither, the mode shows dashes. Note that setting a fake position also pins the clock's position —
GPS position updates are ignored.

### Astro modes

```
MODE_SUN = enabled
MODE_SUN_AZEL = enabled
MODE_MOON = enabled
MODE_GRID = enabled
MODE_LATLON = enabled
```

`MODE_SUN` shows sunrise, sunset and solar noon in local time, paging `RISE 06.32` → `SET  21.14` →
`SOL  13.02` (see `page_ms` below for the dwell). During polar day or night, when the sun doesn't rise
or set on the current date, the rise and set pages show `----`; solar noon is still shown.

`MODE_SUN_AZEL` shows the sun's azimuth and elevation right now, in whole degrees, e.g. `AZ142EL38`.
Elevation can be negative (`AZ302EL-12`).

`MODE_MOON` shows the moon phase index and illuminated percentage, e.g. `MOON 4  99`. The index runs
0 new, 1 waxing crescent, 2 first quarter, 3 waxing gibbous, 4 full, 5 waning gibbous, 6 last
quarter, 7 waning crescent. This is the one astro mode that needs no position.

`MODE_GRID` shows the Maidenhead grid locator, e.g. `IO91xl`.

`MODE_LATLON` pages latitude and longitude in decimal degrees: `LAT  51.48` → `LON  -0.01` (a 3-digit longitude drops the gap: `LON-179.99`).

`MODE_DARK` is the observing-session twilight ladder: five pages on the `page_ms` dwell, laid out in
`MODE_SUN`'s columns so the digits stay put as it pages. The first page is a live countdown in hours
and minutes to the start of astronomical darkness (`DARK 05.57`), flipping once dark to the time left
in it, counting down to astronomical dawn (`DAWN 03.20`). Behind it are the evening tiers and the end
of the night, in local time: civil dusk at -6 degrees (`CIV  21.42`), nautical at -12 (`NAU  22.31`),
astronomical at -18 (`AST  23.40`), and the dawn that ends the dark (`End  02.16`, taken as the
mirror of dusk about solar noon). Where the sun sets but never reaches -18 the headline reads
`NO DARK` and the `AST` and `End` pages read `----` rather than a fabricated time, while `CIV` and
`NAU` still show. During polar day or night, when the sun doesn't rise or set on the current date,
all four tier pages read `----` and the headline reads `NO DARK`, or `DARK  NOW` if the sun is below
-18 right now. With no position the mode shows `DARK ----`.

### Sidereal and solar time

```
MODE_LST = enabled
MODE_SOLAR = enabled
```

These replace the time row itself: the big digits tick an alternate timebase while the date row keeps
the civil date, so the bottom row always remains an unambiguous civil anchor.

`MODE_LST` is Local Sidereal Time as a live ticking clock. Sidereal time runs 1.00273791 times faster
than civil time, so the seconds display double-steps about once every six minutes — that's real
sidereal behaviour, not a glitch.

`MODE_SOLAR` is apparent solar time — what a sundial reads: UTC shifted by your longitude plus the
equation of time. It reads exactly 12:00:00 at local solar noon.

Both modes inherit the GPS discipline and the accuracy-tolerance behaviour of the civil display, and
both need a position (dashes without one). So that solar time — which can sit within minutes of civil
time — can never be mistaken for it at a glance, these modes use their own colon animation, set by
`colon_alt_mode` (see below). By default this is kept automatically distinct from your civil colon.

### Temperature compensation display

```
MODE_TEMPCOMP = enabled
```

A diagnostic read-out for the temperature compensation system (see its own section below), paging
four sub-screens on the date row: the die temperature (`tC  32C`), the active timebase steering
correction in ppm (`HSE -0.25` — this reads `0.00` while GPS-locked, since the PPS owns the phase
then, and `----` with no usable model; with `freq_hold = on` it instead shows the oscillator offset
being measured while locked, which is the rate applied at the next GPS loss), the RTC crystal's
absolute model value in ppm (`rtC  18.68`),
and the sample count with a state letter (`n   159 L`). The state letter is `A` applying (steering
engaged), `F` frozen from config, `S` running on a warm-start seed, `L` learning, `-` idle.

### Allan deviation display

```
MODE_ADEV = enabled
```

A live Allan deviation of the free-running crystal — its true stability, undisciplined. The firmware
integrates the raw oscillator phase against the GPS second (independently of the disciplined display)
and computes the overlapping Allan deviation on the fly. The date row pages σ<sub>y</sub>(τ) across
octave averaging times τ = 1, 2, 4, … up to 1024 seconds, one octave per page: the τ label in
seconds, then the value, e.g. `1 3.2e-11`, `64 3e-11`. (There's deliberately no `s` unit — the
7-segment S reads as a 5.)

Each octave only appears once enough contiguous locked seconds have accumulated to estimate it
honestly (four times the averaging factor), so the display starts as `Adev ----` and grows one octave
at a time; the full 1024 s octave needs a bit over an hour of lock. During holdover it shows
`Adev HOLd` rather than replaying a frozen curve. A gap in PPS restarts the measurement (a single
missed pulse is tolerated).

The companion serial commands `adev_dump` and `hdev_dump` print the whole curve — see USB serial
output below.

### Star transits

```
MODE_STAR = enabled
```

A bright-star meridian-transit predictor. A star culminates — crosses your local meridian at its
highest point — exactly when the Local Sidereal Time equals its right ascension. This mode pages
countdowns to the soonest bright stars to culminate, one star per page: under an hour it reads
minutes and seconds (`SIRI  1 35`), an hour or more switches to hours and minutes (`SIRI  2h15`).
When the soonest star reaches culmination the row holds `SIRI  NOW` for eight seconds. With no
position it shows `STAr ----`.

The catalogue is loaded at boot from `STARS.BIN` on the flash drive (93 naked-eye stars — see
Flash memory files below), trimmed by `star_max_mag`. The mode **requires** that file: without a
valid `STARS.BIN` the catalogue is empty and the row shows `STAr ----` — there is deliberately no
baked-in substitute. (The menu's ASTRO section shows the loaded count, so a bad file is obvious at a
glance.) Catalogue positions are J2000, corrected for proper motion and rigorously precessed to the
current date, so the shown minute stays right for decades — including for Polaris.

The companion serial command `star_dump` prints the whole list — see USB serial output below.

### Second timezone

```
MODE_ZONE2 = enabled
zone2 = America/New_York
```

A second civil timezone as a live clock on the time row, the way `MODE_LST` and `MODE_SOLAR` show
their timebases: the big digits tick the other zone's time, the date row keeps the local civil date,
and the colons switch to `colon_alt_mode`, so the row can't be mistaken for local time. The reading is
GPS-disciplined UTC plus the zone's offset from its own transition table, taken every second, so it
follows that zone's daylight-saving changes on their own dates; no offset is stored. The sub-second
digits and the holdover dashing behave exactly as they do on the civil clock.

`zone2` takes the same format as `ZONE_OVERRIDE`, and sits beside it in `config.txt`. An IANA name is
resolved from the same `tzrules.bin` the main zone uses, into a second transition table held
alongside it. A literal `UTC`, `GMT`, `+HH:MM` or `-HH:MM` (`+05:30`, or `-8` with the minutes left
off) resolves immediately without reading the drive, and has no daylight saving; offsets beyond 14
hours are rejected. The mode needs no position.

Leave `zone2` unset, or name a zone `tzrules.bin` does not carry, and the time row shows dashes.
`MODE_ZONE2` is also on the menu (CAL > ZONE 2); the zone target is config-only.

## New configuration parameters

All of these go in `config.txt` like any other parameter, and can also be typed over the USB serial
port. Several can additionally be changed from the on-device menu — those are marked, and the
precedence between the two is explained in the menu section.

The clock reads `config.txt` at power-on and again whenever the file changes on the drive. Each time,
the file is the whole truth: a line you delete or comment out returns that setting to its default,
just as if the clock had been powered on with the new file. A setting the file does not mention keeps
whatever the menu or a serial command last gave it. The one exception is `MATRIX_FREQUENCY`, whose
removal takes effect at the next power-on.

### page_ms

```
page_ms = 5500
```

The dwell time per sub-screen, in milliseconds. Every date-row mode that pages honours it, including
`MODE_SUN`, `MODE_LATLON`, `MODE_TEMPCOMP`, `MODE_ADEV` and `MODE_STAR`. Default 5500, minimum 250.
Also settable from the menu (DISP > PAGE, shown in seconds).

### significance_fade

```
significance_fade = on
```

Replaces the fixed `Tolerance_time_*` ladder with measured uncertainty. When enabled, the clock
continuously computes a bound on its holdover time error, and each sub-second digit fades out
smoothly as the bound passes through its place value, rather than being dashed at a fixed time. A
digit that is still significant keeps ticking at partial brightness on its way out. At power-on the
sub-second digits start dark and only light once the clock can prove they're significant. Default
off. Also settable from the menu (DISP > SIG FADE).

The bound has two parts, both measured by the clock itself while it is locked:

- **The oscillator's offset.** If nothing is steering it out, the display drifts at that offset, so
  it is charged in full. With `freq_hold = on` it is steered out and not charged.
- **The oscillator's wander.** Once the offset is removed, what remains grows as the holdover time
  to the power 1.5, the mark of a frequency that random-walks. The clock learns the size of its own
  wander from how much its frequency changes between consecutive 17-minute averages, remembered
  over about a day and a half. Until it has 2.3 hours of lock it assumes twice a typical level.

The numbers behind it come from 24 days of once-a-second records from one production clock. The
earlier bound was a guess and was 6 to 350 times larger than that clock's real error, so the
millisecond digit went dark about 6 minutes into a holdover. On the same clock the digits now last:

| | unsteered | with `freq_hold = on` |
|---|---|---|
| millisecond digit starts to fade | 30 min | 1.2 h |
| millisecond digit dark | 47 min | 1.7 h |
| hundredths digit dark | 5.4 h | 8.2 h |

Replaying 102,000 holdovers from those records, the real error exceeded the bound in 0.001% of
them. Past a few hours the bound is deliberately loose, by 3 to 6 times at 12 to 24 hours. A clock
with a noisier oscillator widens its own bound through the wander it learns. `tc_dump` prints the
wander level in use and the bound at one hour.

With `tc_persist = on` the learned wander is saved alongside the temperature model and restored at
power-on, so the clock does not spend its first 2.3 hours on the default. It is written when first
learned and again only when the level in use moves by a quarter. `tc_reset` forgets it.

### seg_balance

```
seg_balance = on
```

Equalises per-segment brightness. The display is voltage-driven and all lit segments of a digit share
a common return path, so digits with fewer lit segments glow brighter — a `1` outshines an `8`,
worst at low brightness. `seg_balance` counters this in software by giving sparse digits
proportionally less duty, on both boards, with no change to the scan timing.

`on` (or `1`) applies a calibrated automatic curve that tracks the display brightness — this is the
intended setting. A number from 2 to 300 pins a fixed manual strength instead, for experiments:
values up to 100 are a linear blend (100 = exactly duty-proportional), and 101 to 300 overdrive it
with a power law, useful at the dimmest settings where the LED response is exponential and a linear
map under-corrects. Default off (stock behaviour). Requires a matrix frequency of at least ~4 kHz;
below that the balancing dither would visibly strobe and is disabled.

Balancing the date row requires the updated date-board firmware (`fwd.bin`); with a stock date board
only the time row is balanced.

### colon_balance

```
colon_balance = on
```

The colons are driven by their own PWM rail, not the segment scan, so out of the box they hold full
brightness while the digits dim around them. `colon_balance` ties the colon brightness to the display
brightness: `on` (or `1`) applies a calibrated curve — full brightness over the bright half of the
range, tapering linearly to a dim floor at the darkest — and a number from 2 to 256 pins a fixed
scale (of 256) for calibration sweeps. Default off. Leave it off until the digit brightness is
dialled in, then switch on.

Two anchors of the automatic curve are overridable per-hardware, exactly like the `BS` brightness
stops:

```
colon_full_at = 2048
colon_floor = 20
```

`colon_full_at` is the internal brightness level (DAC code, 0–4095, 0 = brightest) at or below which
the colons run at full scale; `colon_floor` is the minimum scale (of 256) reached at the dimmest
setting. The defaults are measured values from a production clock.

The menu's DISP > BALANCE toggle arms `seg_balance` and `colon_balance` together at their automatic
curves; the individual keys remain for calibration.

### brightness_report

```
brightness_report = on
```

Outputs one `$PMBRIT` sentence over USB serial each second, reporting where the automatic dimmer
is: the ambient light reading, the display brightness it chose, and what chose it. A host can then
place the clock on its `BS` brightness curve live, which the firmware otherwise shows only on its own
date row, in the brightness debug mode. Default off. Also settable from the menu (SYS > BRT MSG). The
sentence format is documented under USB serial output below.

### colon_alt_mode

```
colon_alt_mode = alt_sawtooth
```

The colon animation used while an alternate-timebase mode (`MODE_LST`, `MODE_SOLAR`, `MODE_ZONE2`) is displayed,
so those can never be mistaken for civil time at a glance. Takes the same names as `colon_mode`. If
you don't set it, the firmware guarantees it differs from your civil colon automatically (defaulting
to alt_sawtooth, or toggle if that's your civil choice); setting it explicitly disables that
guarantee, including setting the two equal if you really want to. Also settable from the menu
(DISP > ACOLON).

### cuckoo

```
cuckoo = trust
```

Scheduled display flourishes on the time row. The cadence is intrinsic, after the Westminster
pattern: a fixed small gesture on each quarter-hour, and the piece named by this key on the hour.
There is no interval knob. Default `off`, which disables both tiers. `trust` is the only piece in
the shipped catalogue; every other value, including the parked piece names in `CUCKOO_SPEC.md`,
parses to `off`, so a misspelt name cannot leave a stale piece performing. Also settable from the
menu (DISP > CUCKOO), where each value performs on the real digits as you select it.

Nothing is ever written to the date row, so whatever it holds — the date, a star countdown, an ADEV
octave — keeps reading straight through a flourish, and the feature asks nothing of the date board.

The quarter gesture (:15, :30, :45) is the same every time and carries no data: a shallow brightness
trough sweeps the six big digits left to right, each digit starting 30 ms after the one to its left
and dipping to half brightness and back over 400 ms. It is finished about 0.6 s after the boundary.
The colons and the sub-second digits are untouched, and holdover changes nothing about it.

`trust`, the hour piece, shows how much of the displayed time the clock can currently stand behind.
The whole row dips to a dim x-ray for 0.3 s, then a relight wave walks HH → MM → SS → ds → cs → ms
at 80 ms per digit, each digit coming back to the confidence the `Tolerance_time_*` ladder holds for
it at that moment:

| digit | relights on |
|---|---|
| the six whole-second digits | full once the clock has seen a PPS pulse or came up on a good battery-backed RTC; a dim trace if it has had neither |
| deciseconds | the better of PPS age against `Tolerance_time_10ms` and RTC-calibration age against `Tolerance_time_100ms` |
| centiseconds | PPS age against `Tolerance_time_10ms` |
| milliseconds | PPS age against `Tolerance_time_1ms` |

Within a window the digit is full while the age is under half the tolerance, then rolls off linearly
to dark at the tolerance itself, which is where the ladder would dash it. A clock that has had
neither anchor leaves all three sub-second digits dark for the piece. With every digit full the row
closes on one unified pulse and the piece ends about 1.5 s after the hour; otherwise the wave dies
at the honest position, holds that picture, and the dark digits fade back up to the live face, about
1.9 s in all. Both endings finish on the plain live face, and a digit that `significance_fade` has
already extinguished is never relit by a flourish.

Flourishes are refused, and one in flight is abandoned, in `MODE_STANDBY`, in the countdown and text
displays, and while an alternate timebase drives the time row (`MODE_LST` / `MODE_SOLAR`). They also
need the same dither canvas as `seg_balance`, so a matrix frequency below ~4 kHz skips them rather
than showing them badly; `seg_balance` itself need not be on, since the mirror runs at identity duty
when it is off. With `cuckoo = off` the display path is byte-identical to stock.

The flourishes are scheduled and stepped from the main loop, which the once-a-second timezone lookup
occupies for about 300 ms (see `zone_gate`). So with `cuckoo` set, the lookup waits for it: through
the last second before a quarter-hour, and while a flourish plays. That is a few seconds an hour; the
fix that arrived meanwhile is looked up as soon as the flourish ends. With `cuckoo = off` the lookup
is never held.

```
cuckoo_preview = trust
```

Serial-only, and ignored in `config.txt` so that loading a file never makes the clock perform. Plays
one flourish immediately, without changing `cuckoo`: `nod` plays the quarter gesture, `trust` plays
the hour piece, `on` plays whatever `cuckoo` is currently set to (nothing, if that is `off`). A
second preview replaces one already running.

### star_max_mag

```
star_max_mag = 1.5
```

Trims the star transit catalogue to stars brighter than this apparent magnitude, applied at boot when
`STARS.BIN` is loaded. Smaller numbers mean fewer, more famous stars: 1.5 keeps roughly the two dozen
first-magnitude stars, 2.5 admits the whole supplied file. Default 6.0 (no trim).

### config_write

```
config_write = on
```

Lets the clock write its own menu choices into `config.txt`, so the file shows what the clock is
doing without a computer running `pccd` (which otherwise does this: see `menu_export` under USB
serial output). Default off.

It writes only if no computer has connected since power-on, which in practice means on a charger. A
computer that has the drive mounted keeps its own copy of the file and would not see a change made
underneath it. With a computer attached, the choice stays in the store as before, and `pccd` writes
it if it is running.

What it does to the file:

- A value that fits where the old one stands is written there.
- Otherwise a new line is added at the end of the text and the old line is blanked. A setting made of
  several keys (TEMPCOMP, BALANCE) is added as one block of lines.
- Brightness on `AUTO` is written as `brightness = -1`.
- A comment records it: `# synced 2026-11-12 08:45 by the clock`.
- The file can only grow into the unused part of the 16 KB cluster it already ends in. When it does,
  the gap up to the next 4 KB boundary is filled with spaces, which later lines replace, so the file
  may end in a run of spaces. A choice there is no room for stays in the store.

Everything else in the file is left byte for byte. After writing, the clock reads the file again and
`config.txt` takes each setting back by the ordinary rule (see [Where settings
live](#where-settings-live)), so the stored choice is deleted and the file is the one record.

It is safe against a power cut at any moment. The clock rewrites the file's own 4 KB flash sectors,
and a sector must be erased before it is written; so the new contents are first written to a spare
page inside `SETTINGS.BIN` with a note of where they belong, and a rewrite that was interrupted is
completed at the next power-on. That includes the one sector of the directory it ever writes (to
record the file's new size), which it can recover even though the directory is how files are found.
It needs a usable `SETTINGS.BIN`, and a FAT12 or FAT16 volume, which the clock's drive is.

### zone_gate

```
zone_gate = on
```

The stock clock looks its timezone up from the GPS position every second, so that a clock carried
across a boundary changes zone at once. Each lookup reads the boundary map from the drive and
occupies the main loop for about 300 ms. That is the default here too.

With `zone_gate = on` the clock looks the zone up again only when its position has moved about
0.5 km (0.005°) from the last fix whose zone loaded. That is around a hundred times the jitter of a
stationary GPS fix, and far finer than any timezone boundary. A lookup that fails (the map file
missing, a computer using the drive, the zone's rules not found) is tried again at the next fix, and
so is the position after a `ZONE_OVERRIDE` is removed or fails to load.

With either setting, a computer that is using the drive comes first. The lookup reads the map
through the same flash chip the computer reads the drive through, and a read or write from the
computer that arrives while the lookup has the chip fails. So no lookup starts while the computer is
reading or writing, nor for two seconds after it stops, and one already running is given up at the
computer's first read. The position is looked up once the drive is quiet. The stock clock holds off
for a write only, and waits inside the lookup for reads to finish, which stops the main loop for as
long as the computer goes on reading; the watchdog's limit is 8 s. One clock with `watchdog = on`
and `zone_gate` off restarted while a computer was reading the drive. With this change the same
reads, `TZMAP.BIN` three times at 16 s each, did not restart it. The lookup's side is checked by
`mk4-time/test/zone_host_test.c`.

A read that arrives while a lookup already has the chip still fails, as in stock, and a computer
takes that badly. On the same clock, just after the drive mounted, one read hung for 30 s and one
returned wrong data. So with a computer attached, `zone_gate = on` is the setting to use: a clock
that is not moving then makes no lookups for a read to land in.

What it buys is the main loop's time. Everything drawn from interrupts is unaffected either way: the
time, the date and the sub-second digits. What runs in the main loop waits behind each lookup: the
menu and the buttons (up to 0.3 s late), page changes in the paged modes, and the brightness
weighting `seg_balance` gives each digit, which for the length of a lookup stays as it was when the
lookup began. On the fast digits that may show as a faint once-a-second flicker at low brightness;
this has not been checked on a clock. Default off.

### ms_align

```
ms_align = on
```

Starts each second's millisecond count at the GPS pulse. The PPS handler restarts the millisecond
timer a few microseconds after each pulse, so the timer's 1000th tick falls a few microseconds after
the next pulse, inside the handler, and is left pending. Without this key (the stock handler) that
tick runs when the handler returns and is counted as the first millisecond of the new second: the
count, the millisecond digit and the roll-over of the seconds then run one millisecond ahead of GPS.
On one clock, 30 hours of `$PMTXTS` showed that in 98.8% of locked seconds. With `ms_align = on` the
handler drops the leftover tick.

Whether a clock has the leftover tick depends on its oscillator. One that runs a little slow restarts
the timer before the tick arrives, and one that runs more than a few parts per million fast has the
tick before the pulse; both count correctly as stock, and the key changes nothing on them. Only an
oscillator within a few parts per million fast of nominal leaves the tick inside the handler. A tick
still pending when the timer is restarted can only belong to the second that has ended, so dropping
it cannot take a millisecond from the new one.

This rests on one clock's own timing reports and on the emulator (`pps_edge_check` in PCC). It has
not yet been confirmed by filming a clock. Default off; recommended on.

### watchdog

```
watchdog = on
```

Arms the microcontroller's independent watchdog. The time row is drawn from an interrupt, so a
firmware hang does not look like one: the digits can freeze on a believable time, or keep counting
while the timezone, the menu and USB are dead behind them, until someone cycles the power. With the
watchdog armed, a main loop that stops for 8 seconds resets the clock instead. It comes back from
the battery-backed RTC in about a second and re-locks to GPS.

The watchdog is armed only once the clock is running, never during a firmware update, and a reset
always stops it, so the bootloader is unaffected. If it fires three times in a row it stands down
for that boot rather than reboot forever, and re-arms after a minute of normal running. Once armed
it cannot be switched off: `watchdog = off` takes effect at the next reset. `wdt_dump = on` over
serial (below) says whether it has ever fired. Default off. Also settable from the menu (SYS >
WATCHDOG), under the same rule: on arms it at once, off waits for the next reset.

### pps

```
pps = on
```

Outputs one `$PMTXTS` timing sentence over USB serial on each GPS PPS pulse, carrying the
sub-millisecond phase measurement made at the edge, for host-side jitter and drift analysis. When on,
the sentence also carries a USB SOF-correlation tail that lets a host place the edge on its own clock
to around a microsecond despite USB delivery jitter; a host that only needs the phase can ignore the
extra fields. The USB start-of-frame interrupt (a cheap 1 kHz latch) is always enabled; this key only
decides whether the sentence is sent. With no computer attached it is dropped before it is formatted.
Default off. Also settable from the menu (SYS > PPS MSG). The sentence format is documented under USB
serial output below.

### Temperature compensation

The clock's short-term timekeeping between PPS pulses, and its holdover when GPS is lost, are limited
by how the two crystals drift with temperature. While GPS-locked the clock can measure this for
itself: it has a die temperature sensor, a per-second phase measurement against the PPS, and the
existing 63-second RTC calibration. The temperature compensation system learns a ppm-versus-
temperature model for both oscillators, then uses it during a GPS outage to steer the display
timebase and to keep the battery RTC trimmed for the next power-up.

Everything defaults off; with none of the keys set the behaviour is stock.

```
tc_learn = on
tc_apply = on
tc_rtc = on
```

`tc_learn` accumulates (temperature, ppm) samples while locked and periodically refits the models.
`tc_apply` steers the display timebase from the model during holdover — the correction applied is the
temperature-driven *change* since the moment GPS was lost, so it engages glitch-free at zero and
grows only as the temperature moves. `tc_rtc` additionally trims the battery RTC's calibration
register from the model while GPS is absent, so the RTC hands over better time across a power loss.
The steering reads the die temperature in fractions of a degree, filtered over about two minutes, so
a reading that sits between two whole degrees does not chop the rate; the display and `$PMTXTS` still
show whole degrees.
The menu's DIAG > TEMPCOMP toggle arms `tc_learn`, `tc_apply` and `tc_persist` together — switch the compensator on from the front panel and its learned model persists across power-off.

```
tc_t0 = 40
tc_engage_s = 2
tc_max_ppm = 100
```

`tc_t0` is the model's centre temperature in degrees C — the polynomial's reference origin, not a
temperature the die necessarily reaches (default 40; a unit whose die runs 26–36 °C still uses 40 as
its origin). `tc_engage_s` is how many seconds of PPS absence before steering engages (minimum and
default 2). `tc_max_ppm` is a hard clamp on the applied correction (default 100).

```
tc_hse_b = 0.00227
tc_hse_c = -0.000412
tc_lse_a = 15.3113
tc_lse_b = -0.67777
tc_lse_c = -0.031479
```

(The values above are a real unit's learned model, exactly as its `tc_dump` printed them.)

Pasting coefficients freezes the model — the values are asserted and learning no longer changes them.
The main oscillator (HSE) model is used through temperature differences only, so it has no `a` term:
just slope (`ppm/°C`) and curvature (`ppm/°C²`) about `tc_t0`. The RTC crystal (LSE) model is
absolute ppm. You don't write these by hand: the `tc_dump` serial command prints the learned model in
exactly this form, ready to paste. Setting a coefficient to `nan` unfreezes that slot.

```
tc_seed = on
tc_seed_lo = 26
tc_seed_hi = 36
```

Warm start: with `tc_seed = on`, pasted coefficients load as an *evolving* starting point rather than
a freeze — the clock is compensated from the first second, keeps learning, and hands over to its own
data once that data is at least as rich as the seed. `tc_seed_lo` / `tc_seed_hi` record the seed's
temperature coverage (the model is never extrapolated beyond it); `tc_dump` prints them so a paste
round-trips. Over serial, send the coefficients first and `tc_seed = on` last — the order `tc_dump`
prints.

With `tc_persist = on` the learned model is also saved automatically to the settings store in
`SETTINGS.BIN` and warm-starts itself on every boot — so a pasted seed block is no longer required
for day-to-day power cycles. It is still worth keeping in `config.txt` as the recovery point: a
factory reset (or losing `SETTINGS.BIN`) wipes the stored model, and the file's block is what
re-seeds the clock immediately afterwards.

```
tc_persist = on
```

Automatically persists the learned model to a dedicated retained store (separate from `config.txt`
and the menu settings), so the very first holdover after a power-up is already compensated instead of
waiting to re-learn. Only a well-supported model is saved — enough samples, real temperature
coverage, a believable fit — at most once every 30 minutes and only when it has moved meaningfully,
so the flash lasts decades. On boot the stored model loads as an evolving seed; `config.txt` still
wins per-key, so pasted coefficients override it. The store lives inside `SETTINGS.BIN` (see Flash
memory files below). The same record also keeps the wander level learned for `significance_fade`,
whether or not a temperature model is stored. Default off.

### freq_hold

```
freq_hold = on
```

Holds the oscillator's measured frequency through a GPS outage. In holdover the display runs on the
main oscillator at its nominal rate, so it drifts at that oscillator's own offset from nominal: a
fixed error, usually larger than anything temperature does. The clock measures the offset exactly
while locked, by counting core clock cycles between PPS pulses, and with `freq_hold = on` it steers
that offset out as soon as GPS is lost. Only the rate changes; the displayed time does not jump.

The estimate is the median of the last five 16-second blocks, about 80 seconds of lock, and needs
three of them before it is used: 59 seconds of lock, with the 11 that are skipped while the receiver
settles. The seconds just before a loss, when a failing fix may already be
disturbing the PPS, are left out. It works alone or together with `tc_apply`: the two corrections
add, and `tc_engage_s` and `tc_max_ppm` apply to the total. `tc_dump` prints the measured offset.

Measured on one production clock over 24 days: the offset was +0.12 ppm, steady to within 0.015 ppm.
Replaying 44,000 GPS losses on that recording, the typical error after an hour of holdover fell from
386 µs to 7 µs, and after six hours from 2.4 ms to 0.15 ms. Default off. Also settable from the menu
(DIAG > F HOLD).

## USB serial output

As before, the serial port accepts the same `key = value` lines as `config.txt`. The following
commands are serial-only — they're ignored if left in `config.txt`, so a pasted dump can't re-trigger
itself on every config load.

```
tc_dump = on
```
Prints the learned temperature model as ready-to-paste config lines (a comment header, `tc_t0`, the
`tc_hse_*` / `tc_lse_*` coefficients, and `tc_seed_lo` / `tc_seed_hi`), plus two checksummed
machine-readable sentences:

```
$PMTXTC,H,<n>,<tmin>,<tmax>,<b>,<c>,<V|->*CC
$PMTXTC,L,<n>,<a>,<b>,<c>,<V|->*CC
```

| field | meaning |
|---|---|
| `H` / `L` | which oscillator: H = main (HSE), L = RTC crystal (LSE) |
| `n` | lifetime sample count for that oscillator |
| `tmin`, `tmax` | (H only) learned die-temperature coverage, °C |
| `a` | (L only) absolute offset at `tc_t0`, ppm |
| `b`, `c` | slope ppm/°C and curvature ppm/°C² about `tc_t0` |
| `V` / `-` | model valid / no usable fit |

```
tc_reset = on
tc_forget = on
```
`tc_reset` clears the live learned data (a cold restart; with `tc_persist` on it also wipes the
retained copy). `tc_forget` erases only the retained flash copy, leaving live learning untouched.

```
adev_dump = on
hdev_dump = on
```
Each prints the current stability curve as one checksummed sentence. `$PMADEV` is the overlapping
Allan deviation; `$PMHDEV` is its Hadamard twin, whose third-difference kernel cancels linear
frequency drift (a temperature ramp or aging), so the long-τ octaves report the oscillator rather
than the ramp. Both share the shape:

```
$PMADEV,<epoch>,<tau0>,<valid>,<noct>,<sigma_0>,...,<sigma_noct-1>*CC
```

| field | meaning |
|---|---|
| `epoch` | Unix time the sentence was generated |
| `tau0` | base averaging time in seconds (currently always 1); τ<sub>k</sub> = tau0 × 2<sup>k</sup> |
| `valid` | contiguous 1 Hz phase samples behind the estimate (confidence) |
| `noct` | number of octaves that follow |
| `sigma_k` | σ<sub>y</sub>(τ<sub>k</sub>), fractional frequency, scientific notation |

```
star_dump = on
```
Prints the current soonest-transit list as one checksummed sentence:

```
$PMSTAR,<n>,<name>,<sec>,<alt>,<dir>,...*CC
```

| field | meaning |
|---|---|
| `n` | number of entries that follow (up to 8) |
| `name` | 4-character star name, per entry |
| `sec` | seconds until that star's next upper culmination |
| `alt` | altitude at culmination, whole degrees |
| `dir` | `S` or `N` — whether it culminates due south or due north of you |

```
menu_dump = on
```
Prints one line reporting whether the on-device menu settings persist in `SETTINGS.BIN` or are
RAM-only, and if RAM-only, why (no `SETTINGS.BIN`, the file is fragmented or too small, or the
flash chip failed a read, in which case the file is left untouched until the next power-on). Useful
for checking whether your settings will survive a power cycle. The line also gives the
microcontroller's flash size, `flash=256KB` for an STM32L476RC or `flash=1024KB` for an STM32L476RG,
which is the easiest way to find out which one your clock was built with.

```
wdt_dump = on
```
Prints one line reporting the watchdog (see `watchdog` above): whether it is armed, how many times
it has reset the clock since power was applied (`resets`), how many of those were in a row
(`consecutive`), and `last_tag`, the part of the main loop that was running when it last fired.
`-` means it has not fired. All of these are forgotten when power is removed.

| `last_tag` | the main loop was in |
|---|---|
| 0 | start-up, before the main loop |
| 1 | the menu |
| 2 | display balance, colons, the brightness report |
| 3 | the timezone lookup |
| 4 | config and file housekeeping |
| 5 | USB power sensing, the temperature reading |
| 6 | serial output, temperature compensation, the settings store |
| 7 | battery voltage, sun and moon |
| 8 | the paged display modes, star transits |
| 9 | the sidereal, solar and second-zone time row |

```
# watchdog: cfg=1 armed=1 timeout=8000ms resets=0 consecutive=0 last_tag=- -- ARMED
```

```
menu_export = on
```
Sends the menu's stored choices in the words `config.txt` uses, one setting a line, then a closing
line:

```
$PMCFG,<gen>,<n>,<key>,<value>*CC
$PMCFG,<gen>,0,END,<count>*CC
```

`gen` is the store's generation, the same on every line of a set; `n` counts from 1; `count` is the
number of lines before the closing one. An empty `value` means `config.txt` should have no line for
that key (brightness on `AUTO` has no value to write). A setting made of several keys sends each:
TEMPCOMP sends `tc_learn`, `tc_apply` and `tc_persist`. The clock also sends a set by itself after
every saved menu change.

The purpose is to let a host put the lines into `config.txt`, so the file shows what the clock is
doing. When it does, each line is new or changed, so by the rule under [Where settings
live](#where-settings-live) the file takes the setting back and the stored choice is deleted: the
file becomes the one record. `pccd`, the PCC daemon, does this without being asked.

```
factory_reset = on
```
Factory-resets the on-device menu: erases every setting changed with the two-button menu and
immediately re-reads `config.txt`, returning the clock to exactly what the file says. No reboot
needed. Note the on-device REBOOT chord only reboots — it keeps your menu settings; the on-device
equivalent of this command is SYS > RESET in the menu.

### The $PMTXTS timing sentence

With `pps = on`, one sentence per PPS pulse:

```
$PMTXTS,<seq>,<epoch>,<subms>,<systick>,<load>,<calerr>,<sincecal>,<temp>,<flags>[,<dwt_pps>,<sof_frame>,<dwt_sof>]*CC
```

| field | meaning |
|---|---|
| `seq` | increments every PPS edge; gaps reveal missed pulses |
| `epoch` | Unix time (UTC) at the edge |
| `subms` | the firmware's modelled millisecond-of-second at the edge, 0–999 |
| `systick` | SysTick counter value captured at the edge (a down-counter) |
| `load` | SysTick reload value (constant, e.g. 79999 at 80 MHz), sent so the host needn't assume the core clock |
| `calerr` | signed RTC crystal cycle error over the 63 s calibration period; ppm = calerr × 10⁶ / (32768 × 63) |
| `sincecal` | seconds since the last successful RTC calibration (holdover age) |
| `temp` | die temperature, °C |
| `flags` | hex: bit0 GPS data valid, bit1 PPS seen, bit2 RTC good |

The modelled sub-second position at the edge — the phase error against GPS — is
`subms + (load − systick)/(load + 1)` milliseconds.

With `ms_align = on`, a locked clock reports `subms` 999 with `systick` a few hundred: a few
microseconds short of the second, which is the time the PPS handler takes to restart the millisecond
counter. Without it (the stock handler) a locked clock mostly reports `subms` 0 with the same small
`systick`: a leftover tick from the old second is counted as the first millisecond of the new one, so
the count runs one millisecond ahead of GPS in most locked seconds (98.8% of them on one clock over
30 hours). Either way `subms` and `systick` are read as one value, so a counter that has just wrapped
is never paired with a count that has not yet moved on. A host that folds the phase by whole
milliseconds reads both forms the same way.

The last three fields are the SOF-correlation tail, present once USB has enumerated: `dwt_pps` is a
free-running 80 MHz cycle count latched at the PPS edge, `sof_frame` the 11-bit USB frame number of
the most recent start-of-frame, and `dwt_sof` the cycle count at that SOF. A host that can read each
USB frame's own arrival time in hardware can place the PPS edge on its clock as
`hostTime(sof_frame) + (dwt_pps − dwt_sof)/f_dwt`, immune to the several milliseconds of USB read
jitter; successive `dwt_pps` deltas self-calibrate `f_dwt`. Parsers that only want the phase can
treat the sentence as 9 fields and ignore any extras.

### The $PMBRIT brightness sentence

With `brightness_report = on` (or SYS > BRT MSG in the menu), once a second:

```
$PMBRIT,<adc>,<dac>,<src>,<segk>,<colon>*CC
```

| field | meaning |
|---|---|
| `adc` | ambient light: the phototransistor's raw ADC reading, 0–4095 |
| `dac` | display brightness, 0–4095, on the scale of the second number of a `BS` stop: 0 is dark, 4095 full |
| `src` | what set it: `A` the automatic curve, `M` a manual override (the `brightness` key, or `BRIGHT` in the menu), `S` standby |
| `segk` | effective per-segment balance strength (`seg_balance`), 0 when off |
| `colon` | applied colon brightness scale (`colon_balance`), of 256; 256 is full |

With `src` = `A` in steady light, (`adc`, `dac`) is a point on the active `BS` curve; after the light
changes, `dac` settles onto it within about a second, because the dimmer smooths its steps. In standby
the display is off, and `segk` and `colon` read 0.

## The on-device menu

With this firmware the two buttons also give you a settings menu, so the common adjustments no
longer need a computer. It needs the updated date-board firmware (`fwd.bin`) as well as the time-side
update: the date board is what reads the buttons, and the menu is driven by a small protocol it emits
when both buttons are held. With a stock date board the menu stays dormant and holding both buttons
keeps its old meaning (reset).

The menu never touches the time row — the big digits keep showing live time throughout. All menu text
appears on the 10-character date row.

### Entering the menu, and the chord

Hold both buttons together. After about 0.8 s the date row shows `SETUP`; release both buttons while
it's showing and you're in the menu.

Keep holding instead, and the label steps every 0.7 s through a short rolling cycle. Releasing fires
whatever is currently shown — so you read the label, and let go on the one you want. A stage showing
`----` is a harmless no-op buffer. What the stages offer depends on where you are:

- At the clock: `SETUP`, then `----`; on the *second* time around the cycle the third stage becomes
  `REBOOT` (about 4.3 s of holding) — this resets the clock, exactly like the old both-buttons hold,
  and deliberately can't be reached by a brief over-hold of the menu gesture.
- In the section list: `ENTER`, `EXIT`, `CLOCK`.
- In an item list: `EDIT`, `BACK` (to the sections), `CLOCK`.
- In a value editor: `APPLY`, `----`, `CANCEL` — commit and discard are separated by the buffer
  stage, so overshooting an APPLY can never silently discard the edit. On/off items show `DONE`
  instead (they save on any shallow release); the deep stage is still `CANCEL`. The strobe, which
  keeps nothing, shows `STOP`, `----`, `STOP`.

The deep (third) stage is a consistent bail-out: from anywhere inside the menu it returns to the
clock.

Everywhere in the menu, the two buttons individually mean next / previous. Fifteen seconds without a
press abandons the menu and restores the clock row; about three seconds before that strikes, the row
flickers once as a warning. An abandoned edit is reverted, exactly like CANCEL.

### Layout

The menu is five sections; ENTER drops into the item list of the shown section, and re-entering the
menu resumes where you left off.

**CAL** — the calendar/date modes, each an on/off row: `ISO 8601`, `ISO ORD`, `ISO WEEK`, `UNIX`,
`JULIAN`, `MOD JD`, `UTC OFFS`, `TZ NAME`, `WEEKDAY`, `WKDAY DD`, `WDY MMDD`.

**ASTRO** — the astronomy modes: `SUN`, `SUN AZEL`, `MOON`, `GRID`, `LAT LON`, `LST`, `SOLAR`,
`STAR`, plus a read-only `STARS` row (below).

**DISP** — display settings: `BRIGHT` (fixed brightness override; scrub the raw 0–4095 level with
live preview, or step below zero for `AUTO` to return to the ambient sensor), `BALANCE` (the
segment + colon brightness equalisers, both at their automatic curves), `COLON` and `ACOLON` (the
civil and alternate-timebase colon animations: `SLOWFADE`, `HEARTBt`, `1PPS SAW`, `ALT SAW`,
`TOGGLE`, `FULL`), `PAGE` (the paged-mode dwell, shown in seconds), `SIG FADE`, the `STANDBY`
mode row, and `STROBE` (the strobe on the small digits, below).

**DIAG** — diagnostics: `TEMPCOMP` (arms the temperature-compensation learn + apply + persist trio — this is the
enable; the read-out is `TC DATA`), `F HOLD` (`freq_hold`: hold the measured oscillator frequency when
GPS is lost), `SATVIEW`, `ADEV`, `TC DATA` (the `MODE_TEMPCOMP` read-out), `FW CRC`, `VBAT`, plus a
read-only `PPS` row.

**SYS** — system: `PPS MSG` (the `$PMTXTS` timestamp sentence — not a hardware 1PPS output), `BRT MSG`
(the `$PMBRIT` dimmer report), `NMEA` (`ALL` / `RMC` / `NONE`), `MATRIX` (the matrix frequency in kHz,
floored at 8 kHz here to keep the display flicker-free while you scrub; `config.txt` can still reach the
1 kHz hardware floor), `WATCHDOG` (the independent watchdog; on arms it at once, off waits for the
next reset), and `RESET` (factory reset, below).

### Editing values

EDIT opens the value editor. Every change applies live — brightness scrubs the real display, colon
choices preview on the real colons (even the alternate colon, whichever mode you're in), the matrix
frequency retunes as you step. APPLY keeps the value; CANCEL (or the idle timeout) puts everything
back.

Number editors accelerate: tap for single steps, hold for an auto-repeating run that doubles its
increment as it goes, snapping to round values so you can't sail past a target. Pause or reverse and
it's back to single steps. A resting value blinks slowly to say "you are setting this"; it stays
solid while you're actively scrubbing.

Trying to switch off the last enabled mode is refused with `LASt` — the clock never lets you strip
the mode ring bare.

### Info rows

Two rows are read-only live read-outs (they offer no EDIT):

- **DIAG > PPS** — `PPS LOCK` while disciplined, `HOLD 47` with the holdover age in seconds once
  pulses stop, `PPS ----` if no pulse has ever been seen.
- **ASTRO > STARS** — `STARS 93` reports how many catalogue entries loaded from `STARS.BIN`.
  `STARS 0` means no valid file — the transit mode shows `STAr ----` until one is provided.

### The strobe

DISP > STROBE lights the three small digits (tenths, hundredths and thousandths of a second) for one
millisecond in every N and leaves them dark for the rest. Each flash shows the digits of that
millisecond. When N matches the pace of a digit, that digit stands still. A little off, and it counts
slowly up or down. The rest of the time row is not touched.

EDIT starts it, always at `10.00`. Button 1 goes down this table and button 2 goes up. The date row
shows the station, which is the time between flashes in milliseconds, and does not blink as other
resting values do. From `100` up, that number is also the step the digits take:

| Station | What the small digits do |
|---|---|
| `9.90` | The last digit runs backwards, about ten a second. |
| `9.99` | The last digit counts down, one a second. |
| `10.00` | The last digit stands at 0. |
| `10.01` | The last digit counts up, one a second. |
| `10.10` | The last digit counts up, about ten a second. |
| `100` | 000 100 200 to 900. |
| `101` | 000 101 202 to 909, then 010 111 212. |
| `111` | 000 111 222 to 888, again in every second. |
| `125` | 000 125 250 375 500 625 750 875. |
| `200` | 000 200 400 600 800. |
| `250` | 000 250 500 750. |
| `900` | 000 900 800 700: the tenths walk down. |
| `999` | 000 999 998 997. |
| `1000` | 000, once a second. |
| `1001` | 000 001 002 003. |
| `1100` | 000 100 200 300: the tenths walk up, one flash every 1.1 s. |
| `1111` | 000 111 222 to 999, then 110 221, one flash every 1.1 s. |

The stations from `101` on begin at .000, so their first flash can take a second to come. `999`,
`1000` and `1001` begin alike and differ from the second flash on.

In a countdown the digits run down, and every figure is mirrored: 9 stands for 0, and up for down.
`111` shows 999 888 777 to 111, `10.00` stands at 9, and `900` walks up.

The still stations, `10.00`, `100` and `1000`, read the crystal against GPS. The flashes are
timed by the clock's own crystal, uncorrected, and the digits by GPS. If the ms digit leaves 0, the
crystal has drifted against GPS since the station was chosen. A digit that climbs means a slow
crystal, one that falls a fast one; in a countdown it is the other way round. This holds only while the
clock is locked to GPS. `111` cannot show it, because it starts again in every second.

Half a millisecond of drift moves the digit by one, and every further millisecond moves it again. At
5 parts per million that is after about 100 seconds and then every 200, at 0.8 after about ten
minutes. A digit that stands still for the whole ten minutes that the strobe runs unattended is the
reading of a good crystal.

Read the still stations with `ms_align = on`. With it off, on a clock whose count runs one millisecond
ahead in most seconds (see [ms_align](#ms_align)), they hop by one in some seconds. That is the count
and not the crystal. The figures of the other stations are one off in such a second too.

When GPS comes back after a gap, the count can jump, and the figures jump with it. `111` is right again
from the next second. Any other station stays shifted until you choose it again.

Only digits that count are strobed. Dashes, the zeros of a countdown that has run out, and the time
row under `UTC OFFS` and the display test stay as they are, so on a clock that has been without GPS
long enough to show three dashes EDIT changes nothing on the time row.

The strobe is worked from the menu only and stores nothing. It runs while the editor is open. Hold
both buttons and let go on either `STOP` to end it. The fifteen-second rule is held off for the first
ten minutes after EDIT, so a strobe left alone ends by itself after ten minutes and fifteen seconds. A
setting changed earlier in the same visit to the menu is saved when the menu closes, so unplugging the
clock while the strobe runs loses it.

### Factory reset

SYS > RESET erases every setting you've changed with the menu **and everything the clock has
learned** — the stored and live temperature-compensation model included — then immediately re-reads
`config.txt`, returning the clock to exactly what the file says (a `tc_*` seed block in the file
re-seeds compensation on the spot). Menu choices the clock has already written into `config.txt`
(`config_write = on`) are part of the file by then, so a reset keeps them: delete those lines to undo
them. It is the same thing as the `factory_reset` serial command. EDIT
opens a `DELETE ALL` confirm screen: APPLY fires it (the row flashes `DONE`), CANCEL backs out.
This is deliberately a different thing from the REBOOT chord, which restarts the clock but keeps
your settings.

### Where settings live

Menu changes take effect immediately and are written to `SETTINGS.BIN` on the USB drive (see below)
shortly after you return to the clock face, so they survive power-off. If that file is missing or
unusable, settings still work but are RAM-only, lost at power-off. `menu_dump = on` over serial
reports which of these your clock is doing.

Only the settings you actually changed are recorded, so `config.txt` remains the source of truth for
everything else. When both have an opinion about the same setting, the rule works one setting at a
time:

- `config.txt` does not mention it: the menu's choice applies.
- `config.txt` mentions it, and that line is the same as when the clock last read the file: the
  menu's choice still applies. Editing some other line does not undo it.
- That line is new, or has changed: the file wins, and the menu's choice is deleted. It does not
  come back if you remove the line later.

Removing a line never beats the menu: the file has stopped having an opinion, so the menu's choice
(or, with none, the default) applies.

The clock does not have to be running, or to have caught up, when you change the file. The store
keeps what `config.txt` said the last time the two were merged, so a clock that is plugged into a
computer, edited and unplugged makes the same comparison at its next power-on. A setting made of
several keys counts as one: `tc_learn`, `tc_apply` and `tc_persist` are the menu's TEMPCOMP, and
`seg_balance` and `colon_balance` its BALANCE; change any of them and the file takes the whole
setting back, with the keys it does not mention returning to their defaults.

With `pccd` running on a computer the clock is plugged into, a menu choice does not stay hidden in
the store: the clock sends it as a `config.txt` line (`$PMCFG`, under USB serial output), `pccd`
writes it into the file, and the file is then the one record. With no computer, the store keeps the
choice and the file catches up at the next connection.

A store written by an earlier build has no memory of the file. Until its first save under this build
it uses the earlier rule: the menu's choices stand only while `config.txt` still has the modification
time it had when they were made, and otherwise the file wins every setting it mentions.

## Flash memory files

Two new files join `config.txt`, `tzrules.bin` and `tzmap.bin` on the USB drive.

### SETTINGS.BIN

The firmware keeps its settings store (on-device menu changes plus the retained temperature-
compensation model) inside `SETTINGS.BIN`: a 16 KiB file whose four 4 KiB clusters the firmware
rewrites in place through the flash driver, without ever touching the FAT metadata. Rules:

- Create it **first** on a freshly formatted volume, so it is contiguous — the firmware verifies
  contiguity at boot and falls back to RAM-only settings (lost at power-off) if the file is
  fragmented, missing, or under 16 KiB.
- Fill it with `0xFF` (the erased state of the flash):
  `tr '\0' '\377' < /dev/zero | dd bs=4096 count=4 of=SETTINGS.BIN`. A zero-filled file also works —
  the firmware erases it on first use.
- Treat it as **opaque**: don't edit, copy over, or defragment it. If a host tool rewrites or moves
  it, the firmware detects this before its next write, re-resolves the file's location and
  re-initialises it (stored settings reset to the live values; nothing else on the volume is
  touched).

Every clock uses this file, whichever STM32L476 it was built with. Earlier betas kept settings in
internal flash on 1M-flash (STM32L476RG) clocks instead; this build doesn't read those, so an RG
clock starts from `config.txt` after upgrading: re-apply any menu changes, and a persisted
temperature model re-learns. `menu_dump = on` over serial tells you whether the store is in use
and, if it's RAM-only, why.

### STARS.BIN

The star-transit catalogue, generated by `generate-stars.py` in the qspi folder from the HYG v4.1
database (CC0): the naked-eye stars people actually recognise, default magnitude ≤ 2.5 — 93
stars, magnitude-sorted. Little-endian format:

| offset | size | field |
|---|---|---|
| 0 | 4 | magic `MST1` |
| 4 | 2 | record count (u16) |
| 6 | 2 | record length (u16, = 14) |
| 8 | 2 | magnitude scale (u16, = 100) |
| 10 | 6 | zero padding |

then `count` 14-byte records:

| offset | size | field |
|---|---|---|
| 0 | 2 | RA (u16): round(ra_hours / 24 × 65536) |
| 2 | 2 | Dec (i16): round(dec_degrees × 100) |
| 4 | 2 | magnitude (i16): round(mag × 100) — used only for the `star_max_mag` cut |
| 6 | 4 | name, 4 chars uppercase, space-padded, unique |
| 10 | 2 | proper motion in RA (i16, mas/yr, μ<sub>α</sub>* including cos δ) |
| 12 | 2 | proper motion in Dec (i16, mas/yr) |

Positions are J2000; the firmware applies proper motion and precession itself. Legacy 10-byte records
(the same layout without the two proper-motion fields) are also accepted, with proper motion treated
as zero. The loader validates the header and every record; a missing or malformed file — or a valid
one whose every record is trimmed away by `star_max_mag` — yields an empty catalogue, and the mode
shows `STAr ----`. There is no baked-in substitute.

To regenerate: `python3 generate-stars.py` writes `output/stars.bin` (set `STAR_MAG_CUT` in the
environment for a different magnitude cut); copy it to the drive as `STARS.BIN`. Names are chosen for
the 7-segment font — every letter renders, though I, O, S, Z read as 1, 0, 5, 2.

## Version numbers

The version train for this series: the time board is **0.0.5** (upstream's latest release being
0.0.4) and the date board is **0.0.2** — those are the versions the images in `qspi/output` carry and
the versions this documentation describes.

Both boards' reported versions carry a per-build tag: `0.0.5+1783851034` / `0.0.2+1783835902`, where
the suffix is the build time in Unix seconds (a bare source checkout without the pre-build step
reports `+dev`). This exists because of how updates work: the bootloader only flashes an image whose
CRC differs from what's already loaded, so two builds of identical source made the same day could
otherwise produce byte-identical images and the "update" would be silently skipped. The tag makes
every build byte-unique — a reflash always takes — and lets you tell same-day builds apart from the
version string.
