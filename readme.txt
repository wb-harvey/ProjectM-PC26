ProjectM-PC26
=============

Version 4.8.11

ProjectM-PC26 is a changed version (a fork) of libprojectM 4.1.8, the
open-source library that draws MilkDrop music visualizations with OpenGL.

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


WHAT IS THE SAME
----------------

- The programming interface. The public headers are those of libprojectM
  4.1.8 and the library is still named projectM-4.dll, so a program that uses
  4.1.8 can use this library in its place. Only the version number the library
  reports is different: 4.8.11. It is the fork's own number, not a version of
  the original projectM.
- The preset format. Presets do not need to be converted.
- The macOS, Linux, Android and web code is still included. The fork is
  built and tested on Windows only.


HOW IT WAS CHECKED
------------------

The changes were compared with MilkDrop 3.37, with MilkDrop's own equation
compiler and with Microsoft's Direct3D 9 shader compiler. Test collection:
9,795 presets.

- Loading: none crashes and none is refused.
- Equations: MilkDrop's compiler and the one used here agree on all 71,901
  equation blocks. Both reject the same 6, which are typing mistakes in the
  presets.
- Shaders: 2 presets have a shader that does not compile. Microsoft's
  compiler rejects those two as well.
- Shader results: with the same input, 15,866 of 15,895 shaders gave the same
  picture as the Direct3D version.

Loading without an error does not prove that every preset looks exactly right
on screen. Only part of the collection was compared with MilkDrop by picture.


KNOWN LIMITS
------------

- .milk2 files (MilkDrop 3 double presets) are not supported yet. This is
  planned.
- Extras of MilkDrop 3, such as q33 to q64 and more than four custom shapes
  or waves, are not supported.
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

Run build-windows.ps1. The script expects the needed libraries (GLEW and
others) in a "projectM" folder beside this one; its first lines explain this.
For any other setup see BUILDING-cmake.md.


LICENSE AND CREDITS
-------------------

ProjectM-PC26 has the same license as projectM: GNU Lesser General Public
License, version 2.1. See LICENSE.txt. The files were changed from the
original in December 2026; changelog.md lists what was changed.

projectM is the work of the projectM team, see AUTHORS.txt. MilkDrop was
created by Ryan Geiss. This fork is not made or supported by the projectM
team, so please report problems with it to the fork, not to them.
