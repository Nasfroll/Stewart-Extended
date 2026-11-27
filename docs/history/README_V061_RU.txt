Stewart Extended v0.6.1 — NPC Face & Parts

Запуск на Windows: распаковать в новую папку, BUILD_VIEWER_V061.bat.
Нужны CMake и Visual Studio C++ Build Tools, как в v0.6.
Открыть FGUY через File -> Load Folder, искать NPC во вкладке Skeletal Viewer.

1. Face: восстановлены исходные лицевые позы по оригинальным клипам для
MortGoldman, MortGoldmanNPC, MortGoldmanPirate, Quagmire, Carter,
Herbert, HerbertAmish, Consuela, EvilMonkey. Это позы по проверенным ID
скелетов; не меняют ключи движений и inverse bind matrices. У NPC, где
лица управляются костями, можно выбрать лицевую позу из совместимого клипа.
2. Parts: Hide known props выключает только отдельно распознанные Phone_Prop_CO,
SubMachineGun_CO, Vacuum_Prop_CO, Bodybag_Prop_CO. Другие детали можно снять
вручную. Export visible parts only (по умолчанию включено) переносит этот
выбор в экспорт выбранного персонажа, в том числе с анимациями. Отключите
галочку, чтобы вернуть все части при экспорте. Batch export включает все
части. Скелет, веса оставшихся частей и все ключи сохраняются. Реквизит,
объединённый с телом в одном меше, пока не разделяется.
3. Для 11 вариантов с совпадающими иерархиями и inverse bind matrices
подключены анимации исходных персонажей. Оригинальные клипы не меняются.
Это не универсальный ретаргетинг между произвольными скелетами.
4. Поддержка равномерно масштабированных скелетов. Agent/Enforcer имеют
масштаб корня около 1.15396. Масштаб сохраняется в GLB. Проверены также
AgentAK, EnforcerShotgun, QueenChicken и PeterNest.

Проверка: tests/check_npc_v061.cpp, tests/npc_v061_results.txt,
tests/npc_v061_manifest.json. Ядро собрано на Linux и проверено на 69
исходных HO; 24 модели + 4 варианта без реквизита, 982 клипа в основных
24 GLB (620 клипов у вариантов с подключёнными совместимыми движениями).
160 ранее экспортированных клипов совпадают по всем дорожкам и ключам.
Windows GUI не проверен: в среде нет системных OpenGL-заголовков и
Windows-компилятора. Импорт в Godot и все клипы визуально не проверены.
Некоторые модели имеют дополнительные элементы, например Agent и PeterNest.
У QuagmireNPC и PeterNest пока нет проверенных подходящих движений.
Исходные названия костей и универсальный перенос пока не реализованы.

Сборка теста (Linux):
g++ -std=c++17 -O2 -Isrc/core -Ideps/glm -Ideps/stb tests/check_npc_v061.cpp src/core/{HoLib,GeometryCommon,CharacterRig,ComboAnimation,SkeletalExporter,DdsConverter}.cpp -o check_npc
./check_npc /path/to/FGUY /path/to/out
