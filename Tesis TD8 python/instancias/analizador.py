"""Análisis de optimalidad de cada seed experimental."""

import csv
import json
import re
import sys
from importlib import import_module
from math import isclose
from pathlib import Path


CARPETA_SALIDA = Path(__file__).resolve().parent / "analisis"
RAIZ_PROYECTO = Path(__file__).resolve().parent.parent
TOLERANCIA = 1e-9
METADATOS = [
    "cantidad_barcos",
    "cantidad_amarras",
    "factor",
    "duracion_barco_min",
    "duracion_barco_max",
    "tiempo_resolucion",
]

# Cambiar sólo esta línea para elegir la cota usada en el análisis.
COTA_SELECCIONADA = "PACKING"

COLUMNAS = [
    "seed",
    "resultado",
    *METADATOS,
    "cota",
    "valor_cota_base",
    "valor_cota_ajustado",
    "id_marea_objetivo",
    "intervalo_marea_objetivo",
    "id_marea_tmax_solucion",
    "intervalo_marea_tmax_solucion",
    "tmax_solucion",
    "brecha_horas",
    "brecha_mareas",
    "observacion",
]


def calcular_cota_seleccionada(entrada):
    """Calcula la cota configurada usando la interfaz común de cotas."""

    if str(RAIZ_PROYECTO) not in sys.path:
        sys.path.insert(0, str(RAIZ_PROYECTO))

    modulos = {
        "PROMEDIO": "cota_inferior.cota_promedio",
        "PACKING": "cota_inferior.cota_paking",
    }
    try:
        modulo = import_module(modulos[COTA_SELECCIONADA])
    except KeyError as error:
        opciones = ", ".join(sorted(modulos))
        raise ValueError(
            f"Cota desconocida: {COTA_SELECCIONADA}. Opciones: {opciones}."
        ) from error

    return modulo.calcular_cota(entrada)


def ajustar_cota_a_mareas(valor_cota, mareas):
    """Primera marea en la que podría finalizar un valor no menor a la cota."""

    for posicion, (id_marea, inicio, fin) in enumerate(
        sorted(mareas, key=lambda marea: marea[1])
    ):
        if valor_cota <= fin:
            return {
                "posicion": posicion,
                "id": id_marea,
                "inicio": inicio,
                "fin": fin,
                "tiempo": max(valor_cota, inicio),
            }
    return None


def marea_del_tmax(tmax, mareas):
    """Marea dentro de la cual termina la amarra más tardía."""

    for posicion, (id_marea, inicio, fin) in enumerate(
        sorted(mareas, key=lambda marea: marea[1])
    ):
        if inicio - TOLERANCIA <= tmax <= fin + TOLERANCIA:
            return {
                "posicion": posicion,
                "id": id_marea,
                "inicio": inicio,
                "fin": fin,
            }
    return None


def intervalo(marea):
    return "" if marea is None else f"[{marea['inicio']}, {marea['fin']}]"


def metadatos_fila(fila):
    """Conserva los parámetros y la métrica de tiempo del experimento."""

    return {campo: fila.get(campo, "") for campo in METADATOS}


def no_evaluable(seed, motivo, **valores):
    fila = {columna: "" for columna in COLUMNAS}
    fila.update(
        {
            "seed": seed,
            "resultado": "NO_EVALUABLE",
            "cota": COTA_SELECCIONADA,
            "observacion": motivo,
            **valores,
        }
    )
    return fila


def analizar_fila(fila):
    seed = fila.get("seed", "")
    metadatos = metadatos_fila(fila)
    if fila.get("estado") != "OK":
        return no_evaluable(
            seed,
            fila.get("error") or "La instancia no terminó correctamente.",
            **metadatos,
        )

    try:
        entrada_cota = {
            "barcos": json.loads(fila["datos_barcos"]),
            "cantidad_amarras": int(fila["cantidad_amarras"]),
        }
        mareas = json.loads(fila["datos_mareas"])
        tmax = float(fila["tmax_completo"])
    except (KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        return no_evaluable(seed, f"Datos inválidos: {error}", **metadatos)

    try:
        valor_base = calcular_cota_seleccionada(entrada_cota)
    except Exception as error:
        return no_evaluable(
            seed,
            f"No se pudo calcular la cota: {error}",
            **metadatos,
        )
    if valor_base is None:
        return no_evaluable(
            seed,
            "La cota seleccionada no quedó demostrada por el solver.",
            **metadatos,
        )

    objetivo = ajustar_cota_a_mareas(valor_base, mareas)
    marea_fin = marea_del_tmax(tmax, mareas)
    if objetivo is None or marea_fin is None:
        return no_evaluable(
            seed,
            "No se pudo identificar una marea válida.",
            **metadatos,
        )

    brecha_horas = tmax - objetivo["tiempo"]
    brecha_mareas = marea_fin["posicion"] - objetivo["posicion"]
    valores = {
        **metadatos,
        "cota": COTA_SELECCIONADA,
        "valor_cota_base": valor_base,
        "valor_cota_ajustado": objetivo["tiempo"],
        "id_marea_objetivo": objetivo["id"],
        "intervalo_marea_objetivo": intervalo(objetivo),
        "id_marea_tmax_solucion": marea_fin["id"],
        "intervalo_marea_tmax_solucion": intervalo(marea_fin),
        "tmax_solucion": tmax,
        "brecha_horas": brecha_horas,
        "brecha_mareas": brecha_mareas,
    }
    if brecha_horas < -TOLERANCIA or brecha_mareas < 0:
        return no_evaluable(
            seed,
            "El Tmax es menor que la cota demostrada; los datos son inconsistentes.",
            **valores,
        )

    es_optimo = isclose(tmax, objetivo["tiempo"], abs_tol=TOLERANCIA)
    return {
        "seed": seed,
        "resultado": "OPTIMO_GARANTIZADO" if es_optimo else "NO_GARANTIZADO",
        **valores,
        "observacion": (
            "El Tmax coincide con la cota ajustada dentro de la tolerancia numérica."
            if es_optimo
            else "El Tmax supera la cota ajustada."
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
