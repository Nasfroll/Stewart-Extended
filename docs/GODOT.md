# Godot integration / Интеграция Godot

Godot 4.3+ (Compatibility renderer). The repository contains source templates only; export assets from your own copy of the PC game. Use a separate working directory outside the repository so generated assets are not committed.

## 1. NPC library / Библиотека NPC

Export characters with **Skeletal Viewer > Animations > Export Godot-ready NPC GLB** (recommended for selected characters) or the experimental `StewartNPC` batch CLI. For the latter, the output directory comes before the FGUY directory. Exported GLB must have skin data and compatible animation clips. Keep the model filenames, since the demo selects characters by their catalog IDs.

Optionally build experimental adapted locomotion with `StewartLocomotion <FGUY> <adapted-output>`. It only handles known bone profiles, and may skip incompatible models.

Create a separate Godot project by copying `godot_npc/game_template/`, then build the catalog using Python 3.11+:

```bash
python godot_npc/build_library.py /path/to/NPCProject /path/to/npc_exports
# Optional adapted movement, or multiple input export directories/ZIPs:
python godot_npc/build_library.py /path/to/NPCProject /path/to/npc_exports --adapted /path/to/adapted
```

The script creates `models/`, `character_library.json` and `library_build_report.json`. Later input archives override earlier ones by model ID. The original demonstration library used 115 models; a new local export may differ. The demo needs the models named in `scripts/demo.gd`, including Lois, and valid idle/walk states for movement. Open the copied `project.godot`, wait for import, press F5. The template includes a synthetic Russian test WAV and mouth cue JSON, not original game dialogue.

## 2. Vehicle export / Транспорт

```bash
StewartVehicles /path/to/FGUY /path/to/VehicleExports
```

The CLI writes `vehicle/*.glb` and `objects.tsv` under the output directory. Alternatively batch export the vehicle category in the viewer. Keep the original file names. Optional validation:

```bash
python tests/validate_vehicles_v072.py /path/to/VehicleExports
```

The driving template already contains `vehicle_physics.json` with the historical 38 profiles. The paths in this JSON must match the new export. The simple visual demo under `godot_vehicle/` also needs `vehicle_manifest.json`; for the historical matching export, derive it from the supplied profiles:

```bash
python -c "import json,pathlib; p=json.loads(pathlib.Path('godot_vehicle/driving_template/vehicle_physics.json').read_text()); pathlib.Path('vehicle_manifest.json').write_text(json.dumps([{k:x[k] for k in ('name','file','bounds')} for x in p],indent=2))"
```

Copy that manifest, the exported `vehicle/` folder, and the top-level `godot_vehicle/` files (`project.godot`, `main.tscn`, `demo.gd`, `vehicle_parts.gd`) to a separate project. For a matching 38-model export, you can regenerate the driving profiles with `python godot_vehicle/driving_template/build_vehicle_profiles.py /path/to/VehicleProject /path/to/DrivingProject`. It expects a manifest and all 38 GLBs; it asserts the historical model and wheel counts.

## 3. Driving prototype / Тест вождения v0.7.3

1. Copy `godot_vehicle/driving_template/` into a separate directory.
2. Copy `models/`, `character_library.json`, and `dialogues/` from the assembled NPC project (step 1).
3. Copy the `vehicle/` directory from your transport export (step 2). Check that all paths in `vehicle_physics.json` exist. Keep the included profiles or regenerate them as described above.
4. Import `project.godot` in Godot 4.3+, wait for resource import and press F5.

Expected directory layout:

```text
DrivingProject/
  project.godot
  main.tscn
  scripts/
  character_library.json
  models/*.glb
  dialogues/test_voice_ru.wav
  dialogues/test_voice_ru.json
  vehicle/*.glb
  vehicle_physics.json
```

| Key | Action |
| --- | --- |
| WASD | Walk / drive |
| Shift | Run on foot |
| Space | Jump / brake |
| E | Dialogue / enter or exit vehicle |
| O | Experimental bus door movement |
| R | Reset player or vehicle |
| T | Test lip sync on foot |
| F3 | Collision debug display |
| Esc | Release/capture mouse |

The prototype starts with Lois as player on a temporary test area. NPC movement/dialogue, vehicle selection and basic `VehicleBody3D` physics are experimental. The trailer is static; no coupling, accurate original physics, complete door meshes, or full city simulation. Some character and vehicle combinations require manual adjustment. Godot runtime and export to a standalone game executable have not been verified here; after local testing use Godot's Project > Export with installed matching export templates.

## 4. Face and speech / Мимика и речь

Use `godot_face/fg_face_controller.gd` and `fg_lip_sync.gd` with GLB exported using runtime UV support and corresponding JSON cues plus a separate WAV. For bone-based mouths, calibrate closed/open poses in Stewart and export the baked `Speech` clip. See `godot_face/README_RU.txt` for detailed controls. Do not mix unrelated versions of the scripts and model catalogs without testing.
