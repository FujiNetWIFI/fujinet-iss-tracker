# ISS Tracker for the Bally Astrocade + FujiNet

![The map](workfiles/iss-astrocade.png) ![The crew](workfiles/crew-astrocade.png)

A world map in colour with the International Space Station on it. It shows:

- a trail of the ISS's last 32 positions;
- its ground track for the next 100 minutes;
- latitude, longitude and the UTC time of the fix.

The position refreshes every minute; a failed fetch keeps the last fix and retries in 5 seconds. The ground track refetches every 15 minutes.

| Keypad | |
|---|---|
| 1 | Who is in space: name and spacecraft (any key returns to the map) |
| 2 | Refetch the ground track now |

It is a standalone Z80 program for zmac, built like the other Astrocade FujiNet clients (netcat, news, the card games): one 8K cartridge image over the FujiNet mailbox. JSON is parsed FujiNet-side, as in the other clients in this repository.

## Colour

The Astrocade has 2 bits per pixel and 8 colour registers:
- registers 0-3 colour pixels to the right of the HORCB column;
- registers 4-7 colour pixels to the left of it.

So any one line can show at most 8 colours. Here the colour assignments are:
- **Colour 0** is the sea, everywhere. It is also the background of the text lines and the border.
- **Colour 3** is the overlay: the satellite, the trail, the track, and the "ISS" legend. It pulses red, pink and magenta.
- **Colours 1 and 2** change down the screen. A line interrupt (`raster.inc`) reloads them, together with HORCB, at the top of every band.

The map uses 20 bands. In each band the left and right halves each get two land colours, with the split column chosen per band. That puts eight map colours on screen at once:

| Colour | Terrain |
|---|---|
| D2H | Sea |
| 07H | Ice |
| 05H | Rock |
| 5FH | Desert |
| 73H | Arid land |
| 7BH | Steppe |
| 83H | Grass |
| 8BH | Forest |

`tools/mkmap.py` fits all of this to NASA's Blue Marble, the image the CoCo 3 and Intellivision maps also came from:

1. **Classify.** Each of the 160×80 map pixels is classed land or water, using the CoCo 3 generator's rule.
2. **Cluster.** k-means splits the land into terrain classes.
3. **Colour.** Each class gets one Astrocade colour. The class's chroma is boosted first: the Astrocade palette is far more saturated than the imagery, and a plain nearest-colour match comes out grey.
4. **Fit the bands.** Dynamic programming picks the band edges, each band's split column, and which classes each half shows.

A class keeps its colour in every band, so uniform areas never stripe. Land and water can't mix: a water pixel may only take the sea colour, and the overlay colours (hues 1-10) are kept off the map.

### Timing

A band's five register writes (HORCB, then left 2,1 and right 2,1) must all land within that band's first scanline. The interrupt fires one scanline early and the ISR pads with `BPAD` NOPs.

MAME draws each scanline when the next one begins and runs whole instructions, so a write counts for a line if its instruction starts before that line ends. With the program idle, MAME gives clean edges for `BPAD` 4 to 13. `BPAD` is 5, so a busy main program's worst interrupt latency (23 cycles) still lands inside that window.

The idle loop HALTs, so while waiting, interrupts are taken with no latency at all. The interrupts stay on throughout. The family's "always DI" rule is bent the same way the M.U.L.E. client bends it:
- the ISR reads no cart hotspot;
- I = 4FH keeps refresh cycles in screen RAM.

### Checking the raster

`make check` runs the `DEMO=1` build headless and compares every map scanline of two frames with `workfiles/preview.png`, which is the frame the generator expects. Overlay colours are skipped.

During development the same comparison was run on 1086 consecutive frames of a live session: the position fetch, two ground-track calls, and the redraws. None differed from the preview.

**Real hardware has not been tested**, because no Astrocade FujiNet cart exists yet. It changes colours mid-scanline rather than line by line, so on real hardware a band edge may show a short tear where the writes land.

## Data

The other clients read `api.open-notify.org`. This client reads different feeds, because in November 2026 open-notify's answers are out of date:
- **Position:** open-notify's disagrees with the current Celestrak elements by thousands of kilometres.
- **Crew:** open-notify's `astros.json` still lists the 2024 crew.

| Feed | Source | JSON paths |
|---|---|---|
| Position | `https://api.wheretheiss.at/v1/satellites/25544`, the CoCo client's source | `/latitude`, `/longitude`, `/timestamp` |
| Ground track | `https://api.wheretheiss.at/v1/satellites/25544/positions?timestamps=…`, the Atari and ADAM clients' source | `/N/latitude`, `/N/longitude` |
| Crew | `https://corquaid.github.io/international-space-station-APIs/JSON/people-in-space.json`, a community-maintained list | `/number`, `/people/N/name`, `/people/N/spacecraft` |

The position and the track come from the same service, so the satellite sits on its own track.

The track is two calls of 10 timestamps (+5 to +100 minutes). wheretheiss.at takes at most 10 timestamps a call, and allows about one call a second, so each call waits 1.25 s first. Plain HTTP to wheretheiss.at answers 301, so the client uses TLS.

## Building

Needs zmac. `build.sh` looks for `$ZMAC`, then `zmac` on PATH, then `~/Workspace/zmac-1.3/zmac`.

```sh
make            # build/iss.bin: 8192 bytes, the "FUJI" claim at 1CFCH
make run        # MAME against fujinet-pc (FUJINET_TCP, default 127.0.0.1:9995)
```

`build.sh` runs two checks:
- `tools/checkrom.py` checks the image layout;
- `tools/checksize.py` prints the ROM budget per module.

The client uses about 5.3K of the 6912 bytes; 1539 of those are the map.

RAM is screen RAM past the 92 visible lines (4E60H-4FBFH). Its layout is in `iss.asm`, with assembly-time checks.

## Testing

```sh
make shot       # DEMO=1 build headless: map, crew screen, map again
make check      # make shot + the raster check above
make smoke      # live, headless: needs fujinet-pc on FUJINET_TCP
```

The `DEMO=1` build runs on `demo.inc`, a canned moment taken from the live feeds by `tools/mkdemo.py` (`make demo-data`). It includes a 32-minute trail, so it needs no FujiNet. The cart device is pointed at a dead port.

The MAME scripts in `emu/` keep their frame notifier in a global (`_G.SUB = emu.add_machine_frame_notifier(...)`), because this MAME has no `emu.register_frame`.

## Regenerating the map

```sh
make regen-map  # needs Python 3, Pillow, numpy
```

This downloads the Blue Marble image once into `tools/cache/`, which is gitignored. It rewrites:
- `map.inc`: the row-RLE bitmap, decoded row by row into RAM with the overlays ORed in;
- `bands.inc`: the band table;
- `workfiles/preview.png`.

Options:
- `--bands N`: the most bands allowed;
- `--land K`: the number of terrain classes;
- `--chroma`, `--lweight`: how class colours are picked.

## Files

| File | |
|---|---|
| `iss.asm` | Cart header, boot, RAM map, the minute loop, band tables, strings |
| `raster.inc` | The line interrupt (band ISR, frame ISR, overlay pulse), `WAITFR` |
| `mapdraw.inc` | `COMPOSE`: the map rows with trail, track and satellite; the trail ring |
| `position.inc` | Fetch, coordinate parse and mapping (x = (lon+180)·4/9, y = (90−lat)·4/9), the position line |
| `time.inc` | Epoch to UTC (decimal long division, as the INTV client does), number helpers |
| `track.inc`, `crew.inc` | The ground track and the crew screen |
| `json.inc`, `net.inc` | FujiNet-side JSON and the N: round trip |
| `fujilib.inc`, `fujinet.inc`, `HVGLIB.H`, `input.inc` | Shared with the other Astrocade clients |
| `gfx.inc`, `font.inc` | netcat's 4×6 magic-expander text, plus a degree sign at 7FH |
| `map.inc`, `bands.inc` | Generated by `tools/mkmap.py` |
| `demo.inc` | Generated by `tools/mkdemo.py` |

## Credits

- **World map:** derived from [Equirectangular projection SW.jpg](https://commons.wikimedia.org/wiki/File:Equirectangular_projection_SW.jpg) by Daniel R. Strebe (NASA Blue Marble imagery), [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/deed.en).
- **Position and ground track:** [Where the ISS at?](https://wheretheiss.at/).
- **Crew:** [International Space Station APIs](https://github.com/corquaid/international-space-station-APIs) by corquaid.
- **Satellite bitmap:** shared with the other FujiNet ISS tracker clients.
- **4×6 font and text renderer:** from the FujiNet netcat and card-game Astrocade ports.
