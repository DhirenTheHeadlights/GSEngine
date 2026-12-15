# HumanoidLocomotion: `--play-record`

Owner: HumanoidLocomotion (project code, not the engine). Moved here from phase 6 of the offscreen output plan (deleted 2026-12-01) on 2026-12-01, because that repo is not on this machine. Move it into the HumanoidLocomotion backlog when that repo is next at hand.

The engine side already exists: capture recording requests with a duration (`Engine/Engine/Source/Graphics/Renderers/Post/CaptureRenderer.cppm`), windowless render, and the fixed-step override.

## Work

6. **Project (HumanoidLocomotion).**
   - Add `--play-record <path>` and `--play-record-seconds <time>`.
   - Run the play setup with `create_window=false, render=true`, `set_fixed_step_override(1)`, `viewer_camera::update` in follow mode, and a recording request at autostart.
   - Exit when the recording closes.

## Verification

- **Phase 6:** `--play-record` on the current walker checkpoint produces a clip under 10 MB (bitrate 4.5 Mb/s for 16 s, per the existing setting note).
