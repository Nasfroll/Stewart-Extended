# Changelog

## 0.7.3 — Vehicle Integration
- Experimental Godot driving template: vehicle selection, enter/exit, steering, suspension, braking and reset; 38 geometry-derived profiles (37 drivable, one static trailer).
- Retains NPC movement, dialogue and lip-sync controllers.
- C++ extraction remains based on 0.7.2; current source packaging consolidates Windows build scripts, adds the existing NPC exporter as an optional CMake target, and documents submodule setup.

## 0.7.2 — Vehicle Library
- Vehicle-specific GLB export with distinct wheel groups, two bus door panels and estimated pivots/orientation; dedicated CLI and Godot preview.

## 0.7.0 — Object Library
- Search/filter, individual and batch export of static props; improved UV/normal handling; experimental NPC collision changes.

## 0.6.5 — Godot NPC Library
- Godot-ready export, catalog builder and locomotion retarget batch tool.

## 0.6.4 — Retarget and Bone Speech
- Anatomical aliases, experimental motion transfer, upper-body layering, calibrated baked bone speech.

## 0.6 / 0.6.1 — NPC Support
- Recursive HO indexing, cross-archive character search, additional skin geometry layouts and NPC export.

## 0.5–0.5.5 — Animation, Face and Lip Sync
- Animation library export, mouth/eye atlas handling, face adjustments, UV runtime support and WAV/Rhubarb speech cues.

## 0.2–0.4 — Character and Animation Export
- Character viewer and batch export, rig/skin support and original animation decoding.

Historical version notes (some commands refer to retired build scripts or separately distributed assets): [docs/history](docs/history/). Historical validation data: [tests/reference](tests/reference/).
