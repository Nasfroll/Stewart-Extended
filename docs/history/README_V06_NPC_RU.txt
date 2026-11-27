Stewart Extended v0.6 NPC
Основано на v0.5.5. Редактор сцен не добавлен.
1. BUILD_VIEWER_V06.bat (Windows, Visual Studio C++ Build Tools, CMake).
2. File -> Load Folder, выберите FGUY (включая Global_Scenes, Players, Levels).
3. Skeletal Viewer -> Find character in all archives, наберите Mort, Joe, Consuela и т.д.
4. Выберите результат. Загружается только персонаж, не карта.
5. Вкладки Skeleton, Face, Animations, Lip Sync остаются от v0.5.5.
6. Export rigged GLB или Export selected clips to one GLB.
Новые форматы: compact 16/20 байт; позиция float3, одна кость uint32 либо 4 веса uint8 + 4 индекса uint8, нормали SNORM16x4 из отдельного буфера 0x120. Старые форматы оставлены.
Индекс ресурсов ускоряет ссылки между HO. Поиск показывает уникальные имена Model с _Rig_Geo, наличие поддерживаемой геометрии проверяется при выборе. Архивы сканируются рекурсивно.
Карта и Object Viewer при выборе NPC очищаются, чтобы не экспортировать ошибочно ресурсы другого архива. Для их просмотра снова выберите архив на соответствующей вкладке.
Ограничения: не все модели и анимации поддержаны; подбор анимаций по имени и числу каналов не доказывает правильную семантику скелета. В некоторых NPC есть несколько геометрий/LOD, реквизит, закрытые глаза. Коррекция лиц не переносилась на новых героев. Проверка 69 HO, 362 записей Model со скелетом/геометрией, 3318 уникальных ComboAnimBlob. C++-ядро проверено экспортом. Windows-интерфейс не скомпилирован (нет Windows/OpenGL SDK в среде). Не заменяйте рабочую версию v0.5.5 до проверки.
В tests/npc_catalog_v06.json полный каталог обнаруженных моделей со ссылками на скелет или skin geometry. tests/export_npc_v06.cpp - использованный тестовый CLI, сборка Linux из корня проекта:
g++ -std=c++17 -O2 -Isrc/core -Ideps/glm -Ideps/stb tests/export_npc_v06.cpp src/core/{HoLib,GeometryCommon,CharacterRig,ComboAnimation,SkeletalExporter,DdsConverter}.cpp -o export_npc
./export_npc OUT FGUY Mort
CLI подбирает модели с >=20 костей, необязательный 3-й аргумент - регистрозависимый фильтр имени.
