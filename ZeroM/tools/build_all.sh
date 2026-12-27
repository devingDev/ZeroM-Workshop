#!/bin/bash
# build_all.sh - build ZeroM, the mods (run inside WSL; dev.cmd calls it).
#   bash tools/build_all.sh                 build everything
#   bash tools/build_all.sh zerom netherite build only these (names below)
# Outputs go to ../ZeroM-RE/out/zerom (where vita.py deploys from). See the printed WSL build folder for this checkout.
set -e
export VITASDK=${VITASDK:-/usr/local/vitasdk}
export PATH=$VITASDK/bin:$PATH
REPO="$(cd "$(dirname "$0")/.." && pwd -P)"
# CMake caches absolute paths. Separate checkouts must not share build trees.
# Keep a previous tree only where it already belongs to this exact project.
checkout=$(printf '%s' "$REPO" | cksum)
build_root="$HOME/zerom-builds/by-path/${checkout%% *}"
# The SDK passes the export YAML to vita-elf-create without quoting its
# absolute name. Point CMake at a stable, space-free path in this case.
source_root="$REPO"
if [[ "$REPO" =~ [[:space:]] ]]; then
    build_root="$build_root/sdk"
    mkdir -p "$build_root"
    source_root="$build_root/source"
    if [ ! -e "$source_root" ] && [ ! -L "$source_root" ]; then
        ln -s -- "$REPO" "$source_root"
    fi
    if [ ! "$source_root" -ef "$REPO" ]; then
        echo "Build path already belongs to a different source tree: $source_root" >&2
        exit 1
    fi
fi
OUT="$REPO/../ZeroM-RE/out/zerom"
mkdir -p "$OUT"

# dev.cmd uses tools/dev_build.py to read this list (including dev test mekanism).
# tools/workshop_check.py and MekanismMod/tests/workshop_walk.py share the
# controller walk. tools/workshop_guide.py exports the same test catalogue.
# These host tools need no additional console plugin.
# name : source folder : output file
PROJECTS="
zerom:ZeroM-base:ZeroM.suprx
gamemode:GameModeMod:gamemodemod.suprx
customitem:CustomItemMod:customitemmod.suprx
netherite:NetheriteMod:netheritemod.suprx
extras:ExtrasMod:extrasmod.suprx
kitchen:KitchenMod:kitchenmod.suprx
beyond:BeyondMod:beyondmod.suprx
pipez:PipezMod:pipezmod.suprx
mekanism:MekanismMod:mekanismmod.suprx
"

want() { [ $# -eq 0 ] && return 0; for w in "${@:2}"; do [ "$w" = "$1" ] && return 0; done; return 1; }

fail=0
for p in $PROJECTS; do
    name=${p%%:*}; rest=${p#*:}; src=${rest%%:*}; file=${rest#*:}
    if [ $# -gt 0 ] && ! want "$name" "$@"; then continue; fi
    b="$build_root/$name"
    old="$HOME/zerom-builds/$name"
    if [ -f "$old/CMakeCache.txt" ] && grep -Fqx "CMAKE_HOME_DIRECTORY:INTERNAL=$source_root/$src" "$old/CMakeCache.txt"; then
        b="$old"
    fi
    mkdir -p "$b"
    echo "== $name ($src) in $b"
    : >"$b/build.log"
    if (cd "$b" && cmake "$source_root/$src" >cmake.log 2>&1 && make >build.log 2>&1) && [ -f "$b/$file" ]; then
        # Game plugins are relocated when the loader opens them. Check
        # exactly the targets eligible for deploy before publishing a file.
        case "$file" in
            ZeroM.suprx|*mod.suprx)
                elf="$b/${file%.suprx}"
                if ! python3 "$REPO/tools/tester_check.py" "$b/$file" || ! python3 "$REPO/tools/check_velf.py" "$elf" "$elf.velf"; then
                    echo "   FAILED (game plugin relocation check, previous output retained)"
                    fail=1
                    continue
                fi
                ;;
        esac
        cp "$b/$file" "$OUT/"
        echo "   ok -> out/zerom/$file ($(stat -c%s "$b/$file") bytes)"
    else
        tail -n 25 "$b/cmake.log" "$b/build.log" 2>/dev/null || true
        echo "   FAILED (see $b, run 'make' there for the full output)"; fail=1
    fi
done
exit $fail
