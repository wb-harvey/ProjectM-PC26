# ProjectM-PC26 compatibility matrix

State: 2026-12-26, ProjectM-PC26 4.8.11 with the shader fixes made that day.

| Sign | Meaning |
|---|---|
| ✔ | works |
| ◐ | partly, see the note |
| ✘ | not supported |
| ? | not established |

**How this was checked**
- **projectM** (stock 4.1.8) and **PC26**: small example presets were loaded and drawn with both libraries, on Windows with OpenGL.
- **MilkDrop 3.37, 3.40 and BeatDrop** (master, v1.5), shader syntax: the examples were compiled with Microsoft's Direct3D compiler and each program's own `include.fx`. The programs themselves were not run.
- Entries marked **°** were not run: they come from the program's manual, source code, public source or the strings in its program file.

## File types

| Preset file | MilkDrop 3.37 ° | MilkDrop 3.40 ° | BeatDrop ° | projectM 4.1.8 | PC26 |
|---|:-:|:-:|:-:|:-:|:-:|
| `.milk` | ✔ | ✔ | ✔ | ✔ | ✔ |
| `.milk2` (double preset) | ✔ | ✔ | ✘ | ✘ | ✔ |
| `.milk3` | ✘ | ✔ | ✘ | ✘ | ✔ limited |
| Locked 3.40 presets (`MD31=` / `MD32=`) | ✘ | ✔ | ✘ | ✘ | ✘ |

| Texture file ° | MilkDrop 3.37 | MilkDrop 3.40 | BeatDrop | projectM 4.1.8 | PC26 |
|---|:-:|:-:|:-:|:-:|:-:|
| jpg, png, bmp, tga, dds | ✔ | ✔ | ✔ | ✔ | ✔ |
| jfif | ✔ | ✔ | ✔ | ✘ | ✔ |
| gif | ✔ | ✔ | ✔ animated | ✘ | ◐ first picture |
| webp, video (mp4, webm, mkv, avi, mov) | ✘ | ✘ | ✔ | ✘ | ✘ |
| Webcam | ◐ menu "Start webcam" only | ✔ | ✔ | ✘ | ✘ black picture |

## Limits

| | MilkDrop 3.37 ° | MilkDrop 3.40 ° | BeatDrop ° | projectM 4.1.8 | PC26 |
|---|:-:|:-:|:-:|:-:|:-:|
| q variables passed to shaders | 64 | 64 | 64 | 32 | 64 |
| t variables | 8 | 16 | 8 | 8 | 8 |
| Custom waves / custom shapes | 16 / 16 | 16 / 16 | 16 / 16 | 4 / 4 | 16 / 16 |
| Sides of a shape | 500 | 500 | 100 | 100 | 500 |
| Built-in wave modes | 17 | ? | 17 | 16 | 17 |

## Clock and date

| Syntax | Where | MilkDrop 3.37 | MilkDrop 3.40 | BeatDrop | projectM 4.1.8 | PC26 |
|---|---|:-:|:-:|:-:|:-:|:-:|
| `time`, `frame`, `fps` | everywhere | ✔ | ✔ | ✔ | ✔ | ✔ |
| `sysTime`, `sysTimeHour`, `sysTimeMinute`, `sysTimeSecond`, `sysTimeTotalSeconds` | shader | ✘ | ✘ | ✔ | ✘ | ✔ new |
| `sysDate`, `sysDateYear`, `sysDateMonth`, `sysDateDay`, `sysDateWeekday` | shader | ✘ | ✘ | ✔ | ✘ | ✔ new |
| `year`, `month`, `day`, `weekday`, `hour`, `minute`, `second`, `milliseconds`, `totalseconds` | per-frame equations | ✘ ° | ✘ ° | ✔ ° | ✘ reads 0 | ✔ new, unless the preset sets the name itself |
| `iDate` (Shadertoy) | `mainImage` shader | ✘ ° | ✔ ° | ✘ ° | ✘ | ✔ |

In stock projectM, a clock name in a shader is an error, and a simple standard shader is used instead. In equations it is just a new variable with the value 0.

Many presets use `day` as a variable of their own (419 of 116,580 test presets). PC26 leaves such a variable alone.

**The same clock, written for each program** (brightness follows the hour):

```hlsl
// BeatDrop and PC26
shader_body
{
    ret = sysTimeHour / 24.0;       // sysTime = hour, minute, second, seconds since midnight
}                                   // sysDate = year, month, day, weekday 1-7
```

```glsl
// MilkDrop 3.40 and PC26
void mainImage(out vec4 fragColor, in vec2 fragCoord)
{
    float hour = floor(iDate.w / 3600.0);   // iDate = year, month, day, seconds since midnight
    fragColor = vec4(vec3(hour / 24.0), 1.0);
}
```

MilkDrop 3.37 and projectM 4.1.8 have no clock for presets.

## Sound

| Syntax | MilkDrop 3.37 | MilkDrop 3.40 | BeatDrop | projectM 4.1.8 | PC26 |
|---|:-:|:-:|:-:|:-:|:-:|
| `bass`, `mid`, `treb`, `*_att` | ✔ | ✔ | ✔ | ✔ | ✔ |
| `get_fft(0..1)`, `get_fft_hz(440)` | ✔ ° | ✔ | ✔ | ✘ | ✔ |
| `get_fft_peak()`, `get_fft_peak_hz()` | ✘ | ✔ | ✔ | ✘ | ✔ |
| `get_wave()`, `get_wave_left()`, `get_wave_right()` | ✘ | ✔ | ✔ | ✘ | ✔ |
| `beat_pulse` and other `beat_*`, `bar_phase` | ✘ | ✔ ° | ✘ | ✘ | ✔ own beat detection |
| `onset_kick` and other `onset*`, `band1`-`band8`, `voice` | ✘ | ✔ ° | ✘ | ✘ | ✔ |
| `daw_bpm` and other `daw_*` | ✘ | ✔ ° | ✘ | ✘ | ◐ always 0 |

```hlsl
ret = get_fft(uv.x);          // spectrum: works in 3.37, 3.40, BeatDrop and PC26
ret = beat_pulse * band1;     // works in 3.40 and PC26 only
```

## Mouse, picture and buffers

| Syntax | MilkDrop 3.37 | MilkDrop 3.40 | BeatDrop | projectM 4.1.8 | PC26 |
|---|:-:|:-:|:-:|:-:|:-:|
| `mouse.x`, `mouse.y` in shaders | ✔ | ✔ | ✔ | ✘ | ✔ if the player sends the mouse |
| `mouse_z` | ✔ | ✔ | ✘ | ✘ | ✔ if the player sends the mouse |
| `mouse_clicked` | ✘ | ✘ | ✔ | ✘ | ✘ |
| `mousex`, `mousey`, `mousedown` in equations | ✘ ° | ✘ ° | ✔ ° | ✘ | ✘ |
| `aspect_sd` | ✘ | ✔ | ◐ other value than 3.40 | ✘ | ✔ as 3.40 |
| `mainImage`, `iTime`, `iResolution`, `iMouse` | ✘ ° | ✔ ° | ✘ ° | ✘ | ✔ |
| Buffers A-D and common code | ✘ ° | ✔ ° | ✘ ° | ✘ | ✔ |
| Pictures inside of a preset (sprites) | ◐ in `.milk2` ° | ✔ up to 3 ° | ◐ outside of presets ° | ✘ | ◐ |
| "Draw into" layers, 3D waves and shapes, HDR | ✘ ° | ✔ ° | ✘ ° | ✘ | ✘ |

## Shader language

| Syntax | MilkDrop 3.37 | MilkDrop 3.40 | BeatDrop | projectM 4.1.8 | PC26 |
|---|:-:|:-:|:-:|:-:|:-:|
| `tex2D`, `tex2Dlod`, `tex2Dbias`, `tex3D`, `GetBlur1`-`3`, `sampler_rand00` | ✔ | ✔ | ✔ | ✔ | ✔ |
| `for`, `while`, `break`, `[loop]`, `static` | ✔ | ✔ | ✔ | ✔ | ✔ |
| `tex2D(s, uv, ddx(uv), ddy(uv))` | ✔ | ✔ | ✔ | ✘ | ✔ new |
| `trunc`, `radians`, `degrees` | ✔ | ✔ | ✔ | ✘ | ✔ new |
| `float2 sincos = ...` (variable named like a function) | ✔ | ✔ | ✔ | ✘ | ✔ new |
| `Ray r = GetRay(uv);` (structure from a function) | ✔ | ✔ | ✔ | ✘ | ✔ new |
| `tex1D`, `sampler1D` | ✔ | ✔ | ✔ | ✘ | **✘** |
| `texture2D()` instead of `tex2D()` | ✘ | ✘ | ✔ | ✘ | ✘ |
| `a & b`, `a \| b` on whole numbers | ✘ | ✘ | ✘ | ✔ | ✔ |
| `vec2`, `mod()` inside of `shader_body` | ✘ | ✘ | ✘ | ✘ | ✘ |
| `vec2`, `mod()` inside of `mainImage` | ✘ ° | ✔ ° | ✘ ° | ✘ | ✔ |

"new" = added with the fixes of 2026-12-26.

## Equations

Tested in projectM 4.1.8 and PC26 only.

| Syntax | projectM 4.1.8 | PC26 |
|---|:-:|:-:|
| `if()`, `above()`, `below()`, `? :`, `&&`, `+=`, `$x10` | ✔ | ✔ |
| `while()`, `loop()` | ✔ | ✔ |
| `megabuf()`, `gmegabuf()`, `reg00`, `memcpy()`, `memset()`, `freembuf()` | ✔ | ✔ |
| `mouse.x` | ✘ | ✔ |
| `stack_push()`, `stack_pop()` (in 3.40 °) | ✘ | ✘ |
| `mod()`, `randint()` (Butterchurn; write `%` and `rand()`) | ✘ | ✘ |
| `function f(x) (...)` | ✘ | ✘ |

After an unknown function, projectM 4.1.8 refuses the whole preset. PC26 skips only that block of equations and draws the rest.

## Known gaps of PC26

1. `tex1D` / `sampler1D`, which all three MilkDrop versions accept (used by 4 of 116,580 test presets).
2. BeatDrop's `mouse_clicked` (2 Megapack presets) and its mouse names in equations.
3. From 3.40: locked presets, "draw into" layers, 3D waves and shapes, HDR, webcam, `daw_*` values, and the `stack_*` and `mem_*` functions.
