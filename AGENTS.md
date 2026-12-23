# Lull

A Blood workspace. Run `blood guide` for syntax and `blood guide std` for the library.

- `core` paints. `world.blood` holds each layer as a function of a point, `palette.blood` the
  colours by sun height, `heavens.blood` the real sky, `stage.blood` the live engine and
  `dress.blood` what moves every frame.
- `host` puts it on a screen. `linux.c` holds only what Blood can't call itself.
- `cli` is the command.

The look is painted indie-game parallax with special lighting. Never realism, never pixel art.

`stage.blood` paints each layer once into a strip, then slides and stacks the strips. So a layer
function must give the same colour for the same point whenever it is asked: anything that moves
belongs in `dress.blood`, or in `pour` for waterfalls. Both monitors must work out the same scene
from the clock alone, so take nothing from random numbers or saved state.

No comments in code and no test suites. After a change run `blood check` and `blood lint`, look at
`lull shot` for a morning, a dusk and a night, and compare `lull bench` with the last release. After touching
where things are placed, check that `--side left` and `--side right` still join: a `lull shot` with
`--left 2680 --full 5240` must match the right end of one 5240 pixels wide.

## Release

Build with `BLOOD_CPU=x86-64-v2` and `x86-64-v3`, raise the version in `cli/main.blood` and
`host/show.blood`, then publish both files as a GitHub release named `v<version>`.

Never read screen memory back from a console's graphics card to check the picture. On an old
nouveau card it wedged the driver. Use `lull shot`.
