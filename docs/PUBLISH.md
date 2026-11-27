# Публикация в существующем GitHub-форке

1. Клонируйте именно свой форк, если его ещё нет локально. Не создавайте новый репозиторий поверх оригинального форка.

```powershell
git clone --recurse-submodules https://github.com/YOUR-USERNAME/Stewart.git
cd Stewart
```

2. Распакуйте подготовленный ZIP прямо в корень клона (там, где `CMakeLists.txt`), с заменой файлов. Не удаляйте `.git` и не заменяйте содержимое `deps/` вручную. ZIP содержит файлы проекта в корне, без дополнительной папки.

3. Если ранее копировали Extended в этот клон, удалите устаревшие `BUILD_VIEWER_V*.bat` и старые корневые `README_*_RU.txt` (они перенесены в `docs/history/`). Не удаляйте `BUILD_CHARACTER_EXE.bat` и `START_CHARACTER_EXPORTER.bat`.

4. Проверьте подмодули, изменения и соберите проект:

```powershell
git submodule update --init --recursive
git ls-files --stage deps/
git status --short
.\build.bat
```

В оригинальном форке пять записей `deps/*` должны быть Git submodule (режим `160000`). Пакет сохраняет `.gitmodules`, но сам ZIP не содержит Git-метаданных, поэтому не создаёт gitlinks автоматически. Если в вашем клоне нет этих записей, восстановите их из исходного upstream до публикации. Не обновляйте версии зависимостей без необходимости.

5. После успешной локальной сборки и проверки:

```powershell
git add -A -- . ':!deps'
git diff --cached --stat
git diff --cached --submodule
git commit -m "Stewart Extended v0.7.3: characters, animation, props and vehicles"
git push -u origin HEAD
```

Проверьте, что в коммит не попали игровые архивы, экспортированные GLB, сборки, личные данные и лишние файлы. Ссылка на форк и его ветка в предоставленном ZIP отсутствуют; команды используют текущую ветку вашего локального клона. При желании создайте релиз `v0.7.3` в GitHub Releases после проверки Windows EXE; туда можно приложить только собранные исполняемые файлы и необходимые лицензии, но не игровые ресурсы.

## GitHub About

**Description:** Extended Family Guy: Back to the Multiverse asset viewer and GLB exporter — maps, characters, animations, lip sync, props, vehicles and Godot integration.

**Topics:** `family-guy`, `back-to-the-multiverse`, `game-tools`, `reverse-engineering`, `asset-extraction`, `glb`, `gltf`, `godot`, `cpp`, `opengl`, `animation`, `lip-sync`
