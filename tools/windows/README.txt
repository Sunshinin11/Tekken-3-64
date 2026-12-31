TEKKEN 3 FOR NINTENDO 64 - ROM BUILDER
======================================

1. Extract the whole ZIP to a folder.
2. Put the .bin and .cue files of YOUR American Tekken 3 disc (SLUS-00402)
   in that folder.
3. Double-click "BUILD ROM.bat" and wait a few minutes.

The ROM comes out in the same folder: "Tekken 3 64.z64".

- 64-bit Windows 10 or 11. Nothing to install, no internet needed.
- 2 GB of free space are needed during the build.
- If the disc is in another folder, a window opens so you can pick the file.
  You can also drag the .cue onto the BAT.
- If the disc is a .zip, .rar, .7z or .chd, extract it first.
- If Windows shows "Windows protected your PC", that is because the program
  has no paid signature: "More info" > "Run anyway".
- The Expansion Pak is required on the console or emulator. Saves go to the
  Controller Pak.

This package contains neither the ROM nor any game files.


Programs in the bin folder
--------------------------
- builder.exe, tekken3.elf: https://github.com/Sunshinin11/Tekken-3-64
- mkasset, audioconv64, mkdfs, n64tool, n64elfcompress, ed64romconfig:
  libdragon, https://github.com/DragonMinded/libdragon (Unlicense)
- ffmpeg.exe (with libx264): GPL v3, built by
  https://www.gyan.dev/ffmpeg/builds/ - source: https://ffmpeg.org
