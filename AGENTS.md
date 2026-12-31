# Piper project memory

Read [README.md](README.md) when resuming work. Piper is an interactive
desktop simulator for practicing flying skills in a 65 hp Piper J-3 Cub.
The initial version is implemented. The aerodynamic coefficients and
ground handling are approximate and still need pilot feedback.

## Practice airfield

Piper uses one fictional grass airfield. Runway 36/18 measures 960 × 44 m.
The south threshold is the horizontal origin. Runway 36 extends north
along the positive x axis. The apron and hangars are east of the strip.
The FIELD arrow and distance refer to the runway midpoint at (480, 0) m.

Keep the README start positions consistent with `Aircraft::reset` in
`src/flight.cpp`. R starts on runway 36 facing north at (30, 0) m,
T faces west on the apron at (65, 94) m, and F starts on final at
(−780, 0) m. Each interactive start is paused.

## Build and verification

Develop in the Linux Docker workspace. The target is native macOS on
Marc's 2022 M2 MacBook Air. Use `sh run.sh` from Mac Terminal with CMake,
Cairo and SDL3 installed. Keep OS-specific builds separate because the
project folder is shared. Linux can run the full build with a display,
render PNG snapshots without a window, or build just the headless model
with `-DPIPER_HEADLESS_ONLY=ON`. See README for commands and input ranges.

The simulator was built and exercised on Linux, including a headless
takeoff, bank, approach, landing and stop in separate runs. The ST90
tester ran on Marc's Mac. The shared workspace also contains a native
Apple silicon build. Throttle polarity, control feel and frame rate
still need confirmation from interactive use on the Mac.

## Code and controls

- `src/flight.cpp` implements the shared 240 Hz six-degree-of-freedom
  flight model. Coordinates are north/east/down in SI units. Cockpit
  readouts use mph, feet, and feet per minute.
- `src/app.cpp` handles SDL3 input, sound, pause and scenario resets.
  Keep bindings consistent with `src/cockpit.cpp` help, hover hints and
  README. `src/scenery.cpp` draws the airfield and chase view.
- Use `sh tools/test-joystick.sh` for the physical Saitek ST90. Axis 0
  increases right, Axis 1 decreases forward. Resting values vary. K
  resamples the stick center. The upper controls drive Axis 2 smoothly
  over −32768 to 32767. Skip both upper button prompts. The default
  assumes positive is full power. Y reverses the throttle for the session.
- Button 0 operates both brakes. Buttons 1 and 2 are lower left and
  right for nose-down and nose-up trim. The tester and old reports still
  call these throttle controls. ↑/↓ also trim. ←/→ override automatic
  rudder until released. A toggles coordination.
- Space starts or pauses. H displays controls. R, T and F reset to
  runway, taxi apron and final approach. Engine start is simplified,
  with automatic priming and no choke binding.
