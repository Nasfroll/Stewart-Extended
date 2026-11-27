# Stewart Extended

**v0.7.3 — Vehicle Integration** · Experimental / work in progress

[Русская документация](README.ru.md) · [Godot integration](docs/GODOT.md) · [Changelog](CHANGELOG.md) · [Validation](docs/VALIDATION.md) · [Publishing your fork](docs/PUBLISH.md)

Stewart Extended is a community fork of [Stewart by sakis720](https://github.com/sakis720/Stewart), an OpenGL map and 3D asset viewer for the PC version of **Family Guy: Back to the Multiverse**. The extended project adds character extraction, original skeletal animations, facial animation and lip sync, prop and vehicle export, and experimental Godot integration.

It is a reverse-engineering and asset-development toolkit, not a standalone copy of the game or a finished open-world game. Use your own legally obtained PC game files. Original game archives, exported models, textures and voice recordings are not distributed with this source package.

## Features

| Area | Capabilities |
| --- | --- |
| Maps and archives | Recursive `.ho` archive indexing, map geometry preview and GLB export; original map workflow retained. |
| Characters | Cross-archive character search, skinned mesh and skeleton preview, weights and materials, rigged GLB, mesh visibility and optional removal of selected mesh parts. |
| Animation | Decode compatible original ComboAnimBlob clips, preview and export one or multiple animations, optional root motion, experimental anatomical bone aliases, retargeting and upper-body layering. |
| Face and speech | Eye direction, eyelid and mouth atlas frames, facial bone adjustments, WAV playback and approximate audio lip sync, optional Rhubarb phonetic cues/TSV, JSON speech cues and baked bone speech. |
| Props | Search/category filters, individual or batch GLB export with embedded diffuse PNG textures and TSV catalog. |
| Vehicles | Vehicle-specific export, Body/Wheel nodes, two separated school-bus door panels, estimated forward direction and pivots. |
| Godot 4.3+ | NPC catalog builder, facial and speech controllers, NPC movement/dialogue prototype, vehicle preview and experimental driving/enter/exit prototype. |
| CLI | Headless C++ batch export for props, vehicles, experimental NPCs and locomotion retargeting; separate legacy Python character extractor. |

### Previously recorded validation

The included historical reports cover 69 HO archives, 2,478 static Model records (including fragments and variants), 38 vehicle models with 196 visual wheel nodes and two separated door panels, and a previously assembled 115-character GLB library (4,952 original clip instances and 51 adapted clips). These are reference results, not bundled assets or guarantees for every game archive. See [tests/reference](tests/reference/) and [history](docs/history/).

## Build on Windows (x64)

Requirements: Windows with OpenGL 3.3 support, Git, CMake 3.14+ (3.21+ for Visual Studio 2022; CMake 3.x recommended), Visual Studio 2022 or Build Tools with **Desktop development with C++**, MSVC and Windows SDK.

Clone your fork using its HTTPS URL (replace the example):

```powershell
git clone --recurse-submodules https://github.com/YOUR-USERNAME/Stewart.git
cd Stewart
git submodule update --init --recursive
```

Run `build.bat` from the repository root, or build manually:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
.\build\Release\Stewart.exe
```

The default build creates `Stewart.exe`, `StewartProps.exe` and `StewartVehicles.exe` in `build/Release/`. Optional targets:

```powershell
cmake --build build --config Release --target StewartNPC StewartLocomotion --parallel 4
```

Dependencies (GLFW, Dear ImGui, stb, GLM and Portable File Dialogs) are Git submodules; GLAD is included in `src/thirdparty/`. Do not replace gitlinks with copied dependency folders. A GitHub-generated source ZIP does not include submodule contents; use a recursive clone.

## Usage

1. Start `Stewart.exe`; select **File > Load Folder...** and choose your PC game's `FGUY` directory containing `.ho` archives (e.g. `Levels`, `Global_Scenes`, `Levels_Loading`).
2. **Map Viewer**: select an archive, inspect geometry and use **File > Export GLB...**.
3. **Skeletal Viewer**: find a character across archives, inspect Skeleton, Face, Animations, Lip Sync and Transfer. Use **Export rigged GLB**, **Export selected clips to one GLB** or **Export Godot-ready NPC GLB** as appropriate.
4. **Object Viewer**: search or filter categories (including `vehicle`), select a model, use **Export selected object GLB** or **Batch export filtered objects**.
5. For speech, choose a WAV file in **Lip Sync > Open WAV and analyze**. The built-in analyzer is approximate; optional [Rhubarb Lip Sync](https://github.com/DanielSWolf/rhubarb-lip-sync) provides phonetic cues and is installed separately. Export JSON for the Godot atlas controller, or a baked bone speech GLB for calibrated bone-based mouths.

## Headless tools (Linux / Windows)

```bash
cmake -S . -B build-cli -DSTEWART_HEADLESS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-cli --target StewartProps StewartVehicles StewartNPC StewartLocomotion --parallel 4
```

On Windows with a Visual Studio generator use `--config Release` and executables under `build-cli/Release/`. Linux examples:

```bash
./build-cli/StewartProps /path/to/FGUY /path/to/props
./build-cli/StewartVehicles /path/to/FGUY /path/to/vehicles
./build-cli/StewartNPC /path/to/npc_exports /path/to/FGUY Mort
./build-cli/StewartLocomotion /path/to/FGUY /path/to/adapted
```

Props and vehicles accept an optional case-sensitive name substring. NPC also accepts an optional substring; omit it for all recognized rigged models. Note the NPC utility uses **output first**, unlike the other three. NPC export is experimental; review its output log.

The legacy Python extractor (`character_tools/`) is optional and separate from the C++ viewer: Python 3.11+, `pip install -r character_tools/requirements.txt`, then `python character_tools/character_gui.py`, or `START_CHARACTER_EXPORTER.bat` on Windows. `BUILD_CHARACTER_EXE.bat` produces a PyInstaller executable. This older tool extracts raw animation blocks rather than decoding them.

## Godot integration

The source templates are under `godot_face/`, `godot_npc/game_template/` and `godot_vehicle/` (including `driving_template/`). They require locally generated assets; opening a bare template does not produce a populated world. See [the setup guide](docs/GODOT.md).

## Limitations

- PC game format only; incomplete archive, material, animation and rig support. Some assets have incorrect or missing textures, props, poses, pivots or LOD choices.
- Bone aliases are inferred, not original developer bone names. Retargeting is limited to known profiles; no complete IK or universal retargeting.
- The map viewer is not a full scene editor. Godot templates contain a test area, not a reconstructed Quahog map or autonomous city simulation.
- Vehicle physics is experimental: 37 drivable profiles plus one static trailer; most doors are part of the body mesh, no trailer coupling or authentic game physics. The bus door pivots and suspension need calibration.
- This source release is based on v0.7.3; its C++ extraction is unchanged from v0.7.2 except for build configuration. Windows GUI and Godot runtime need local testing.

## Repository structure

```text
src/                  C++ application, parsing and export code
character_tools/      Legacy Python character extractor
godot_face/          Facial and speech runtime scripts
godot_npc/           NPC catalog builder and gameplay template
godot_vehicle/       Vehicle preview and driving templates
tests/               Regression programs, validators, audio fixtures
tests/reference/     Historical validation reports and catalogs
docs/                Setup guides and version history
deps/                Git submodules (populated after cloning)
```

## Credits and license

Original Stewart: [sakis720](https://github.com/sakis720/Stewart). Original project and copyright notices are retained. The source code is licensed under the GNU GPL; see [LICENSE](LICENSE). Third-party libraries retain their own licenses: [GLFW](https://github.com/glfw/glfw), [Dear ImGui](https://github.com/ocornut/imgui), [GLAD](https://github.com/Dav1dde/glad), [GLM](https://github.com/g-truc/glm), [stb](https://github.com/nothings/stb), [Portable File Dialogs](https://github.com/samhocevar/portable-file-dialogs) and upstream credit to [HoExtractor](https://github.com/barncastle/hoextractor).

Family Guy and the original game assets belong to their respective rights holders. This is an unofficial fan project, not affiliated with or endorsed by them. The code license does not grant rights to original game assets. The inherited character icon is not covered by an asserted license for game artwork; verify permission before public redistribution or replace it with an original icon.

Issues and pull requests are welcome. Please include the version, reproduction steps and error messages; do not attach proprietary game archives or exported game assets.
