#!/bin/bash
# Genera una instancia y corre el solver.
#
#   ./correr.sh                          -> usa los valores por defecto
#   ./correr.sh 5 20 15 5 123            -> amarras barcos mareas factor seed
#   ./correr.sh 5 20 15 5 123 5 24       -> + duracion minima y maxima de barco
#   ./correr.sh 5 20 15 5 123 5 24 10 12 -> + periodo entre mareas, en horas
#                                           (de inicio a inicio); sin estos dos
#                                           las mareas salen como siempre
#
# ships.dat, tides.dat y visualizacion.svg quedan en esta carpeta y se
# sobrescriben en cada corrida.

set -e

# Trabajo siempre desde la carpeta de este script, sin importar desde donde
# se lo llame: asi los .dat y el SVG caen aca y el solver los encuentra.
cd "$(dirname "$0")"

AMARRAS=${1:-5}
BARCOS=${2:-20}
MAREAS=${3:-15}
FACTOR=${4:-5}
SEED=${5:-123}
BARCO_MIN=${6:-5}
BARCO_MAX=${7:-24}
CONSTRUCTOR=${CONSTRUCTOR:-constructor1}

# El periodo entre mareas es opcional y va de a dos. Si no se pasa ninguno, al
# generador no se le manda nada y la instancia sale igual que siempre.
PERIODO_MIN=${8:-}
PERIODO_MAX=${9:-}

if { [ -n "$PERIODO_MIN" ] && [ -z "$PERIODO_MAX" ]; } ||
   { [ -z "$PERIODO_MIN" ] && [ -n "$PERIODO_MAX" ]; }; then
    echo "Indica los dos valores del periodo entre mareas, o ninguno." >&2
    exit 1
fi

echo "== Compilando =="
# make compila en paralelo y saltea lo que no cambio.
# OPT=1 -> version optimizada (-O2), para medir tiempos.
if [ -n "$OPT" ]; then
    make -j"$(sysctl -n hw.ncpu)" OPT=1
else
    make -j"$(sysctl -n hw.ncpu)"
fi

echo "== Generando instancia =="
if [ -n "$PERIODO_MIN" ]; then
    ./generator "$AMARRAS" "$BARCOS" "$MAREAS" "$FACTOR" "$SEED" \
                "$BARCO_MIN" "$BARCO_MAX" "$PERIODO_MIN" "$PERIODO_MAX"
else
    ./generator "$AMARRAS" "$BARCOS" "$MAREAS" "$FACTOR" "$SEED" \
                "$BARCO_MIN" "$BARCO_MAX"
fi
echo "Barco min: $BARCO_MIN"
echo "Barco max: $BARCO_MAX"

echo "== Corriendo solver =="
./solver/main --constructor "$CONSTRUCTOR"

echo
echo "Listo. Abri visualizacion.svg para ver el resultado."
