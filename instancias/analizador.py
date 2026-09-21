"""Análisis de optimalidad de cada seed experimental."""

import csv
import json
import re
from pathlib import Path
from math import isclose


CARPETA_SALIDA = Path(__file__).resolve().parent / "analisis"

COLUMNAS = [
    "seed",
    "resultado",
    "promedio_tiempo_barcos_por_amarra",
    "id_marea_promedio",
    "intervalo_marea_promedio",
    "tiempo_objetivo_segun_mareas",
    "id_marea_fin_amarra_mayor",
    "intervalo_marea_fin_amarra_mayor",
    "tiempo_fin_amarra_mayor",
    "diferencia_horas",
    "diferencia_cantidad_mareas",
    "observacion",
]


def marea_objetivo(promedio, mareas):
    """Primera marea que permite una salida desde el promedio ideal."""

    for posicion, (id_marea, inicio, fin) in enumerate(
        sorted(mareas, key=lambda marea: marea[1])
    ):
        if promedio <= fin:
            return {
                "posicion": posicion,
                "id": id_marea,
                "inicio": inicio,
                "fin": fin,
                "tiempo": max(promedio, inicio),
            }
    return None


def marea_del_tmax(tmax, mareas):
    """Marea dentro de la cual termina la amarra más tardía."""

    for posicion, (id_marea, inicio, fin) in enumerate(
        sorted(mareas, key=lambda marea: marea[1])
    ):
        if inicio <= tmax <= fin:
            return {
                "posicion": posicion,
                "id": id_marea,
                "inicio": inicio,
                "fin": fin,
            }
    return None


def intervalo(marea):
    return "" if marea is None else f"[{marea['inicio']}, {marea['fin']}]"


def no_evaluable(seed, motivo):
    fila = {columna: "" for columna in COLUMNAS}
    fila.update(
        {
            "seed": seed,
            "resultado": "NO_EVALUABLE",
            "observacion": motivo,
        }
    )
    return fila


def analizar_fila(fila):
    seed = fila.get("seed", "")
    if fila.get("estado") != "OK":
        return no_evaluable(
            seed,
            fila.get("error") or "La instancia no terminó correctamente.",
        )

    try:
        barcos = json.loads(fila["datos_barcos"])
        mareas = json.loads(fila["datos_mareas"])
        cantidad_amarras = int(fila["cantidad_amarras"])
        tmax = float(fila["tmax_completo"])
    except (KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        return no_evaluable(seed, f"Datos inválidos: {error}")

    if cantidad_amarras <= 0:
        return no_evaluable(seed, "La cantidad de amarras no es positiva.")

    promedio = sum(float(barco[1]) for barco in barcos) / cantidad_amarras
    objetivo = marea_objetivo(promedio, mareas)
    marea_fin = marea_del_tmax(tmax, mareas)
    if objetivo is None or marea_fin is None:
        return no_evaluable(seed, "No se pudo identificar una marea válida.")

    diferencia_mareas = abs(marea_fin["posicion"] - objetivo["posicion"])

    es_optimo = isclose(
        tmax,
        objetivo["tiempo"],
        abs_tol=1e-9,
    )

    return {
        "seed": seed,
        "resultado": (
            "OPTIMO_GARANTIZADO" if es_optimo else "NO_GARANTIZADO"
        ),
        "promedio_tiempo_barcos_por_amarra": promedio,
        "id_marea_promedio": objetivo["id"],
        "intervalo_marea_promedio": intervalo(objetivo),
        "tiempo_objetivo_segun_mareas": objetivo["tiempo"],
        "id_marea_fin_amarra_mayor": marea_fin["id"],
        "intervalo_marea_fin_amarra_mayor": intervalo(marea_fin),
        "tiempo_fin_amarra_mayor": tmax,
        "diferencia_horas": tmax - objetivo["tiempo"],
        "diferencia_cantidad_mareas": diferencia_mareas,
        "observacion": (
            "El Tmax coincide exactamente con la cota."
            if es_optimo
            else "El Tmax no alcanza la cota."
        ),
    }


def ruta_nueva(resultado):
    """Conserva el nombre de la corrida y cambia resultado por analizado."""

    CARPETA_SALIDA.mkdir(parents=True, exist_ok=True)
    nombre = re.sub(r"^resultado_", "analizado_", resultado.stem)
    ruta = CARPETA_SALIDA / f"{nombre}.dat"
    numero = 2
    while ruta.exists():
        ruta = CARPETA_SALIDA / f"{nombre}_{numero}.dat"
        numero += 1
    return ruta


def analizar_archivo(resultado):
    """Analiza todas las seeds y devuelve el archivo generado."""

    resultado = Path(resultado)
    with open(resultado, encoding="utf-8", newline="") as archivo:
        filas = list(csv.DictReader(archivo, delimiter="\t"))

    analisis = [analizar_fila(fila) for fila in filas]
    salida = ruta_nueva(resultado)
    with open(salida, "x", encoding="utf-8", newline="") as archivo:
        writer = csv.DictWriter(
            archivo,
            fieldnames=COLUMNAS,
            delimiter="\t",
        )
        writer.writeheader()
        writer.writerows(analisis)

    conteos = {}
    for fila in analisis:
        estado = fila["resultado"]
        conteos[estado] = conteos.get(estado, 0) + 1
    print(f"Análisis guardado en: {salida}")
    for estado, cantidad in sorted(conteos.items()):
        print(f"{estado}: {cantidad}")
    return salida
