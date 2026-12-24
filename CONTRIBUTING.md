# Make a scene

A scene is a stack of layers, back to front. For each layer you write a function that answers one
question: what colour is this point? Lull paints the sky, sun, moon and stars behind it, slides the
layers past each other, and casts the light shafts.

You need [Blood](https://blood-lang.org) and Clang.

## A whole scene

Save this as `core/hills.blood`:

```blood
namespace lull

pub fn hills_span(layer: u64) -> Span {
    match layer {
        0 => Span { top: 640.0, end: 1120.0, pace: 0.2, shift: 0.0, wind: 0.0 },
        _ => Span { top: 840.0, end: 1440.0, pace: 1.0, shift: 0.0, wind: 0.0 },
    }
}

pub fn hills_ink(w: World, layer: u64, x: f32, y: f32) -> Ink {
    let far = layer == 0
    let top = if far { 820.0 - 160.0 * curve(x / 500.0, 601) } else { 1080.0 - 200.0 * curve(x / 700.0, 602) }
    let grass = blend(hex(0x8FD46A), hex(0x2C7A5C), smooth(0.0, 220.0, y - top)) * w.tone.wash
    Ink { c: blend(grass, w.tone.haze, if far { 0.5 } else { 0.05 }), a: cut(top - y, 2.0) }
}

pub fn hills_dress(w: World, roll: f32, mut frame: [u32], mut undo: Undo) {
    let i = (roll / 120.0).floor()
    while i * 120.0 < roll + w.w.to_f32() / w.unit {
        let id = i.to_i64()
        let x = (i + hash(id, 603)) * 120.0 + 30.0 * (w.time * 0.4 + hash(id, 604) * 6.0).sin()
        let y = 860.0 + 160.0 * hash(id, 605) + 18.0 * (w.time * 0.7 + hash(id, 606) * 6.0).cos()
        spot(w, x - roll, y, 2.4, 24.0, hex(0xE6FF7A), w.night, mut frame, mut undo)
        i += 1.0
    }
}

pub fn hills_collect(w: World, roll: f32, mut out: Vec<f32>) {
    let i = (roll / 120.0).floor()
    while i * 120.0 < roll + w.w.to_f32() / w.unit {
        let id = i.to_i64()
        let x = (i + hash(id, 603)) * 120.0 + 30.0 * (w.time * 0.4 + hash(id, 604) * 6.0).sin()
        let y = 860.0 + 160.0 * hash(id, 605) + 18.0 * (w.time * 0.7 + hash(id, 606) * 6.0).cos()
        push_spot(w, x - roll, y, 2.4, 24.0, hex(0xE6FF7A), w.night, mut out)
        i += 1.0
    }
}
```

Then open `core/scenes.blood`. Add `Hills` to `Scene` and to `SCENES`, and give it a line in each
`match`. If you miss one, `blood check` tells you which.

    Scene.Hills => About { name: "hills", what: "green hills and fireflies" },
    Scene.Hills => 2,
    Scene.Hills => hills_span(layer),
    Scene.Hills => hills_ink(w, layer, x, y),
    Scene.Hills => hills_dress(w, roll, mut frame, mut undo),
    Scene.Hills => hills_collect(w, roll, mut out),

Look at it:

    blood check
    blood build lull.cli.main --opt 3 -o lull
    ./lull sheet hills.png --scene hills

`dunes.blood` is a finished scene to borrow from.

## What you get

The picture is always 1440 units tall, whatever the screen. `x` runs along the world and never
ends; `y` is 0 at the top.

| | |
| --- | --- |
| `Span` | The rows a layer covers (`top` and `end`, multiples of 8), its speed (`pace`, 1 is walking pace), a sideways `shift`, and `wind` for layers that drift by themselves |
| `Ink` | A colour and how solid it is. `CLEAR` is nothing. `lay(under, over)` stacks two |
| `w.tone.wash` | Multiply your colours by this and they follow the time of day |
| `w.tone.haze` | Blend towards this to push things into the distance |
| `w.tone.key` | The colour of the light itself, for edges that catch it |
| `w.night`, `w.sun` | 0 to 1. Turn lamps on with `w.night` |
| `w.fall`, `w.snow` | 0 to 1, how deep into autumn or winter it is |
| `side` | -1 to 1, which side the light is on |
| `hash(id, seed)` | The same "random" number every time, 0 to 1 |
| `curve`, `tent`, `noise` | Smooth hills, sharp peaks, soft blotches |
| `cut(distance, 2.0)` | A clean edge: solid inside a shape, clear outside |
| `spot` | A glowing dot, for things that move every frame |
| `push_dash` | A streak with a square head, or a plain line with round ends. `draw_sprites` paints the same list without a graphics chip |

## Three rules

1. **A layer never moves by itself.** The same point must always give the same colour at the same
   time of day, because Lull paints it once and slides it. Anything that moves goes in `dress`.
2. **Nothing is random.** Use `hash`. Two monitors sharing a picture must agree without talking.
3. **No gaps.** Each layer must reach down past the lowest top edge of the one in front, or a strip of
   sky shows between them.

The look is painted indie-game parallax with special lighting: clean shapes, strong colour, things
that glow at night. Not realism, not pixel art.

## Before you send it

- `blood check` and `blood lint` are clean for `core`, `host` and `cli`.
- `lull sheet` looks good in all four pictures. Put it in the pull request.
- `lull bench --scene yours` stays near `valley`.
- No comments in the code.

Fixes and ideas are welcome too. Open an issue first if it's a big one.
