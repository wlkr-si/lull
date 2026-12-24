# Lull

A Blood workspace. Run `blood guide` for syntax and `blood guide std` for the library.

- `core` paints. `scenes.blood` lists the scenes. `world.blood` and `dress.blood` are the valley,
  `dunes.blood` the desert, `airlock.blood` the station, `palette.blood` the colours by sun height,
  `heavens.blood` the real sky and `stage.blood` the live engine that any scene runs on.
- `host` puts it on a screen and finds the place from the time zone. `linux.c` holds only what
  Blood can't call itself, and `gpu_linux.c` loads Wayland EGL and OpenGL ES 3.0 via `dlopen` for
  single-pass GPU compositing on Wayland desktops (falling back to the CPU SHM path automatically,
  or when `LULL_NO_GPU=1`).
- `mac.blood` and `mac.m` are the Mac app. It waits until nobody is using the Mac, then covers every
  screen using Metal single-pass GPU compositing (falling back to IOSurface CPU blitting when
  `LULL_NO_GPU=1`). `tools/icon`, `tools/bundle` and `tools/install` build it.
- `cli` is the command.

To make a scene, follow [CONTRIBUTING.md](CONTRIBUTING.md): it has a whole small one and the rules.
Judge it with `lull sheet`, not by reading the code.

This repository is public. Keep names, places, machine names and addresses out of it.

The look is painted indie-game parallax with special lighting. Never realism, never pixel art.

`airlock.blood` is the one exception, a homage to the Blood website in its own style. Keep it to
near-black, bone and one red, and draw everything solid with its dots: each takes its tone from its
own centre, on a grid that moves with the layer. Only labels, streaks, tethers and stars skip the
grid. It brings its own sky through `sky_row` and `sky_stars`, and has no light shafts.

`stage.blood` paints each layer once into a strip, then slides and stacks the strips. So a layer
function must give the same colour for the same point whenever it is asked: anything that moves
belongs in the scene's `dress`, or in `pour` for the valley's waterfalls. Both monitors must work out
the same scene from the clock alone, so take nothing from random numbers or saved state.

Movement has to stay smooth, so keep these as they are:

- Each strip holds 1x pixels and blends adjacent pixels on the fly in SIMD at quarter-pixel steps
  (or half-pixel on a dense screen). Whole pixels tick, however many frames there are.
- `tick` saves and restores pixels drawn by `dress` in an undo log, caches the slow backdrop in the
  overlap zone, and recomposites only 16x8 blocks whose visible layers, columns or light shafts
  actually changed. Slow layers stagger across four turns so no frame spikes.
- A host draws each frame early and shows it on the beat, never when it happens to be finished.
  `desktop.blood` takes the beat from the screen's own refresh.
- It has to run ahead of batch work, and nice doesn't do that between services. On a console the unit
  runs it in real time on six threads, and `LimitRTTIME` ends it if a thread never pauses. A desktop's
  own services can't do that, so give it `CPUWeight`.

Judge it by the gaps between frames as they are shown, on the real machine while it is busy, not by
the average. `lull bench` only gives the cost.

No comments in code and no test suites. After a change run `blood check` and `blood lint`, look at
`lull sheet` for every scene, and compare `lull bench` with the last release. After touching
where things are placed, check that `--side left` and `--side right` still join: a `lull shot` with
`--left 2680 --full 5240` must match the right end of one 5240 pixels wide.

## On a Mac

Agents must be able to carry on working under the picture, so keep these as they are:

- The cover isn't opaque to macOS. An opaque one makes covered windows count as hidden, and browsers
  slow them down.
- Only a person's input clears it. macOS counts an agent's clicks and keys as use, so `mac.m` asks
  which process made a mouse event, and asks the keyboards when a key was last really pressed.
- Screenshots leave it out. To see it, use `lull shot`.
- It needs no permission. After a change, install twice and look for prompts in the privacy log.

## Release

Build with `BLOOD_CPU=x86-64-v2` and `x86-64-v3`, raise the version in `cli/main.blood` and
`host/show.blood`, then publish both files as a GitHub release named `v<version>`.

On a Mac, run `LULL_SIGN_IDENTITY=- tools/bundle`, pack `Lull.app` with `tar -czf
Lull-macos-arm64.tar.gz -C build Lull.app` and add it to the release. Signing it with a certificate
would put its owner's name in the file. Then raise the version and checksum of `lull` in
[homebrew-tap](https://github.com/wlkr-si/homebrew-tap).

Never read screen memory back from a console's graphics card to check the picture. On an old
nouveau card it wedged the driver. Use `lull shot`.
