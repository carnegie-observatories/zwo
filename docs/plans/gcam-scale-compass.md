# gcam: scale bar and N/E arrows on the image — Plan

**Status:** implemented on branch `feature/gcam-scale-compass`, phases
1 to 3. Tested against the emulator on macOS (XQuartz) and on Linux
(Xvfb), see § Verification. Not yet tested on the sky. Line references
are to upstream `main` at `2515763` (v1.4).

## What this is

Two marks on the guider image, placed as Aladin places them at the
bottom of its view:

- **Bottom left:** a scale bar with its length written above it
  (`10"`, `20"`, `1'`).
- **Bottom right:** an "L" with arrowheads and the letters `N` and `E`.

```
+----------------------------------------------------+
|                                                    |
|                      image                         |
|                                                    |
|                                              N     |
|  20"                                         ^     |
|  |------------|                         E <--+     |
+----------------------------------------------------+
```

The "L" turns with the sky, so the drawing above is the case north up,
east left.

Both are display only. They are drawn on the X window, never into the
frame: saved FITS files, the image server, the legacy push and the
centroid see the same pixels as today.

## What gcam has today

- **Pixel scale.** `g->px` is the scale of one frame pixel in arcsec,
  binning included ([guider.h](../../src/gcam/guider.h), set by the
  `px` key of the `.ini` and the `px` command,
  [zwogcam.c:1676](../../src/gcam/zwogcam.c#L1676)). The frame is
  `baseD` pixels square and the image window `baseI` pixels square
  ([`setup_m_switch()`, zwogcam.c:3107](../../src/gcam/zwogcam.c#L3107)),
  so one screen pixel is `px * MulX` arcsec, `MulX = baseD/baseI`
  ([`qltool_reset()`, qltool.c:645](../../src/gcam/qltool.c#L645)).
  Nothing on the screen shows this number as a length.
- **North and east.** `redraw_compass()`
  ([zwogcam.c:903](../../src/gcam/zwogcam.c#L903)) computes `g->north`
  from the position angle, the parallactic angle and the parity, and
  draws two small circles in the control panel: green for N (long arm)
  and E (short arm), red for elevation and azimuth. Their radius is
  `XXh`, 18 pixels with the default font. `draw_compass()`
  ([zwogcam.c:878](../../src/gcam/zwogcam.c#L878)) mirrors the arms with
  Flip-X and Flip-Y. The angle is refreshed from the TCS by `run_tele`
  ([zwogcam.c:1017](../../src/gcam/zwogcam.c#L1017)). The circles
  have no letters and are away from the image.
- **Overlays on the image.** Cursors, guide box, the gm5 arc and the
  `loadfov` boxes are painted into the 32-bit pixel buffer in
  `create_image()` ([qltool.c:1263](../../src/gcam/qltool.c#L1263))
  **before** the flips, so they flip with the image. That path has no
  text.

## Design

### 1. Where it is drawn: X calls in `plot_frame()`

The new marks are drawn with Xlib on `qlt->iwin`, in `plot_frame()`
right after `XPutImage` ([qltool.c:340](../../src/gcam/qltool.c#L340)),
inside the `CBX_Lock` that is already held there.

- Flip-X and Flip-Y mirror text that is painted into the buffer. In
  the window the text is drawn after the flips and always reads
  normally.
- `XDrawString` with `qlt->gfs.gc` gives the font of the rest of the
  GUI. The buffer path has no font and needs a hand-made bitmap font.
- `plot_frame()` also runs on `Expose`, so the marks come back with the
  image and need no event code.
- The same pattern is in production: with `magpix` on, `do_lupe()`
  draws the center-pixel rectangle on the magnifier window after its
  `XPutImage` ([qltool.c:420](../../src/gcam/qltool.c#L420)).

The risk is flicker, because each frame paints the image and then the
marks. Phase 1 checks it on XQuartz and over a forwarded display at the
highest display rate. If it shows, the fallback is to put the image and
the marks into an off-screen `Pixmap` and copy that to the window with
one `XCopyArea`. That needs `XSetGraphicsExposures(...,False)`,
because without it every frame queues a `NoExpose` event. The fallback
changes the paint path of every frame, so it is not the first choice.

### 2. Data — `qltool.h`

`QlTool` stays a generic viewer. It gets the numbers in sky terms and
does not know where they come from:

```c
/* sky overlay: scale bar and N/E arrows */
int     sky_show;                /* Options menu, default 0 */
double  sky_scale;               /* arcsec per frame pixel, 0 = unknown */
double  sky_north,sky_east;      /* deg, clockwise from window up, */
                                 /* before the flips */
```

### 3. Scale bar — `qltool.c`

```c
static double pick_scale(double arcsec_per_pixel,int max_pixels);
```

The ladder of bar values is:

```
0.1  0.2  0.5  1  2  5  10  20  30 arcsec,  1  2  5  10 arcmin
```

`max_pixels` is a quarter of the window width. `pick_scale()` returns
the largest ladder value with a bar no longer than `max_pixels`. If no
value fits, it returns 0.

The bar is `value / (sky_scale * MulX)` screen pixels long, rounded to
the pixel, with a 5-pixel tick at each end. The label is `%g"` below
one arcminute and `%g'` from there. If `sky_scale` is 0 or less, no bar
is drawn: no scale is better than a wrong one.

The table uses the `.ini` files in `etc/ini/`. They hold the intended
values, and the live file of a host can differ.

| Guider | mode | `px` | arcsec / screen px | field | bar |
|---|---|---|---|---|---|
| PFS | 2 | 53 | 0.106 | 53" | 10" = 94 px |
| MIKE, SBS gcam01-03 | 3 | 54 | 0.162 | 82" | 20" = 123 px |
| Baade and Clay gcam11/12/41/42 | 4 | 50 | 0.200 | 100" | 20" = 100 px |
| MagE | 5 | 34 | 0.170 | 86" | 20" = 118 px |
| Swope gcam01 | 5 | 58 | 0.290 | 146" | 30" = 103 px |

### 4. N/E arrows — `qltool.c`

Two arms of equal length `3*PXh` from one pivot, each with an arrowhead
and its letter just beyond the tip. The pivot sits far enough from the
bottom right corner that the "L" and its letters stay inside the window
at every angle.

The arms use the angles and the flip rule of the green panel compass,
with no new angle arithmetic. The endpoint formula of `draw_compass()`
moves into one helper that both callers use, so the two compasses
cannot disagree:

```c
void qltool_compass_tip(QlTool*,int x,int y,double r,double angle,
                        int* x2,int* y2);
```

The radius is a `double`, so the short E arm of the panel compass
(`0.5*r`) rounds exactly as before.

The arm length depends on the font size `PXh`. The makefile builds do
not set `FONTSIZE`, so `PXh` is 14: the arms are 42 pixels long and the
pivot is 70 pixels from the right and bottom edges.

### 5. Wiring — `zwogcam.c`

- `redraw_compass()` copies `g->north` and its `east` to
  `qlt->sky_north`, `qlt->sky_east`. It already runs on every change of
  the position angle, the parity and the flips.
- `qlt->sky_scale = g->px` after `qltool_create()` and in the `px`
  command.
- While acquisition runs, the next frame shows a change. When it is
  idle, the change repaints the last frame with
  `qltool_redraw(qlt,False)`, as the flips and `xys` do.

### 6. Switching it on and off

One checkbox in the Options menu, `Scale+NE`, next to Flip-X and Flip-Y
([zwogcam.c:558](../../src/gcam/zwogcam.c#L558), `cb_options()`
[zwogcam.c:1066](../../src/gcam/zwogcam.c#L1066)). Off at start (decided
at review), kept for the session only, like the flips. No new command and no `.ini` key.

### 7. Color (confirm at review)

Green for all of it: the color of N/E in the panel compass, readable on
a dark frame and on the beige of mode `g`, and independent of the
lookup table.

### 8. Manual

`docs/ZWO/zwogcam.html`, section *GUI Elements*: one entry for the
scale bar and the N/E arrows with a new screenshot, and the Options
menu entry. The old `gcamzwo.png` stays.

## Out of scope

- **The web guider page.** The marks are X drawing and do not reach the
  browser. For the page to show them, gcam has to publish the on-screen
  north and east angles and the flips. The FITS header has `SCALE` and
  `GDPA` but not these, and the page must not derive them. That is an
  issue on gcam and an addition to the protocol, not this PR.
- The size of the field as text (Aladin's `1.14° x 1.061°`).
- Removing the green circle from the control panel. The red el/az
  circle has no equivalent on the image.
- A color parameter, an `.ini` key for the default.
- Checking that `g->north` is right for each port. The arrows show what
  the panel compass shows.

## Phases

One commit per phase on `feature/gcam-scale-compass`, review between
phases.

1. `gcam:` scale bar: the `QlTool` fields, `pick_scale()`, the drawing,
   `sky_scale` from `px`. Flicker is judged here, and the fallback of
   § 1 is decided before phase 2.
2. `gcam:` N/E arrows: `qltool_compass_tip()`, the arrows and letters,
   `redraw_compass()` feeding them.
3. `gcam:` the Options entry. `docs:` the manual and the screenshot, as
   a second commit.

## Verification

### Setup

- `zwo_emulator.py -p 52311 -s 1` (an ASI294MM Pro) and `tcsis_sim.py`
  from `src/py`. The emulator needs numpy.
- gcamzwo with `-t 9` and two `.ini` files from `etc/ini/baade_gcam/`,
  with `host 127.0.0.1`:
  - `gcam42.ini`: mode 4 (2000 x 2000, 500-pixel window), `px 50`,
    parity -1.
  - `mage.ini`: mode 5 (2520 x 2520, 504-pixel window), `px 34`,
    parity +1.
- macOS: the build of AGENTS.md, XQuartz. Window captures with `xwd`.
- Linux: Ubuntu 24.04 container (gcc 13), Xvfb, `xdotool` for the
  Options menu, `xwd` for captures. XQuartz has no XTEST, so the menu
  tests ran on Linux only.

### Results

- **Bar length.** Mode 4, `px 50`: `20"`, 100 pixels. `px 34`: `10"`,
  74 pixels. `px 200`: `1'`, 75 pixels. Mode 5, `px 34`: `20"`, 118
  pixels. These match the table in § 3.
- **Bar while idle.** After `stop` (the display loop had ended), `px 34`
  and `px 50` changed the bar.
- **Arrows.** With `apa` off, `pa 30` and `pa 120`, in the four flip
  states set through the Options menu, for both `.ini` files: 16 states.
  In all of them the arrows point the same way as the green panel
  compass (long arm N, short arm E), and the letters read normally.
- **Arrows while idle.** After `stop`, `pa 200` turned the arrows and
  the panel compass together.
- **Options → Scale+NE.** Run while the default was still on: the entry
  showed `*`, unchecking it hid the bar and the arrows, and checking it
  showed them again.
- **Off at start.** After the default changed to off, a fresh start on
  macOS drew neither the bar nor the arrows while frames arrived.
- **Flicker, X server only.** With `tf 0.02` and `dt 0` (about 6 frames
  per second from the emulator), 150 window captures in a row caught 90
  different frames. None of them showed a frame without the bar.
- **Frames.** Not compared byte for byte: the emulator adds new noise to
  every frame. The overlay is X drawing on the window after
  `XPutImage`. No change touches the frame buffer, `picture0`, `fits.c`
  or the image server.
- **Builds.** macOS (clang) and Linux (gcc 13): no new warnings.

### Still open

- Flicker as a person sees it, on the local screen and over a
  forwarded display.
- On the sky: a known separation against the bar, and the direction of
  a telescope offset against the arrows.
- The color (§ 7), at review.
