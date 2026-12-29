#!/bin/bash
# Builds build/economy with the Visual Studio 2022 Build Tools, from WSL. "./build.sh zip" also packs the download.
# "./build.sh install" also copies it into the game:
# set DIRT_TOWN to the game's folder.
set -e; cd "$(dirname "$0")"
TEMP_WIN=$(cd /mnt/c && cmd.exe /c 'echo %TEMP%' 2>/dev/null | tr -d '\r'); W="$(wslpath "$TEMP_WIN")/dirt_town_economy_build"
rm -rf "$W"; mkdir -p "$W"; cp -r src sdk third_party "$W/"
cat > "$W/b.bat" <<'B'
@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
set IMGUI=/external:W0 /external:I third_party\imgui /external:I third_party\modloader /DIMGUI_USER_CONFIG="\"../modloader/imconfig_game.h\""
set FLAGS=/nologo /MP /O2 /MT /EHsc /std:c++20 /utf-8 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE %IMGUI%
mkdir o e
if not exist ..\dirt_town_economy_imgui\imgui.obj (
  mkdir ..\dirt_town_economy_imgui 2>nul
  cl %FLAGS% /W1 /c /Fo..\dirt_town_economy_imgui\ third_party\imgui\imgui.cpp third_party\imgui\imgui_draw.cpp third_party\imgui\imgui_tables.cpp third_party\imgui\imgui_widgets.cpp || exit /b 1
)
cl %FLAGS% /W4 /Foo\ src\*.cpp src\company\*.cpp src\game\*.cpp ..\dirt_town_economy_imgui\*.obj /LD /Fe:economy.dll /link /Brepro user32.lib || exit /b 1
cl %FLAGS% /W4 /Isdk /Foe\ sdk\example\example.cpp /LD /Fe:economy_example.dll /link /Brepro user32.lib || exit /b 1
B
sed -i 's/$/\r/' "$W/b.bat"; (cd "$W" && cmd.exe /c b.bat) || { echo "the build failed"; exit 1; }
rm -rf build; mkdir -p build/economy/economy_models build/economy/economy_licenses build/economy_example
# every file here also lies over the game's own of that name, for the loader: so none has a name another mod may use
cp -r "$W/economy.dll" mod/* build/economy/; cp LICENSE THIRD_PARTY.md build/economy/economy_licenses/; python3 tools/areas.py build/economy/economy_models
cp "$W/economy_example.dll" sdk/example/*.toml build/economy_example/
rm -rf "$W"; echo "built build/economy"
if [ "$1" = zip ]; then      # the download: build/Economy-<version>.zip
  python3 - <<'P'
import os, tomllib, zipfile
out = 'build/Economy-%s.zip' % tomllib.load(open('mod/mod.toml', 'rb'))['version']
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for d, _, files in sorted(os.walk('build/economy')):
        for f in sorted(files): z.write(os.path.join(d, f), os.path.relpath(os.path.join(d, f), 'build'))
print('packed', out)
P
fi
if [ "$1" = install ]; then
  : "${DIRT_TOWN:?set DIRT_TOWN to the folder of the game}"
  rm -rf "$DIRT_TOWN/mods/economy"; cp -r build/economy "$DIRT_TOWN/mods/"; echo "installed into the game"
fi
