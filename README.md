# Piper

Fly a yellow Piper J-3 Cub around a fictional grass airfield. Start on the taxi
apron, line up on runway 36, or repeat a landing from final approach.
The cockpit includes airspeed, height above the field, vertical speed,
RPM, heading, and a slip indicator.

![Piper cockpit on final approach to runway 36](docs/approach.png)

## Fly on the Mac

Connect the Saitek ST90 and let the stick rest at center. A keyboard
alone also works. Open the project folder in **Mac Terminal**, outside
Docker. With Apple's Command Line Tools and [Homebrew](https://brew.sh/)
available, run these commands.

```sh
brew install cmake cairo sdl3
sh run.sh
```

The first command installs the build dependencies once. If the developer
tools are missing, run `xcode-select --install` first. For subsequent
flights just run `sh run.sh`. The launcher builds the native executable in
a folder specific to the OS and processor. XQuartz is unnecessary on macOS.

1. Piper opens **paused** on runway 36 facing north with the engine idling. The upper
   right corner shows whether Piper found the ST90. Press **H** for help.
2. With the stick released, press **K** to sample its center. Move the
   upper − and + controls and watch the throttle bar. If + lowers the
   throttle percentage, press **Y** to reverse it. Return to idle.
3. Press **Space** to fly. For a first takeoff in the simulator, increase
   power, keep the stick near center as speed builds, then ease it back.
   Watch the horizon and vertical speed. Use small trim adjustments to
   reduce the pressure needed on the stick.
4. Press **F** to practice the approach. This starts paused, lined up with
   the strip at about 171 ft and 52 mph. Press **Space** to resume.
   After landing, the display shows the touchdown descent rate and whether
   you landed on the strip. Hold the trigger or **B** to brake.

## Find your way around the airfield

Piper's single grass runway runs north–south and measures **960 × 44 m**
(about **3,150 × 144 ft**). Runway 36 points north and runway 18 points
south along the same strip. The apron and three hangars are east of
the runway, on your right when facing north.

| Start | Key | Initial position |
| --- | --- | --- |
| Runway 36 (default) | R | On the centerline, 30 m past the south end, facing north |
| Taxi apron | T | East of the strip, facing west toward the taxiway |
| Final approach | F | Aligned with runway 36, 780 m south of the threshold |

The **FIELD 36 / 18** arrow points to the runway midpoint. The distance
beside it is measured to that midpoint, so the default start reads 450 m
even though the Cub is already on the runway. Press **I** to toggle it.

**Model limits** — This is an early desktop simulator for experimentation.
Its handling and performance have not been validated against a real Cub.
Use it only for simulation. The field is level, winds are calm, and trees
and distant hills are visual scenery. It models ground contact, hangar
strikes, and hard landings, with a simplified stall and engine model.

## Controls

The right hand operates the joystick while the left can use the arrow
keys. Hover over cockpit instruments and indicators for hints.

| Aircraft control | Saitek ST90 | Keyboard |
| --- | --- | --- |
| Elevator, nose down / up | Stick forward / back | W / S |
| Ailerons, bank left / right | Stick left / right | J / L |
| Throttle, decrease / increase | Upper − / + | Z / X |
| Pitch trim, nose down / up | Lower left / right | ↑ / ↓ |
| Both wheel brakes | Trigger | B |
| Rudder and tailwheel, left / right | | ← / → |
| Toggle automatic rudder | | A |
| Start or stop engine | | E |
| Toggle carburetor heat | | C |

Hold a trim control to adjust it progressively. Release it to keep the
setting. Brakes build pressure while held and release together. The
engine starts with a single command. Priming is implicit. Carburetor heat
reduces power, and carburetor icing is outside this version's model.

Automatic rudder coordination starts enabled. Hold a rudder arrow to
override it, then release to restore coordination. In manual mode the
rudder eases back to neutral on release.

| Key | Action |
| --- | --- |
| Space | Pause or resume |
| H | Open or close the control reference. Flight pauses while it is open. |
| R / T / F | Reset to runway, taxi apron, or final approach |
| V | Cycle through cockpit, unobstructed view, and chase camera |
| [ / ] | Hold to look left or right in either forward view |
| I | Hide or show control indicators and the pointer to the field center |
| K / Y | Resample the stick center / reverse throttle direction |
| M / F11 | Toggle sound / full screen |
| Esc | Close help or quit |

Resets keep the selected camera, rudder mode, and throttle direction.
They set the throttle for the chosen exercise until the physical axis
moves. The first movement then applies the stick's absolute setting.
Throttle reversal lasts for the session. Losing focus or unplugging the
ST90 pauses the flight.

## Check the ST90 separately

Run `sh tools/test-joystick.sh` from Mac Terminal. After calibration,
hold each requested direction or button while pressing Return. Record
the trigger and two lower buttons even though the tester still labels
them as throttle buttons. Piper uses them for brakes and trim.

**Skip the two upper button prompts** with `s` then Return at each one.
The upper pair drives a single axis. Seeing both prompts marked unmapped
is expected. To enter live monitoring directly, skip all seven mappings.
Move through the full range, then press Return to save a new
`piper-joystick-*.txt` report. Use `r` then Return to restart or `q` then
Return to save partial results. If the stick is missing, check
**System Information → USB** and reconnect it.

The Mac reports three SDL axes, three buttons, and no hats. Axis 0
increases to the right, Axis 1 decreases forward, and Axis 2 is the
smooth throttle. All three reached −32768 and 32767. Only the stick
axes use centering and a dead zone. Buttons 0, 1, and 2 are the trigger,
lower left, and lower right respectively.

## Build and run on Linux

The interactive build requires CMake 3.18+, a C++20 compiler, SDL3
3.2+ development files, Cairo development files, and a display.
Use `sh run.sh` with a working desktop or forwarded display. Pass
`--apron`, `--final`, or `--chase` to choose the starting position or view.
The project targets a 2022 M2 MacBook Air for interactive use.

For a display-free build, only CMake and a C++20 compiler are required.

```sh
cmake -S . -B build/headless -DPIPER_HEADLESS_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/headless --parallel
printf '10 1 0 0 0 0 0\n15 1 .16 0 0 0 0\n' | build/headless/piper
```

The simulator reads one interval per line and prints CSV flight data
at the start and after every interval. Each row provides **seconds,
throttle, pitch, roll, rudder, trim, brake** separated by spaces.
Throttle and brake range from 0 to 1. Other inputs range from −1 to +1,
with positive values for nose up or right. A nonzero rudder input
overrides coordination. Exit status 2 indicates aircraft damage.

The full build also accepts `--headless` and can save a PNG of the last
frame without opening a window. To reproduce the image above, run

```sh
printf '22 .20 0 0 0 .43 0\n' | sh run.sh --final --snapshot approach.png
```

Both modes share the same [flight model](src/flight.cpp). The simulation
integrates forces and moments in six degrees of freedom at 240 Hz,
independently of rendering. SDL3 handles the window, controls, and
synthesized engine and wind sounds. Cairo draws the panel and scenery
over a terrain surface sampled from the camera's perspective.

## Authors

- Marc Schwarzschild — Project conception, design, and flight testing.
- Amelia (OpenAI Codex) — Software design, implementation, and documentation.
