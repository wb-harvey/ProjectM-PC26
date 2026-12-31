ProjectM-PC26
=============

Version 4.8.11

ProjectM-PC26 is a changed version (a fork) of libprojectM 4.1.8, the
open-source library that draws MilkDrop music visualizations with OpenGL. It
includes the changes of the original projectM up to December 22, 2026.

ProjectM-PC26 plays unlocked MilkDrop 3.37 and 3.40 presets (.milk, .milk2,
.milk3), without webcam or 3D waves and shapes.

It also reads and draws most .milk files made with BeatDrop, including its
clock and date. Butterchurn presets that were converted to .milk files can be
opened too, but most of them are drawn only in part, see "KNOWN LIMITS".

  This fork:         https://github.com/wb-harvey/ProjectM-PC26
  Original projectM: https://github.com/projectM-visualizer/projectm

This file explains why the fork exists and how it differs. The single changes
are listed in changelog.md. README.md holds the original projectM
documentation.


WHY THIS FORK EXISTS
--------------------

MilkDrop presets (.milk files) were written for MilkDrop, which runs on
Direct3D 9. projectM has to translate them to OpenGL. For many presets the
translation in version 4.1.8 is not exact: the preset stays black, loses its
glow or lines, shows other colors, or does not load at all.

The aim of ProjectM-PC26 is that existing presets look like they do in
MilkDrop, without changing the preset files. Where projectM and MilkDrop
disagree, MilkDrop's behavior is taken as the correct one, including its
oddities, because preset authors designed their work around them.

The two projects also have a different focus. projectM is dedicated to being
cross-platform: it runs on Windows, macOS, Linux, Android and the web.
ProjectM-PC26 concentrates on reliable performance on Windows computers.
MilkDrop is a Windows program, and many of its behaviors come from Windows and
Direct3D 9. They were not designed with porting to Mac and Linux in mind.
Concentrating on Windows makes it possible to follow them closely and to test
the results against MilkDrop itself on the same computer.


WHAT IS DIFFERENT
-----------------

                         projectM 4.1.8           ProjectM-PC26
  ---------------------  -----------------------  ----------------------------
  Preset equations       An error in one block    The faulty block is left
                         refuses the preset       out, the preset still runs
  Shader arithmetic      OpenGL rules             Direct3D 9 rules, e.g. for
                                                  division by zero, pow, fmod
  Shader language        Some valid MilkDrop      Accepts them, see "HOW IT
                         shaders fail             WAS CHECKED"
  Blur textures          Made from the previous   Made from the finished
                         frame                    current frame
  Final image settings   Per-frame changes        Per-frame changes are used
  without a composite    ignored (gamma, echo,
  shader                 brighten, invert ...)
  Basic waveform         Per-frame changes to     Per-frame changes are used
                         mode, dots, thickness
                         and additive ignored
  High quality 3D noise  Mostly unsmoothed        Smoothed as in MilkDrop
  Thick shape outlines   Four draw calls each     One draw call each, faster
                                                  in presets with many shapes
  Double presets         Not supported            Read and drawn, with all 30
  (.milk2 files)                                  blend patterns and sprites
  Presets with buffers   Not supported            Read and drawn, see
  (.milk3 files)                                  "MILKDROP 3"
  MilkDrop 3 extras in   Not supported            Supported, see "MILKDROP 3"
  .milk files


MILKDROP 3
----------

A .milk2 file holds two presets that are drawn into one picture. The file sets
the blend pattern (circle, star, plasma and so on), how much of each preset is
visible, and sometimes a sprite, which is a picture with its own movement.

A .milk3 file can draw up to four more images, the buffers A to D, before the
normal shaders. Each buffer remembers its last image, which makes fluids and
particles possible. Its shaders can also be written in the style of Shadertoy,
with a mainImage() function.

These additions work in .milk files and in both halves of a .milk2 file:

- The variables q33 to q64.
- 16 custom waves and 16 custom shapes instead of 4, with up to 500 sides.
- The triangle waveform (wave mode 16).
- The spectrum in shaders: get_fft() and get_fft_hz(), with the preset
  settings FFTAttack and FFTDecay.
- The mouse in shaders and equations: mouse.x, mouse.y, mouse.z (button is
  down) and mouse.w (button was released). The program has to report the mouse
  with projectm_set_mouse_state(). Otherwise it counts as outside.
- .jfif and .gif textures. Only the first picture of a .gif is used.


WHAT IS THE SAME
----------------

- The programming interface. The public headers are those of the original
  projectM, with some functions added, such as projectm_set_mouse_state for the
  mouse and projectm_set_left_channel_levels for comparisons with MilkDrop,
  which takes bass, mid and treb from the left channel only. All functions of
  4.1.8 are still there, and the library is still named projectM-4.dll, so a
  program that uses 4.1.8 can use this library in its place. Only the version number the library
  reports is different: 4.8.11. It is the fork's own number, not a version of
  the original projectM.
- The preset format. Presets do not need to be converted.
- The macOS, Linux, Android and web code of projectM is still included, but the
  fork is built and tested on Windows only. For other systems, the original
  projectM is the better choice.


HOW IT WAS CHECKED
------------------

Three things were used to judge the fork: MilkDrop 3.37 and 3.40 themselves,
MilkDrop's own equation compiler, and Microsoft's Direct3D 9 shader compiler.
compatibility.md lists which file types and syntax work in which program.

Tests against MilkDrop 3.40

- Loading: all 464 unlocked .milk and .milk2 presets that come with it draw,
  and so do its 9 unlocked .milk3 presets.
- Shaders: the 1,197 shaders of the 464 presets were run both here and with
  Microsoft's compiler, using MilkDrop 3.40's own definition file. 10 gave a
  different picture at first. The faults behind them led to fixes, listed in
  changelog.md.
- Pictures: 16 presets, and later the .milk3 presets, were drawn by both
  programs with the same music and compared side by side. They look alike,
  except for 3D waves, see "KNOWN LIMITS".
- Sound: the spectrum was measured in MilkDrop 3.40 with test tones and
  follows those measurements. The tempo, hit and voice values follow its
  manual, but are calculated in this library's own way.

Community presets: more than 160,000 files

In December 2026, 160,508 preset files collected from the community were
loaded and drawn one after the other, with music. This includes the MilkDrop
Megapack compiled by Incubo_ (93,928 files). Many files are variations of each
other. The presets are not part of this repository.

- Stability: no crash, no endless loop and no OpenGL error.
- Unusable files: 3 were not presets (one empty, two ZIP archives), and the 11
  locked .milk3 presets of MilkDrop 3.40 are refused.
- Shader errors: 870 presets had one. Microsoft's compiler was used as the
  referee. It accepts 487 of them, so the fault was here. All 487 are fixed
  and were drawn again without errors.
- The other 383 are refused by Microsoft's compiler, too. Nearly all are
  mistakes by the authors, such as GLSL names in a MilkDrop shader. They draw
  with a simple standard shader instead.
- Speed: about 200 presets of the Megapack need more than 3 seconds to load,
  the slowest about 35 seconds, because of very large shaders.
- Dark presets: about 2,900 stay nearly black for the first 180 frames. Many
  are dark by design or need the picture of an earlier preset. They were not
  all examined, so some may still have a fault.

The whole collection was run once, while the fixes were being made. After each
round of fixes, the affected presets were drawn again, and the translated
shaders of more than 22,000 others were compared with the version before, to
make sure that they had not changed by accident.

Detailed comparison: 9,795 presets

- Equations: MilkDrop's compiler and the one used here agree on all 71,901
  equation blocks. Both reject the same 6, which are typing mistakes in the
  presets.
- Shaders: with the same input, 15,866 of 15,895 shaders gave the same picture
  as the Direct3D version. 2 presets have a shader that does not compile.
  Microsoft's compiler rejects those two as well.

Loading without an error does not prove that every preset looks exactly right
on screen. Only a small part of the presets was compared with MilkDrop by
picture.


KNOWN LIMITS
------------

- .milk3 files: 9 of the 20 that come with MilkDrop 3.40 are not locked. All
  9 draw without errors. Their pictures were compared side by side with
  MilkDrop 3.40, with the same music, and look alike, except that 3D waves
  stay flat (the turning "3" in "MilkDrop 340"). The other 11 are locked
  and are refused.
- BeatDrop: all 326 presets marked as BeatDrop presets in the test collection
  draw without shader errors. They were not compared with BeatDrop itself.
  Videos, animated .gif textures and mouse_clicked are not supported.
- Butterchurn: its own files are JSON and can't be read. All of the 1,738
  presets tested as .milk conversions open, but only 267 use nothing unknown.
  The others contain shaders written in GLSL, which are ignored, or functions
  that MilkDrop does not have, such as mod() and randint(). Equations with
  such a function are left out.
- There is no webcam. The webcam presets show the figure they draw when the
  camera is off. Waves and shapes are flat, also in presets that use the 3D
  settings of MilkDrop 3.40.
- Some presets that come with MilkDrop 3 have locked shaders (lines starting
  with MD31= or MD32=). Only MilkDrop 3 can read these. They load here, but
  are drawn with the simple placeholder shader in the file.
- The double presets were checked for errors and by eye, and the blend
  patterns were compared as numbers. They were not compared with MilkDrop 3
  side by side.
- 26 shaders still give a different picture. Most are fractals with small
  rounding differences. Six presets that use the shader type "float1" draw in
  color where MilkDrop draws gray.
- Some presets are dark by design, or stay black when they start from a black
  screen. They need the picture of an earlier preset to work with, in MilkDrop
  too.
- Presets that use picture files need those textures. The library does not
  include any presets or textures.


BUILDING ON WINDOWS
-------------------

Run build-windows.ps1. It needs Visual Studio 2026. All libraries used are
included. For any other setup see docs/building.rst.


LICENSE AND CREDITS
-------------------

ProjectM-PC26 has the same license as projectM: GNU Lesser General Public
License, version 2.1. See LICENSE.txt. The files were changed from the
original in December 2026; changelog.md lists what was changed.

The sound analysis contains code from MilkDrop 2, Copyright 2005-2013
Nullsoft, Inc. Its license is in MILKDROP2-LICENSE.txt. That file has to go
with the library wherever it is distributed.

projectM is the work of the projectM team, see AUTHORS.txt. MilkDrop was
created by Ryan Geiss. This fork is not made or supported by the projectM
team, so please report problems with it to the fork, not to them.
