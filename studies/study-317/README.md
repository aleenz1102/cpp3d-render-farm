# A web made of suns

A single moving fan of golden reflections picks out the tension in nearly invisible silk.

The code in src/89/ builds the full scene. Start at filament.hpp net, collar and pendulum.
Take b is the selected demonstration. The adjacent studies share some of this renderer. Follow the selected take’s entry point.
Use recipe.json for the measurements, tests and the new-subject prompt. The still is for visual reference only.

## Reproduce

Use Python 3, a C++20 compiler (clang++), FFmpeg with libx264 and ffprobe on the path.
Run the following from this directory. The diagnostic frame is zero based.

    bash run.sh --preview 73
    bash run.sh
    bash run.sh --control

The native proof appears in src/89/scratch/. The original print goes to clips/89b.mp4.
The paired control is src/89/scratch/b-control.mp4. Each silent film runs for 144 frames at 24 fps.
The same source works without the gallery or any network services.
Read the instructions and build.sh before compiling. Use a new directory for edits.
Treat the supplied still as a reference. Rebuild the properties in the scene you were asked to make.
Verify that their effect survives motion, a different camera angle and a change of subject.

## Inside src/89/

Start at main.cpp:6 and follow take b to filament.hpp:253.

Call initNoise before the Study constructor and retain marsh.hpp for a, c and d, while Filament draws its strands directly into frame buffers.

Keep the fractional shutter samples shared by strand and pendulum so the weighted knot, reflective collars and falling load blur in step.

Move weight and the hardcoded knot in pendulum together, updating its frozen frame 78 sample and the dense shutter window if release moves.

## Make your own print

After editing the C++ scene, select a range within the 144 frames. This example writes four seconds at 24 fps with a fresh title and preserves the previous print.

    bash run.sh --start 12 --frames 96 --output revised.mp4 --title "Second take"

For a new action with its own timeline, put your C++20 program in shot.cpp. You can include the original headers by name. The printer compiles this file alone. It passes width, height, first frame and frame count as four command line arguments, without a take letter. Write exactly one packed RGB24 image to stdout per frame. Use stderr for diagnostics.

    bash run.sh --solo shot.cpp --preview 20
    bash run.sh --solo shot.cpp --frames 168 --output solo.mp4

Paths are relative to this project unless absolute. Use --width 512 to proof at half size. Shortening the frame range selects part of the existing motion. Change the C++ timing if the entire action needs to fit a new duration. Use --help for options.
