# cpp3d-render-farm

Render `petergpt/cpp-3d-styles` scenes on free GitHub Actions runners, split
frame-by-frame across parallel jobs (up to 20 at once on public repos).

## Benchmark built in

Default workflow run = **frames 36–55, 20 frames, 1024 wide**, one frame per
job — the exact workload used for the Kaggle single-kernel comparison and the
phone baseline (0.86 s/frame on 8 ARM cores).

For a full 6-second film: Run workflow → `total_frames=144`, `chunks=20`,
`start_frame=0`.

## How a run works

1. `prep` builds the matrix (`scripts/make_matrix.py`).
2. Each `render` job compiles `src/` (the upstream `examples/wet-enamel`
   renderer, MIT — see `UPSTREAM-LICENSE`), renders its slice, converts
   PPM → PNG, and uploads frames + `timing-<chunk>.txt`.
3. `assemble` downloads every chunk, encodes `film-*.mp4` (libx264), and
   uploads the MP4 + all chunk timings as the `film` artifact.

## Adapting another style

Replace the three files in `src/` (`main.cpp`, `lamp.hpp`, `enamel.hpp`) with
the style's C++ from `styles.py extract <style>`, keeping the same CLI
contract: `<binary> <frame> [width]` writes a PPM to stdout. Adjust
`start_frame`/`total_frames` to the style's frame count.

## Repo must be public

GitHub-hosted runners are free and unlimited-minute for public repositories
(standard 4-vCPU `ubuntu-latest`). Private repos would burn paid minutes.
