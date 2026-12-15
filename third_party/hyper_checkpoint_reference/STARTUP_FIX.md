# Hyper Alpha startup fix 1

Extract `Hyper_Alpha_Startup_Fix.zip` into your existing Hyper Alpha emulator
folder and replace the matching files. Keep the six ZIP files already in
`roms/`. Run `Start_Hyper_Alpha.bat` (or the gamepad launcher).

The previous executable was built without FBNeo's `LSB_FIRST` setting. Its
68000 memory interface therefore swapped already word-swapped instructions
again. The complete frontend reproduced an immediate initialization failure:
`NATIVE_UNMAPPED 10000`, followed by `native_unmapped`. It then incorrectly
returned exit code zero, and the launcher closed before the error could be read.

The dedicated desktop makefile now sets the required host byte order. Every
emulator object was rebuilt, and the driver refuses to compile without that
setting. The new executable also launches Hyper when opened directly.
Startup failures return a nonzero exit code; the batch launcher writes
`Hyper_Alpha.log` and keeps the error visible. Archive loading now rejects
missing or mismatched ROM data before starting the game. Its total-byte counter
also supports this set's combined size above 2 GiB.

The full FBNeo integration test completed 5,100 frames into a Ryu–Ken match,
loading all six archive catalogs through the real frontend and using the Sek
68000 core. Video and 48 kHz audio initialized successfully. The complete
16,422,000-byte audio capture and final 384×224 frame match the independent
68000 reference exactly; 37 sound commands had zero unmapped requests.
A missing-audio-archive check now returns exit code 1 with the archive named,
and also verified that opening the executable without arguments selects Hyper.

Verification records are included under `verification/`. The integration test
used Linux and SDL dummy video/audio devices. The Windows executable is
cross-compiled from the same
corrected driver and memory-interface sources; a physical Windows audio/video
device has not been tested here.

Rebuilding from an older source directory requires deleting the old emulator
object files before compiling: changing a compiler definition alone does not
invalidate Make's existing objects. The corrected source checkpoint contains
the makefile, driver guard, frontend changes, launchers and integration script.
