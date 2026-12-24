# Lull

Little painted worlds for screens nobody is using. They slide by in layers like an indie game, and
the light is real: the sun, the moon and its phase, the bright stars, autumn leaves and winter snow
all follow your clock and where you are.

![A day passing over the valley, from morning to moonlight](docs/valley.webp)

Written in [Blood](https://blood-lang.org). No network, no feeds, no accounts.

## On a Mac

    brew install wlkr-si/tap/lull
    lull start
    lull login on

Lull waits in the menu bar. After 10 minutes without anyone at the Mac it covers every screen, and
the first touch of the mouse or keyboard clears it. `lull show` brings it up now, and `login on`
opens it whenever you sign in. It asks for no permissions.

To remove it, run `lull login off` and `lull stop`, then `brew uninstall lull`.

Coding agents can carry on underneath. Browser pages, clicks, typing and screenshots work as if it
weren't there, and only a person clears it.

    lull settings                       everything you can change
    lull settings set scene valley
    lull settings set after 5           minutes before it appears
    lull settings set place 40.7,-74    your exact sky, instead of your time zone's
    lull settings set awake screen      keep a plugged-in screen on; it won't lock itself meanwhile

## On Linux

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
| `airlock` | Astronauts and escaping air on a station drawn in dots |
| `valley` | Cottages, windmills and floating islands over crystal caves |
| `dunes` | Striped tents, old ruins and sky lanterns in the desert |

Lull opens on `airlock`. To change it on a Mac, pick another in the menu bar or save it:

    lull settings set scene valley

On Linux, save it the same way or name it when you start:

    ./lull play desktop --scene valley

![The dunes at dusk: tents lit from inside, glowing ruins, lanterns rising](docs/dunes.jpg)

`airlock` is a thank-you to [Blood](https://blood-lang.org), in the style of the drawings on its
website. Every airlock is in one of the states its model checker would find, and when both doors are
open the air goes. The moon has tonight's real phase and turns red in a real eclipse.

![An airlock with both doors open: air streams past an astronaut on a red tether](docs/airlock.jpg)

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
    lull settings          list, get or set what is saved; --dry-run only says what would change
    lull start, lull stop  open or quit Lull on a Mac
    lull login on          open it when you sign in to a Mac; off undoes it
    lull bench             how long frames take on this machine

All of these take `--json` except `shot`, `sheet` and `bench`. Exit codes: 0 done, 1 failed, 2 mistyped,
3 not running, 4 couldn't write the file, 5 couldn't make the PNG.

**Place.** Lull takes it from your time zone, which is close enough for the light. For your exact
sky, save it with `lull settings set place`, or add `--lat` and `--lon`.

**Two monitors.** Two machines side by side can share one picture. Run `--side left` on one and
`--side right` on the other. They never talk to each other: both work it out from the clock.

**At boot.** `units/lull.service` runs it on a console, with your options in `/srv/lull/lull.env`
as `LULL_ARGS=--scene dunes`. It goes ahead of other work, so the picture stays smooth on a busy
machine. Any key brings the login prompt, and the picture returns once the
prompt has been unused for five minutes.

## What it needs

On a Mac: Apple silicon and macOS 15 or newer. It uses Metal while the picture is up (light on
the processor) and almost nothing while it waits.

On Linux:

- x86-64 with glibc 2.38 or newer. `lull-x86-64-v3` is faster on processors from about
  2013 on; `v2` runs on older ones too.
- For the desktop, the layer shell protocol, which GNOME doesn't have. It is tested on Hyprland.
  When Wayland EGL and OpenGL ES 3.0 are installed it composites on the graphics chip (~5% of one
  processor core on a 2019 desktop at 2560x1440), falling back automatically to the processor.
- For the console, `/dev/fb0` with 32-bit colour. On the processor it uses around 65% of one core
  on a 2009 server at 2560x1440 (about 85 MB of memory) at 30 frames a second.
- Set `LULL_NO_GPU=1` on either platform to force the processor path.

There is no Windows version yet. [Issues](https://github.com/wlkr-si/lull/issues) has what
is being worked on.

## Build it

With [Blood](https://blood-lang.org) and Clang installed:

    blood build lull.cli.main --opt 3 -o lull

On a Mac, `tools/install` builds the app, puts it in your Applications folder and starts it.

## Licence

[MIT](LICENSE)
