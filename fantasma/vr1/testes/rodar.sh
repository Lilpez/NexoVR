#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
# A juncao de PS VR1 sem console: o agente de verdade, um jogo, uma placa e um Quest de mentira.
# Git Bash do Windows, depois de construir_vr1.sh:  bash vr1/testes/rodar.sh   (a cena do chip so com CHIP_VR1=1 nos dois)
set -euo pipefail
cd "$(dirname "$0")/../.."
T=build/vr1/teste; mkdir -p $T/olhos $T/tela $T/maos $T/centro $T/solta $T/lenta $T/acena $T/chip
"/c/Program Files/LLVM/bin/clang" -target x86_64-linux-gnu -O3 -march=x86-64-v3 -ffast-math -ffreestanding -fPIC -w -c vr1/testes/placa.c -o $T/placa.o
W() { MSYS_NO_PATHCONV=1 timeout 150 wsl -d Ubuntu-24.04 bash -c "$1"; }
W "gcc -std=gnu11 -Wall -Wno-return-type -O2 -DNEXO -fopenmp -Ibuild/vr1 -Ivr1/ghost/ps4/agent -Ivr1/ghost/core vr1/testes/jogo_falso.c $T/placa.o -o $T/jogo -lm -lpthread"
# cada cena na sua rede de mentira, olhos e tela ao mesmo tempo
cena() {
    local c=$1
    W "bash vr1/testes/cena.sh $T $c" || { tail -40 $T/$c/jogo.txt; return 1; }
    grep "ERRO\|AVISO\|JOGO" $T/$c/jogo.txt || true
    # the seat is taken once; again only when the player centres, never for a head pose that jumps and comes back
    local seats=$(grep -c "vr: seat reset" $T/$c/jogo.txt)
    if [ $c = centro ]; then [ $seats -ge 2 ]; else [ $seats = 1 ]; fi || { echo "ERRO: $seats seats in $c"; return 1; }
    [ $c != maos ] || grep -q "head pose jumped" $T/$c/jogo.txt || { echo "ERRO: the jump did not reach the agent"; return 1; }
    # uma imagem a cada 7: basta para conferir e nao enche o disco
    [ $c = chip ] || ffmpeg -y -v error -i $T/$c/v.h264 -vf "select=not(mod(n\,7))" -fps_mode passthrough -frames:v 24 -f rawvideo -pix_fmt yuv420p $T/$c/v.yuv
    python -P vr1/testes/conferir.py $T/$c $c
}
R=0
if [[ " ${CENAS:-olhos tela${CHIP_VR1:+ chip}} " == *" chip "* ]]; then DEPOIS=chip; fi      # a 4K pesa: roda sozinha, depois das outras
P=(); for c in ${CENAS:-olhos tela maos centro solta lenta acena${CHIP_VR1:+ chip}}; do [ $c = chip ] || { cena $c > $T/$c.txt 2>&1 & P+=($!); }; done
for p in ${P[@]+"${P[@]}"}; do wait $p || R=1; done
[ -z "${DEPOIS:-}" ] || cena chip > $T/chip.txt 2>&1 || R=1
for c in ${CENAS:-olhos tela maos centro solta lenta acena${CHIP_VR1:+ chip}}; do cat $T/$c.txt; done
exit $R
