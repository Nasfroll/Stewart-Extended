Stewart Extended v0.1 — экспериментальный экспорт персонажей Family Guy: Back to the Multiverse (PC)
Основа: Stewart, sakis720, GPL-3.0-or-later. Исходная лицензия сохранена.

БЫСТРЫЙ СТАРТ
1. Распакуйте архив. Установите Python 3.11–3.13 x64 (python.org, с Python Launcher).
2. Запустите START_CHARACTER_EXPORTER.bat. Для первой установки numpy и Pillow нужен интернет.
3. Выберите четыре файла PLYN.ho, PLYS.ho, PLYW.ho, PLYX.ho одновременно.
4. Укажите выходную папку, фильтр Lois_Rig_Geo (или другой) и нажмите Экспорт GLB.
5. Откройте model.glb в Godot 4 или Blender. report.json описывает детали экспорта.
   Выберите Все модели для пакетного извлечения. Каталог игры целиком пока не рекомендуется.

СБОРКА EXE
BUILD_CHARACTER_EXE.bat создаёт dist\StewartCharacterExporter.exe через PyInstaller.
Это отдельный экспортёр с GUI, не исходный 3D-просмотрщик Stewart.
Оригинальный Stewart с исправленным чтением вершин и экспортом bind-pose из Skeletal Models:
установите Visual Studio Build Tools (Desktop development with C++) и CMake, запустите build.bat.
В build\Release\Stewart.exe будет Windows-приложение при успешной сборке.
Встроенный экспорт в меню Stewart пока сохраняет только геометрию; для скелета используйте отдельный экспортёр.

КОМАНДНАЯ СТРОКА
py -3 character_tools\ho_characters.py "D:\Game\FGUY\Global_Scenes\Players" -o "D:\HO_export" --match Lois_Rig_Geo --raw-animations
Для запуска из командной строки должны быть установлены numpy и Pillow (pip install -r character_tools\requirements.txt).
--match "" — все модели; без --match только инвентаризация.

ЧТО ПРОВЕРЕНО
На четырёх оригинальных файлах: 17187 записей, 1332 SkinGeometry, 315 SkeletonBlob, 1864 ComboAnimBlob (включая дубликаты).
6 основных моделей экспортированы без пропущенных частей: Lois 49 костей, Peter 58, Brian 70, Meg 60, Chris 46, Stewie 47.
GLB включает оригинальные inverse bind matrices, иерархию, веса, вершины, нормали, UV, индексы и цветные текстуры PNG.
Кости пока обозначены bone_000 и т.д.; оригинальные имена не установлены.
Материалы упрощены. Возможны проблемы с дополнительной геометрией лица, повреждениями, LOD и специальными шейдерами.
Некоторые другие типы моделей не распознаны; ошибки отражаются в export_summary.json.
Python CLI реально запускался; C++ ядро компилировалось и проверялось на HO (1049 из 1332 записей геометрии прочитаны).
GUI Windows, EXE, импорт в Godot и визуальное проигрывание не проверены. Сборка Stewart GUI в Linux заблокирована отсутствием GL/XRandR headers; Windows-компилятора нет.

АНИМАЦИИ
ComboAnimBlob, AnimationSet, AnimList извлекаются в raw_animations как исходные .bin, с инвентарём в JSON.
В 4 архивах 1282 уникальных по ID блока ComboAnimBlob. Оригинальные сжатые ключи ещё не декодированы; GLB не содержит анимационных дорожек.
Для дальнейшего reverse engineering сохранён исходный SkeletonBlob в skeleton.bin каждого персонажа.
Не распространяйте игровые ресурсы без разрешения правообладателя.
