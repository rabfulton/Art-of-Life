# Interactive performance and defined translucent bodies

These before/after results describe the inspection/rendering optimization.
Current active-tissue workloads and a separate presentation-pacing observation
are recorded in [ACTIVE_TISSUE.md](ACTIVE_TISSUE.md#native-validation-results).

## Measured bottleneck

The low-frame-rate failure was reproduced on the user's **NVIDIA RTX 3060 Ti,
driver 615.71.09**, in the real desktop window. A 131,072-particle scene with the
pointer over the simulation averaged 146.39 ms/frame: approximately 6.8 FPS.
Body inspection occupied 139.70 ms/frame on the render thread. The GPU was mostly
waiting for the CPU to deliver another frame. A single busy CPU thread also
looks modest in a system-wide CPU utilization percentage.

The original 8,192-particle scene at 1440 by 900 was already near the display's
120 Hz refresh rate. The crowded scene exposed the inspection bottleneck much
more severely. These are measured test cases, not a claim that every workload
will run at the same speed.

## Changes

- Body classification runs on a background CPU worker. The render thread only
  publishes completed snapshots. Reset, preset changes, wounds, and shutdown
  cancel obsolete work; old generations are not displayed.
- Hover picking searches nearby spatial bins instead of scanning every particle
  for every frame. The snapshot's index is retained and reused.
- Inspection reuses its GPU transfer allocation rather than creating and freeing
  a staging buffer for every snapshot.
- Bitmap text now uses a built-in font atlas and one textured quad per glyph.
  Previously every lit bitmap pixel generated a rectangle. No external font asset
  or dependency is required.
- The UI normally builds once per frame. Its cached button layout is reused for
  event handling; resizing refreshes it before processing input.
- New single-configuration builds default to Release. The validated development
  executable uses RelWithDebInfo, retaining symbols with optimization enabled.
- The microscope compositor samples the material texture once and uses screen
  derivatives for contour reconstruction. It no longer samples four extra
  neighbours to construct a blurred density-gradient edge.

## Before/after desktop measurements

Both cases used a 1440 by 900 window, Protocells, seed 42, a stationary cursor over
the canvas, 240 frames, and the native NVIDIA driver. The before executable was
the previous unoptimized Debug build; the after executable includes the above
changes and an optimized RelWithDebInfo build. The improvement is for that entire
bundle, not an isolated measurement of one optimization.

| 131,072 particles with inspection | Before | After |
| --- | ---: | ---: |
| Mean frame time | 146.39 ms | 8.46 ms |
| Approximate frame rate | 6.8 FPS | 118 FPS |
| 95th percentile frame time | 357.82 ms | 15.96 ms |
| Render-thread inspection time | 139.70 ms | 0.064 ms |
| UI geometry construction | 3.75 ms | 0.020 ms |
| Mean UI vertices per frame | 56,970 | 4,118 |

At 8,192 particles, measured UI construction decreased from about 2.79 ms to
0.013 ms. Presentation remains around 120 Hz; the recovered frame time is mostly
spent waiting for presentation, rather than deliberately saturating the GPU.

These timings measure the desktop loop. In particular, `gpu_cpu_ms` measures CPU
time spent preparing/submitting a frame, **not GPU execution time**.
`swap_wait_ms` includes frame-in-flight/presentation waiting. Physics remains on
the GPU with fixed 120 Hz simulation ticks; background inspection does not change
the simulation rules.

## Reproduce and diagnose

Use an optimized build and native hardware:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --parallel
./build/bin/artlife --particles 131072 --profile --frames 240
./build/bin/artlife --particles 131072 --profile --frames 240 --no-inspection
```

Put the pointer over the canvas for the inspection case. `--frames N` exits after
N presented-loop frames. `--profile` reports mean/p95 frame duration, UI work,
render-thread inspection work, command preparation, submission, swapchain wait,
ticks per frame, and UI vertex count. Worker classification is intentionally not
included in the render-thread inspection figure. It can still occupy a CPU core,
but no longer holds up presentation.

Particle count, density, preset, window size, simulation speed, vsync, and hover
state all matter. Long-term simulation/worker behavior and GPU kernel bottlenecks
at larger populations should be profiled separately. The 262,144-particle cap
continues to be an allocation limit rather than a frame-rate guarantee.

## Rendering and controls

Black is now the default microscope background. Press **T** or use the sidebar
button to switch between a black background and the light stained slide:

```sh
./build/bin/artlife --theme dark
./build/bin/artlife --theme light
```

The material kernel remains smooth for density reconstruction, but a definite
isocontour now defines the visible body. Screen derivatives keep its antialiased
transition approximately one pixel wide as the camera zooms. A narrow bright
outline and faint interior fill are used on black; a thin stained outline and
subtle absorption are used on the light slide. The unbounded Gaussian tail is no
longer rendered as a halo. These are display changes, not physical membrane or
permeability changes in the model.

The GPU appearance checks measured a one-pixel rise to the contour in both themes.
For the controlled seed/scanline, interior contrast was 28 versus a rim contrast
of 182 on black, and 26 versus 108 on the light slide. Empty dark-background
pixels are exactly black. This verifies a defined edge with a translucent interior
rather than relying only on a subjective screenshot comparison.

## Validation

- All 27 automated checks pass on the native NVIDIA GPU.
- CPU memory/undefined-behavior checks pass for the model and inspection changes,
  with leak detection disabled for the command environment's tracing restriction.
- A real desktop-window run exercised hover, T theme switching, reset/preset
  changes during inspection, resizing to 2400 by 1300, and automatic exit.
  It averaged 8.38 ms/frame over 840 frames, with 9.42 ms at the 95th percentile.
- Picking is compared against an independent full scan over varied positions and
  radii, including periodic seams and queries covering the entire spatial grid.
