#!/usr/bin/env bash
# Inicia o Shadow of the Colossus PC com HUD PS4 a partir desta pasta.
# Uso: ./jogar.sh [caminho-da-iso] [argumentos do jogo]
# Coloque a ISO (SCUS-97472) e o save (.ps2, 8 MB) nesta mesma pasta.
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
cd "$ROOT"

find_iso() {
    local f
    for f in "$ROOT"/*.iso "$ROOT"/*.ISO "$ROOT"/*.zip "$ROOT"/*.ZIP; do
        [ -f "$f" ] && { printf '%s\n' "$f"; return 0; }
    done
    return 1
}

iso=""
if [ $# -gt 0 ]; then
    case "${1,,}" in
        *.iso|*.zip) iso=$1; shift ;;
    esac
fi

# Usa o save .ps2 que estiver nesta pasta como cartão de memória do slot 1.
mkdir -p "$ROOT/memcards"
save=""
if [ -f "$ROOT/Mcd001.ps2" ]; then
    save="$ROOT/Mcd001.ps2"
else
    shopt -s nullglob nocaseglob
    for f in "$ROOT"/*.ps2; do
        case "$f" in
            "$ROOT/memcards/"*) continue ;;
        esac
        save="$f"
        break
    done
    shopt -u nullglob nocaseglob
fi
if [ -n "$save" ]; then
    link="$ROOT/memcards/Mcd001.ps2"
    if [ ! -e "$link" ]; then
        ln -s "../$(basename "$save")" "$link"
        echo "==> usando o save: $(basename "$save")"
    fi
fi

runner="$ROOT/build/cmake/ps2xRuntime/ps2EntryRunner"
if [ ! -x "$runner" ]; then
    if [ -z "$iso" ]; then
        iso=$(find_iso || true)
    fi
    if [ -z "$iso" ]; then
        echo "erro: coloque a ISO do jogo (SCUS-97472) nesta pasta ou passe o caminho:"
        echo "  ./jogar.sh /caminho/para/ShadowOfTheColossus.iso"
        exit 1
    fi
    echo "==> primeira execução: preparando o jogo com $(basename "$iso")"
    echo "==> isso pode demorar. Limite de 2 tarefas paralelas."
    PS2X_MEMCARD_DIR="$ROOT/build/setup-memcards" \
        CELOSIA_JOBS=${CELOSIA_JOBS:-2} \
        CELOSIA_MEMCARDS="$ROOT/memcards" \
        ./celosia setup --iso "$iso"
fi

CELOSIA_JOBS=${CELOSIA_JOBS:-2} CELOSIA_MEMCARDS="$ROOT/memcards" ./celosia run "$@"
