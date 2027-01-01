# Changelog

Changes in ProjectM-PC26 compared with libprojectM 4.1.8, where the fork started. For the reasons behind the fork, see
[readme.txt](readme.txt).

The fork has its own version numbers since 4.8.11. The number stays in the 4.x range, because the
programming interface is that of libprojectM 4 and the library file is named `projectM-4.dll`.

## After 4.8.11

Closes the gap to MilkDrop 3.37, and follows the changes of MilkDrop 3.40. The version number is still 4.8.11.

### Updated to the current projectM

Includes all changes of the original projectM's development version up to 2026-12-22 (`666e06826`, the future 4.2). The
fork's own changes were carried over to it. Pictures of more than 900 presets were compared before and after.

- New functions, all optional: drawing into a framebuffer of the application, drawing a texture into the picture, user
  sprites, touch waveforms, an own clock, a clean start of each preset, messages through a log callback, and loading
  textures and playlist items through the application. No function was removed.
- Shaders used by all presets are compiled once and shared.
- `bass`, `mid` and `treb` are calculated as in MilkDrop: after the waveform was lined up with the previous frame, and from
  all 576 samples instead of 480. Presets which add these values up over time looked very different. Both channels are
  mixed first, as in MilkDrop 2 Web. MilkDrop for Windows uses the left channel only: the new function
  `projectm_set_left_channel_levels()` selects this, to compare presets with it.
- The spectrum drawn by waveforms uses all 576 samples, as in MilkDrop.
- The blur textures and the composite shader read the finished image of the previous frame with the new motion vectors, as
  in MilkDrop. Before, both read the new image, and the motion vectors were too weak.
- Waveforms in images narrower than 1,440 pixels have as many points as in MilkDrop, up to a third of the width. Before,
  their number was divided by three.
- The decay value is cut down to a whole step of 1/255, as in MilkDrop. Before, pictures with a strong feedback became too
  bright.
- The points of the circular waveform have the same angles as in MilkDrop. The last one was a step short of the full circle.
- Custom waves have the same brightness as in MilkDrop. Before, many were too bright: waves of dots had almost twice as
  many dots, lines had an extra point after each segment, and colors were not cut down to whole steps of 1/255.
- Shaders with loops which end by setting a variable are compiled for Direct3D 11. Before, the compiler reported an infinite
  loop, and "Milksplat - Impossible Geometry" and "Milksplat - Knot Theory" stayed black. OpenGL was not affected.
- Lines exactly on a pixel center are drawn in this pixel, as in MilkDrop. Before, they were one pixel too low or too far to
  the right, and presets which store values in a row of pixels read an empty one: "Cleave - Mandala" was only circles.
- Thick lines have the same position as in MilkDrop. The simple waveform was one pixel too high, and thick custom waves and
  shape outlines were half a pixel too narrow.
- The colors of shapes, borders, motion vectors and the simple waveform are cut down to whole steps of 1/255, as in
  MilkDrop. Before, shapes with a low opacity became too strong over time.
- The outer border covers the top row of pixels. Before, the blur spread the wrong colors of this row.
- The darkened edges of the blur textures start exactly at the first row and column, as in MilkDrop.
- The `hue_shader` colors are cut down to whole steps of 1/255 and shifted by half a pixel, as in MilkDrop. Presets which
  multiply them strongly had shifted color fields.
- Shapes with the main image stretch its edge pixels outside of the image in presets which use blur, or which have no warp
  shader and turn `wrap` off, as in MilkDrop. Before, they always repeated the image.
- Warp shaders get exactly the same position in `uv` and `uv_orig` where nothing moves. Before, presets which use the
  direction of the motion got a random one there.
- Dividing by very small numbers gives the same result as in MilkDrop. Before, it was 0 for all divisors below 0.00001.
- Dividing by zero in equations gives an infinite value, and `=` stores 0 for it, as in MilkDrop: `a = 1.5 - 0.2 / 0` is 0.
  Before, only the division was 0, and the result was 1.5. The same applies to negative powers of 0.
- `log()`, `log10()`, `asin()` and `acos()` of a value outside of their range do the same: `a = 1 + log(0)` is 0, as in
  MilkDrop. Before, only the function was 0, and the result was 1.
- Too large results in equations stay at the largest possible number, as in MilkDrop. Before, they became infinite.
- `+`, `-`, `*`, `/`, `sqr()` and `sqrt()` in equations calculate with 24 bits and cut off the rest, as in MilkDrop 2.
  Before, they used 53 bits, as MilkDrop 3.37 does. Presets which add up many small steps, such as lines moving slowly
  across the picture, take another course.
- `%` and `%=` in equations ignore the signs of both numbers, as in MilkDrop: `-7 % 4` is 3. Before, it was -3.
- `if()` and `?:` in equations count values closer to zero than 0.00001 as false, as in MilkDrop. Before, only 0 was false.
- OpenGL turns the picture at a negative `zoom`, as Direct3D 11 and MilkDrop do. Before, the direction was wrong.
- Very large rotation angles give the same picture in OpenGL and Direct3D 11.
- The wobbling motion of the `warp` value is not upside down anymore. This changes most presets a little.
- The `ang` value in warp shaders is not upside down anymore. It was already correct in composite shaders and in per-pixel
  code.
- Motion vectors are not upside down anymore. Those of a still image are one pixel long, as in MilkDrop. They were longer,
  which made some presets too bright.
- Images with transparent parts keep their colors, as in MilkDrop. Before, the colors were multiplied by the transparency.
- The simple waveform keeps its shape if the window changes between landscape and portrait format (from projectM pull
  request 1106).
- The warp and composite meshes are only calculated again if the size changes, not for each frame (projectM pull request
  1104).
- The playlist library removes presets which can't be loaded from the playlist. It tries up to 500 others, and no longer
  skips the preset after a removed one (projectM pull request 1115).
- With a soft cut duration of 0, the timed preset changes go on. Before, there was only one (projectM pull request 1102).
- GLEW and SOIL2 are not used anymore. `glew32.dll` doesn't need to go with the library.
- A missing texture is always black. Its color was undefined before.
- The equation library stays at the state of projectM 4.1.8, which is newer than the one of the development version.

### Fixed: crashes and freezes

Damaged presets and invalid sound could stop the application:

- One invalid audio sample (NaN or infinity) stopped the reaction to the music for good.
- Setting an earlier frame time could stop the reaction of `bass_att`, `mid_att` and `treb_att` for good (projectM pull
  request 1103).
- Every loaded preset left two buffers and a vertex array on the graphics card.
- Shaders with a name of more than 255 characters, with a damaged `#define`, or with code nested very deeply crashed.
  Now such a shader is not used.
- Macros using themselves or each other, or multiplying in size, never ended.
- Shapes are limited to 1,024 instances, as in MilkDrop, and all loops in the equations of a preset together to
  10 million iterations per frame.
- `nan` and `inf` as a value in a preset file count as a missing value. As a random number of a `.milk2` file, they could
  crash the 64-bit version.
- If drawing a preset fails, the "preset switch failed" event is sent and the idle preset is shown. No exceptions leave
  the functions for loading, drawing and textures anymore, and missing text or samples are ignored.
- Unused textures were never removed if all of them had the same age.
- Constants in shaders which can't be calculated, such as `5/0`, one without a value or one using itself, crashed or never
  ended. Whole numbers are never divided by -1 anymore, which crashes the shader compiler of some graphics drivers.
- `%=` and changes to a matrix row, such as `m[0] += 1`, doubled the shader code for each level if they were nested in their
  own index. More than four levels are refused now.
- An array of structures with starting values, such as `S s[2] = {{1, 2}, {3, 4}}`, crashed in versions between 4.8.11-rc1
  and this one. It works now.
- Damaged images in the texture folders could crash, freeze or overwrite memory. The image reader is a current version now
  (stb_image 2.34 instead of 2.05). Images can have up to 16,384 pixels in each direction, and 67 million in all. The
  formats PVR and PKM, for phones, are gone.
- On Windows, a file with a name in another language, such as Hebrew, hid all textures after it. Such files, and folders
  with such a name, can be used now. File names can be in UTF-8 or in the code page of the system.
- `%` with a very large number and -1 crashed the 64-bit version. `memset()` and `memcpy()` count for the limit of the loops:
  32 elements are one iteration.
- Equations with very many semicolons or dots took seconds to load.
- Playlist library: a missing folder or name, "all items" from a position other than the first, a preset failing after the
  playlist was destroyed, and very many retries crashed. The "preset switched" event is only sent for presets which were
  loaded, and going back after removing items finds the last one.

### Changed and added for MilkDrop 3.40

- `get_fft()` returns the square root of the value, and `get_fft_hz()` ends at 22,050 Hz. The spectrum behind it is now
  a plain one, relative to the average loudness of the last seconds, instead of relative to the loudest frequency with
  more weight on the high ones. The numbers were measured in MilkDrop 3.40 with known sounds, and the bars of the
  equalizer presets have the same height as there.
- `get_fft_peak()` and `get_fft_peak_hz()` with the settings `FFTPeak` and `FFTPeakHold`, and `get_wave()`,
  `get_wave_left()` and `get_wave_right()` in shaders. Also the name `aspect_sd`.
- The variables `beat_pulse`, `beat_phase`, `beat_bpm`, `beat_conf`, `beat_count`, `bar_phase`, `onset`, `onset_kick`,
  `onset_snare`, `onset_hat`, `band1` to `band8` (also with `_att`), `voice` and `voice_att`, in equations and shaders.
  Their meaning follows the MilkDrop manual, but the detection is projectM's own, so the values are not identical.
  `voice` is only an estimate. If a preset assigns one of these names itself, its own value is kept.
- The `daw_` variables exist, but there is no connection to a music program: they are 0, with a 4/4 signature.
- Smooth lines and soft dots with a width in pixels: `fWaveThickness` and `wave_thickness` for the simple waveform,
  `thickness` for custom waves, also for each point.
- Not supported: drawing waves into another layer, 3D waves and shapes, HDR and the webcam.

### Added: presets with buffers

- `.milk3` files are read, from a file or from memory, also when the playlist library scans a folder.
- Buffers A to D: up to four more images, each with its own shader, drawn before the warp shader with 16 or 32 bits per
  color. The settings `format`, `mipmap` and `scale` are used. All shaders can read them, and a buffer can read its own
  last image. The fourth channel is `ret_a`.
- The `common` code for the buffers and for shaders with a `mainImage()` function.
- Buffers and composite shaders in the style of Shadertoy, with `mainImage()`, `iTime`, `iTimeDelta`, `iFrame`,
  `iResolution`, `iMouse`, `iDate`, `iChannelResolution`, and the MilkDrop values with `md_` in front.
- `sampler_webcam` is black and all `webcam_` values are 0, as in MilkDrop without a camera.
- When the size of the image changes, the buffers are cleared and the preset starts again.
- A locked `.milk3` file is refused with a message, so a program can go on to the next preset.

### Fixed: repeated lines in presets

If a line number of a code block appears twice in a preset, the line directly below the previous one is used, as in
MilkDrop. Before, it was always the first one in the file. A few presets have a stray empty line further up, for example
"BrainStain - re entry", and lost a part of their code.

### Fixed: random colors

The colors of `hue_shader` and `fShader` start at the same point each time a preset is loaded, as in MilkDrop. Before,
they started at a random point, so a preset could look different each time.

### Fixed: shaders

- `return;` in a function without a result.
- Array sizes calculated from constants, like `float x[(4 + 2 * R) / 2]`.
- `any()` with more than one boolean, and with numbers.
- More names that are reserved in GLSL but not in HLSL can be used for variables, such as `flat` and `smooth`.
- The message for a preset that can't be read was always "Unknown exception".

- Functions with a sampler as a parameter, like `float3 Smooth(sampler2D s, float2 p)`.
- `texsize_blur1`, `texsize_blur2` and `texsize_blur3`.
- A division by a constant zero, as in `ret /= float3(1.0, -1.0, 0.0)`, results in 0 as with Direct3D's compiler.

A collection of 66,580 presets was tested against `v4.8.11-rc1`. 177 of them had a shader that Microsoft's compiler
accepts, but projectM did not. All of them compile now:

- The variable of a `for` loop can be used after the loop. If it has the same name as an older variable, the name means the
  variable of the loop from there on, as in MilkDrop.
- Comparing the result of a comparison, as in `(a > b) > 0`, and vectors with different types or sizes. A whole number
  compared with a fraction is no longer rounded.
- Assigning a row of a matrix, as in `m[0] = uv;`.
- Filling an array of numbers from vectors, as in `float x[16] = {_qa, _qb, _qc, _qd};`.
- `%=`, `frexp()`, and `tex3D()` with a flat image. `fwidth()` of a vector returns a vector.
- Several names for the same random texture in one shader.
- Lists of samplers over several lines, and other code behind a sampler in the same line. A comment ending with the word
  "sampler" hid the next line.
- Lines continued with a backslash outside of macros.
- A macro with the value `main`, and sampler names directly followed by an operator.
- A variable can have the name of a function, such as `float2 sincos`. A function of the shader is used instead of the
  built-in one with the same name and parameters, and can also be named like a function of GLSL, such as `lessThan`.
- New: `radians()`, `degrees()`, `trunc()`, and `tex2D()` and `tex3D()` with derivatives as the 3rd and 4th parameter.
- `sampler a, b, c;` and samplers named by a `#define` are found.

More shader code calculates as with the compiler of MilkDrop 2. The results were measured with it (`d3dx9_31.dll`), and
follow the list at https://www.geisswerks.com/milkdrop2web/shader-compatibility.html:

- `float1` is not the same as `float`: in functions like `pow(color, x)` or `dot(color, x)` with a `float1 x`, only the first
  component of the other values counts. This changes the picture of 6 of the 9,655 Cream of the Crop presets, such as
  "cope - digital sea".
- Functions with vectors of different sizes use the components both have, such as `distance(float3, float2)`.
- `round()` always rounds halves up: `round(0.5)` is 1 and `round(2.5)` is 3.
- `modf()`, `frexp()` and `sincos()` can write to variables of another size. `modf()` with vectors did not compile in OpenGL.
- A division by "-0" has the opposite sign of a division by 0.
- OpenGL only: `*` with two matrices multiplies the single components, a number added to a matrix is added to all of them,
  and `atan2(0, 0)` is 0.
- Structures can be set from a function or variable: `Ray ray = GetRay(uv);`
- Arrays without a size, and with braces around each value: `static float2 ofs[] = {{0,0},{1,0}};`
- `v == 0 ? 1 : v` with a vector, and `(z <= 0).x`.
- Macros such as `(sin(x) + 1.) / 2.` lost their last character.
- Names with two underscores in a row, `get_fft()` and `get_wave()` with a vector, and a line with only a constructor.

### Added: clock and date of BeatDrop

- In shaders: `sysTime`, `sysTimeHour`, `sysTimeMinute`, `sysTimeSecond`, `sysTimeTotalSeconds`, `sysDate`, `sysDateYear`,
  `sysDateMonth`, `sysDateDay` and `sysDateWeekday` (1 is Monday, 7 is Sunday).
- In per-frame equations: `year`, `month`, `day`, `weekday`, `hour`, `minute`, `second`, `milliseconds` and `totalseconds`.
  If a preset sets one of these names itself, it keeps its own value.

### Added: double presets

- `.milk2` files are read, from a file or from memory. Both presets run and are drawn into one picture.
- All 30 blend patterns, with their direction, progress and random values.
- Sprites, with all blend modes, layers and `burn`.
- The playlist library also adds `.milk2` files when it scans a folder.

### Added: MilkDrop 3 features in presets

- The variables `q33` to `q64`, in equations and shaders.
- 16 custom waves and 16 custom shapes. A shape can have up to 500 sides.
- The triangle waveform, `nWaveMode=16`.
- `get_fft()` and `get_fft_hz()` in shaders, and the settings `FFTAttack` and `FFTDecay`.
- `mouse.x`, `mouse.y`, `mouse.z` and `mouse.w` in equations and shaders, also `mouse_pos` in shaders. The new function
  `projectm_set_mouse_state()` passes the mouse to the library.
- `.jfif` and `.gif` textures.

### Fixed: shaders that did not compile

- A local variable can have the name of a built-in one and use it in its own initial value:
  `float aspect = aspect.x / aspect.y;`
- Samplers without the `sampler_` prefix.
- `for` loops with an empty part, or with several expressions separated by commas.
- `sincos()` with vectors.
- `#if` with expressions, `#ifdef`, `#ifndef`, `#elif`, `#undef`, and spaces after the `#`.

### Changed

- Custom waves and shapes that a preset does not use are no longer created, so 16 of each do not slow down loading.

## 4.8.11 (2026-12-25)

The first version with its own number. `projectm_get_version_string()` returns `4.8.11`.

### Fixed: presets that did not load

67 of 9,795 test presets were refused because of their equations. All of them load now.

- Code lines are joined without a line break, so a name or number split over two lines is read as one.
- Comments starting with `//` or `\\` are removed before the lines are joined.
- A dot without digits is read as 0.
- A semicolon in front of an operator inside parentheses is ignored: `(a; * b)` is `(a * b)`.
- An equation block that still contains an error is left out. The rest of the preset runs, as in MilkDrop.

### Fixed: shaders that did not compile

158 test presets had a shader that MilkDrop accepts and projectM did not. All of them compile now.

- `sampler_state { ... }` blocks are removed completely.
- Random textures work when the warp and composite shaders use different names for the same slot, and a missing random
  texture is replaced by a placeholder.
- Operators after a constructor in parentheses, nested `? :` expressions and casts are read in the right order.
- Macros keep neighboring words apart, and macros containing whole statements work.
- Names that are reserved in GLSL but not in HLSL can be used for variables, such as `sample` and `noise1`.
- Arrays of vectors can be filled from a flat list of values.
- `saturate()` accepts a comparison result.
- Functions that do not return a value on every path are accepted.

### Fixed: shaders that compiled but drew a different picture

- `%` and `fmod()` return the sign of the first operand.
- `pow()` with an odd whole number as constant exponent keeps the sign of the base.
- `acos()` and `asin()` outside of -1 to 1 return the values Direct3D 9 gives.
- A cast is no longer skipped when its type differs from the type needed.
- Assigning a value to one component of a built-in variable keeps the other components, and helper functions see the new
  value.
- A comma list in parentheses returns its last value.
- A minus sign in front of a comparison is ignored, as Microsoft's Direct3D 9 compiler does.

### Added

- The version number is shown in the Windows properties of the DLL files.
- Unit tests for the equation and shader fixes.
- `readme.txt` and this changelog.

## Before 4.8.11 (2026-12-25)

These builds still reported version 4.1.8.

### Fixed

- **Shader arithmetic:** division by zero, `normalize(0)` and `pow(x, 0)` follow Direct3D 9. (`9fb3ea003`)
- **Textured shapes:** the main texture is filtered linearly and its alpha is ignored. (`9fb3ea003`)
- **Waveforms:** modes 2, 3 and 5 no longer lose opacity with the canvas size, mode 1 has 1.25 times the opacity, mode 3
  uses the absolute treble, volume modulation scales the opacity, and the last pixel of each line is drawn.
  (`9fb3ea003`)
- **Pixel alignment:** drawing is aligned to Direct3D 9 pixel centers, the first blur pass is centered, and the final
  composite has no texel offset. (`9fb3ea003`)
- **Colors:** hue shading is only as strong as `fShader`; border, motion vector and shape border colors wrap around.
  (`9fb3ea003`)
- **Blur:** the blur textures are made from the finished current frame instead of the previous one. Presets that feed the
  blur back into the image stayed black or lost their lines. (`b1bf2ab28`)
- **Final image:** without a composite shader, per-frame changes to `gamma`, `echo_zoom`, `echo_alpha`, `echo_orient`,
  `brighten`, `darken`, `solarize` and `invert` are used. (`95371687f`)
- **Basic waveform:** per-frame changes to `wave_mode`, `wave_usedots`, `wave_thick` and `wave_additive` are used.
  (`95371687f`)
- **3D noise:** the high quality noise volume is smoothed across whole slices. Most of it was raw noise before.
  (`06f0df6d0`)

### Added

- The shader functions `all`, `sinh`, `cosh` and `tanh`. (`9fb3ea003`)
- `build-windows.ps1`, which builds the 64-bit and 32-bit libraries. (`9fb3ea003`)

### Changed

- **Speed:** a thick shape outline is drawn in one call instead of four. In a preset with 2,048 shapes, the time per frame
  went from 70 to 34 ms with the same picture. (`10eedb66f`)
- **GitHub builds:** the Windows builds no longer include the Boost variants. (`ddba592e9`)

## Starting point

- libprojectM 4.1.8, unchanged, from <https://github.com/projectM-visualizer/projectm>.
