# CallOfCthulhu-NX

*Call of Cthulhu: Dark Corners of the Earth* (оригинальная Xbox) как нативная программа для Nintendo Switch, Windows и Linux. Это статическая рекомпиляция: код вашей копии игры переводится в C++ и собирается вместе с заменой системы Xbox.

**Файлов игры, её кода и готовых сборок здесь нет.** Нужна собственная копия игры: распакованный диск или образ `.iso`. Подходит выпуск, у которого SHA-1 файла `default.xbe` равен `e8b416ebd9925085128268d60e47549b0fe3838d`; сборщик это проверяет.

## Состояние

| Система | Проверено |
|---|---|
| Windows (D3D11, D3D12, Vulkan) | Ролики, меню, уровни |
| Linux | Ролики, меню, начало игры, программный Vulkan |
| Nintendo Switch | Запускается на консоли. Скорость, картинка и последние исправления звука на консоли ещё не проверены |

## Сборка NRO

В Linux или WSL, одной командой:

```
./build_nro.sh "/путь/к/игре"                        # папка диска или .iso
./build_nro.sh "/путь/к/игре" --files                # и сразу скопировать файлы игры (3 ГБ)
./build_nro.sh "/путь/к/игре" --release v0.1.0       # собрать и создать/обновить GitHub-релиз
```

В Windows с установленной WSL можно перетащить папку игры или `.iso` на `build_nro.bat`; флаг `--release v0.1.0` работает и там (нужен `gh` на Windows).

Сборщик сам проверяет `default.xbe`, скачивает SDK и библиотеки, собирает рекомпилятор, переводит код игры и собирает NRO. Первый раз это занимает от 10 минут.

Заранее нужны:

1. `git cmake ninja-build python3 g++`
2. [devkitPro](https://devkitpro.org/wiki/Getting_Started) и пакеты `switch-dev switch-sdl2 switch-libexpat switch-zlib switch-libzstd`. Папка задаётся в `DEVKITPRO`, по умолчанию `/opt/devkitpro`.
3. NVK, драйвер Vulkan для Switch (ниже).

### NVK

Драйвер берётся из [mesa-switch](https://github.com/danfromtico/mesa-switch), порт собирался с коммитом `1a8c1a66d6fd8d65f10107c4627ffc3606ba5631`. Соберите его по инструкции из того репозитория и укажите папку, где лежат `lib/libvulkan.a` (со всеми частями драйвера внутри) и `include/vulkan`:

```
export COC_NVK=/путь/к/portlibs/switch
```

## Установка на Switch

1. Скопируйте `switch_sd/switch` на карту памяти.
2. Файлы диска должны лежать в `/switch/callofcthulhu/game` (`default.xbe` и папки рядом с ним).
3. Запускайте с полной памятью: удерживайте R при старте любой игры, затем выберите программу в hbmenu.

Рядом с NRO появятся настройки `callofcthulhu.toml`, сохранения `hdd` и журналы `logs`. Если что-то не работает, приложите к сообщению об ошибке папку `logs`.

## Сборка для Windows

Нужна Visual Studio с C++, CMake и clang. Один раз выполните `bash tools/get_sdk.sh` (Git Bash), положите файлы игры в `assets` и запустите `build.bat`.

## Устройство

| Папка | Что в ней |
|---|---|
| `config/game.toml` | Адреса функций и хуки для рекомпилятора |
| `src` | Код, который относится к этой игре |
| `port` | Слой для Linux и Switch |
| `tools` | Части сборщика и `sdk.patch`, правки к SDK |
| `sdk` | SDK, создаётся `tools/get_sdk.sh`. После правок в нём: `tools/get_sdk.sh --save` |

## Релиз NRO на GitHub

В репозитории есть инструмент, который упаковывает готовый NRO и создаёт или обновляет его GitHub-релиз. `build_nro.sh --release TAG` и `build_nro.bat ... --release TAG` вызывают его сразу после сборки.

Что нужно:
- собранный switch_sd/switch/callofcthulhu/callofcthulhu.nro (см. раздел «Сборка NRO»);
- [GitHub CLI](https://cli.github.com/) (gh), авторизованный командой gh auth login.

### Windows (PowerShell / cmd)

```bat
tools\release_nro.bat v0.1.0
```

Можно передать файл с заметками релиза:

```bat
tools\release_nro.bat v0.1.0 notes.md
```

Или вызвать PowerShell-скрипт напрямую с дополнительными параметрами:

```powershell
powershell -ExecutionPolicy Bypass -File tools/release_nro.ps1 -Tag v0.1.0
powershell -ExecutionPolicy Bypass -File tools/release_nro.ps1 -Tag v0.1.0 -Draft
powershell -ExecutionPolicy Bypass -File tools/release_nro.ps1 -Tag v0.1.0 -Prerelease -NotesFile notes.md
powershell -ExecutionPolicy Bypass -File tools/release_nro.ps1 -Tag v0.1.0 -DryRun
```

### Linux / WSL

```bash
./tools/release_nro.sh v0.1.0
./tools/release_nro.sh v0.1.0 --notes-file notes.md
./tools/release_nro.sh v0.1.0 --draft
./tools/release_nro.sh v0.1.0 --dry-run
```

### Что попадает в релиз

Скрипт берёт уже собранный NRO, не пересобирает игру и не включает игровые файлы. В релиз загружаются:

- CallOfCthulhu-NX-<tag>-switch.zip — готовая раскладка для SD-карты (switch/callofcthulhu/callofcthulhu.nro и пустая папка game/ для файлов игры);
- callofcthulhu-<tag>.nro — отдельный файл NRO.

Если релиз с таким тегом уже есть, его файлы заменяются (`--clobber`), а заметки обновляются, только если передан `--notes`/`--notes-file` (PowerShell: `-Notes`/`-NotesFile`).

Перед публикацией можно проверить результат без создания релиза флагом -DryRun (PowerShell) или --dry-run (bash). Собранные артефакты лежат в out/release/.

## Благодарности

- [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp) от TGP482 (MIT, `tools/SDK_LICENSE.txt`): рекомпилятор и среда выполнения.
- [mesa-switch](https://github.com/danfromtico/mesa-switch): NVK для Switch.
- Mesa, devkitPro, SDL, Dear ImGui, glslang, toml++, Zydis.

Проект не связан с правообладателями игры.
