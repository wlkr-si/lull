# Lull

Little painted worlds for screens nobody is using. They slide by in layers like an indie game, and
the light is real: the sun, the moon and its phase, the bright stars, autumn leaves and winter snow
all follow your clock and where you are.

![A day passing over the valley, from morning to moonlight](docs/valley.webp)

Written in [Blood](https://blood-lang.org). No network, no feeds, no accounts.

## Try it

On Linux:

    curl -fLo lull https://github.com/wlkr-si/lull/releases/latest/download/lull-x86-64-v2
    chmod +x lull
    ./lull shot now.png

That saves what your screen would show this minute. To fill the screen:

    ./lull play desktop      over a Wayland desktop; never takes clicks or keys
    ./lull play console      on the console of a machine with no desktop

Stop it with Ctrl+C, or `./lull hide --for 60` from another terminal to get it out of the way.

## Scenes

| | |
| --- | --- |
| `valley` | Cottages, windmills and floating islands over crystal caves |
| `dunes` | Striped tents, old ruins and sky lanterns in the desert |

    ./lull play desktop --scene dunes

![The dunes at dusk: tents lit from inside, glowing ruins, lanterns rising](docs/dunes.jpg)

## Make your own

A scene is one file: a function that says what colour each layer is at a point. Lull does the sky,
sun, moon, stars, light shafts and sliding. You can write one by hand or describe it to a coding
agent:

> Read CONTRIBUTING.md, then make a Lull scene of a night market on stilts over a lagoon.

[How to make a scene](CONTRIBUTING.md) has a complete small one to start from. Send it as a pull
request and it can ship with Lull.

## Commands

    lull scenes            list the scenes
    lull shot FILE         save the picture as a PNG, no screen needed
    lull sheet FILE        a scene in the morning, at noon, at dusk and at night
    lull status            what it is doing now
    lull hide --for 60     get out of the way, then come back by itself
    lull show              come back now
    lull bench             how long frames take on this machine

`scenes`, `status`, `hide` and `show` take `--json`. Exit codes: 0 done, 1 failed, 2 mistyped,
3 not running, 4 couldn't write the file, 5 couldn't make the PNG.

**Place.** Lull takes it from your time zone, which is close enough for the light. For your exact
sky add `--lat` and `--lon`.

**Two monitors.** Two machines side by side can share one picture. Run `--side left` on one and
`--side right` on the other. They never talk to each other: both work it out from the clock.

**At boot.** `units/lull.service` runs it on a console, with your options in `/srv/lull/lull.env`
as `LULL_ARGS=--scene dunes`. Any key brings the login prompt, and the picture returns once the
prompt has been unused for five minutes.

## What it needs

- Linux on x86-64 with glibc 2.38 or newer. `lull-x86-64-v3` is faster on processors from about
  2013 on; `v2` runs on older ones too.
- For the desktop, the layer shell protocol, which GNOME doesn't have. It is tested on Hyprland.
- For the console, `/dev/fb0` with 32-bit colour.
- Part of one processor core: about 20% on a 2019 desktop, 45% on a 2009 server, at 2560x1440.

There is no Mac or Windows version yet. [Issues](https://github.com/wlkr-si/lull/issues) has what
is being worked on.

## Build it

With [Blood](https://blood-lang.org) and Clang installed:

    blood build lull.cli.main --opt 3 -o lull

## Licence

[MIT](LICENSE)
