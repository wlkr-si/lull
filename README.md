# Lull

A living picture for screens nobody is using. A painted valley slides by in layers, lit by the
real sun and moon: the light, the moon's phase, the brighter stars, autumn leaves and winter
snow all follow the date, the time and where you are.

![The valley in the morning, at dusk and under a full moon](docs/day-dusk-night.jpg)

Written in [Blood](https://blood-lang.org). No network, no feeds, no accounts.

## Start

    blood build lull.cli.main --opt 3 -o lull
    ./lull shot now.png --lat 40.7 --lon -74

That saves what the screen would show this minute. To fill a screen:

    ./lull play desktop --lat 40.7 --lon -74      over a Wayland desktop; never takes clicks or keys
    ./lull play console --lat 40.7 --lon -74      on the console of a Linux machine with no desktop

Two monitors side by side can share one picture. Run it on each with `--side left` and
`--side right`. The two never talk to each other: both work the scene out from the clock.

## Commands

    lull status            what it is doing now
    lull hide --for 60     get out of the way, then come back by itself
    lull show              come back now
    lull shot FILE         save the picture as a PNG, no screen needed
    lull bench             how long frames take on this machine

`status`, `hide` and `show` take `--json`. Exit codes: 0 done, 1 failed, 2 mistyped, 3 not running.

On the console any key brings the login prompt. The picture returns once the prompt has been
unused for five minutes. `units/lull.service` runs it at boot; put your options in
`/srv/lull/lull.env` as `LULL_ARGS=--lat 40.7 --lon -74`.

## What it needs

- Linux on x86-64. The desktop needs the layer shell protocol, which GNOME doesn't have. It is
  tested on Hyprland. The console needs `/dev/fb0` with 32-bit colour.
- Part of one processor core: about 15% on a 2019 desktop, 45% on a 2009 server, at 2560x1440.

## Not yet

One scene. No Mac or Windows version. Without `--lat` and `--lon` it uses Greenwich.

## Licence

[MIT](LICENSE)
