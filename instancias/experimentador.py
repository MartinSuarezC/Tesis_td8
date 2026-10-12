"""Generación y ejecución de los experimentos."""

import csv
import json
import subprocess
import sys
from copy import deepcopy
from pathlib import Path
from tempfile import TemporaryDirectory
from time import perf_counter


CARPETA_INSTANCIAS = Path(__file__).resolve().parent
RAIZ_PROYECTO = CARPETA_INSTANCIAS.parent
CARPETA_SOLVER = RAIZ_PROYECTO / "solver"
CARPETA_SALIDA = CARPETA_INSTANCIAS / "experimento"
DURACION_MINIMA_POR_DEFECTO = 5
DURACION_MAXIMA_POR_DEFECTO = 24

import sys
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parent.parent / "solver"))

from busqueda_local import busqueda_local
from constructor_reduccion_amarras import constructor_reduccion_amarras
COLUMNAS = [
    "seed",
    "cantidad_barcos",
    "cantidad_amarras",
    "cantidad_mareas",
    "factor",
    "duracion_barco_min",
    "duracion_barco_max",
    "tmin_constructor",
    "tmax_constructor",
    "id_amarra_min_constructor",
    "id_amarra_max_constructor",
    "tmin_relocate",
    "tmax_relocate",
    "id_amarra_min_relocate",
    "id_amarra_max_relocate",
    "tmin_completo",
    "tmax_completo",
    "id_amarra_min_completo",
    "id_amarra_max_completo",
    "desperdicio_constructor",
    "desperdicio_relocate",
    "desperdicio_completo",
    "tiempo_constructor",
    "tiempo_relocate",
    "tiempo_completo",
    "tiempo_resolucion",
    "mejora_relocate",
    "mejora_final",
    "datos_barcos",
    "datos_mareas",
    "puerto_constructor",
    "puerto_relocate",
    "puerto_completo",
    "estado",
    "error",
]


def medir(puerto):
    """Obtiene las métricas utilizadas por el experimento."""

    menor = min(puerto.amarras, key=lambda amarra: amarra.tiempo_total)
    mayor = max(puerto.amarras, key=lambda amarra: amarra.tiempo_total)
    return {
        "tmin": menor.tiempo_total,
        "tmax": mayor.tiempo_total,
        "id_min": menor.ID,
        "id_max": mayor.ID,
        "desperdicio": sum(
            amarra.tiempo_desperdiciado for amarra in puerto.amarras
        ),
    }


def serializar_puerto(puerto):
    """Guarda el estado completo necesario para reconstruir el puerto."""

    datos = {
        "cantidad_barcos_colocados": puerto.cantidad_barcos_colocados,
        "cantidad_barcos_no_colocados": puerto.cantidad_barcos_no_colocados,
        "amarras": [
            {
                "id": amarra.ID,
                "barcos": [barco.ID for barco in amarra.barcos],
                "tiempo_total": amarra.tiempo_total,
                "tiempo_desperdiciado": amarra.tiempo_desperdiciado,
                "tiempo_barco": amarra.tiempo_barco,
            }
            for amarra in puerto.amarras
        ],
    }
    return json.dumps(datos, ensure_ascii=False, separators=(",", ":"))


def mejora(inicial, final):
    return 0.0 if inicial == 0 else (inicial - final) / inicial * 100


def ejecutar_instancia(barcos, mareas, cantidad_amarras):
    """Ejecuta constructor, relocate y relocate + swap."""

    inicio = perf_counter()
    puerto_constructor = constructor_reduccion_amarras(
        barcos,
        mareas,
        cantidad_amarras,
    )
    tiempo_constructor = perf_counter() - inicio
    if puerto_constructor is None:
        raise RuntimeError("El constructor no encontró una solución factible.")

    puerto_relocate = deepcopy(puerto_constructor)
    puerto_completo = deepcopy(puerto_constructor)

    inicio = perf_counter()
    busqueda_local(puerto_relocate, usar_swap=False)
    tiempo_relocate = perf_counter() - inicio

    inicio = perf_counter()
    busqueda_local(puerto_completo, usar_swap=True)
    tiempo_completo = perf_counter() - inicio

    constructor = medir(puerto_constructor)
    relocate = medir(puerto_relocate)
    completo = medir(puerto_completo)

    resultado = {
        "cantidad_barcos": len(barcos),
        "cantidad_amarras": cantidad_amarras,
        "tiempo_constructor": tiempo_constructor,
        "tiempo_relocate": tiempo_relocate,
        "tiempo_completo": tiempo_completo,
        "tiempo_resolucion": tiempo_constructor + tiempo_completo,
        "mejora_relocate": mejora(
            constructor["tmax"],
            relocate["tmax"],
        ),
        "mejora_final": mejora(
            constructor["tmax"],
            completo["tmax"],
        ),
        "datos_barcos": json.dumps(barcos, separators=(",", ":")),
        "datos_mareas": json.dumps(mareas, separators=(",", ":")),
        "puerto_constructor": serializar_puerto(puerto_constructor),
        "puerto_relocate": serializar_puerto(puerto_relocate),
        "puerto_completo": serializar_puerto(puerto_completo),
    }

    for nombre, metricas in (
        ("constructor", constructor),
        ("relocate", relocate),
        ("completo", completo),
    ):
        resultado[f"tmin_{nombre}"] = metricas["tmin"]
        resultado[f"tmax_{nombre}"] = metricas["tmax"]
        resultado[f"id_amarra_min_{nombre}"] = metricas["id_min"]
        resultado[f"id_amarra_max_{nombre}"] = metricas["id_max"]
        resultado[f"desperdicio_{nombre}"] = metricas["desperdicio"]

    return resultado


def obtener_generador():
    fuente = RAIZ_PROYECTO / "generator.cpp"
    ejecutable = RAIZ_PROYECTO / "generator"
    if not ejecutable.exists() or fuente.stat().st_mtime > ejecutable.stat().st_mtime:
        subprocess.run(
            ["g++", str(fuente), "-O2", "-o", str(ejecutable)],
            check=True,
        )
    return ejecutable


def generar_instancia(
    ejecutable,
    amarras,
    barcos,
    mareas,
    factor,
    seed,
    duracion_minima,
    duracion_maxima,
):
    """Ejecuta el generador y devuelve sus datos en memoria."""

    with TemporaryDirectory() as temporal:
        carpeta = Path(temporal)
        subprocess.run(
            [
                str(ejecutable),
                str(amarras),
                str(barcos),
                str(mareas),
                str(factor),
                str(seed),
                str(duracion_minima),
                str(duracion_maxima),
            ],
            cwd=carpeta,
            check=True,
            stdout=subprocess.DEVNULL,
        )

        with open(carpeta / "ships.dat", encoding="utf-8") as archivo:
            cantidad_amarras = int(archivo.readline())
            datos_barcos = [
                tuple(map(int, linea.split())) for linea in archivo
            ]
        with open(carpeta / "tides.dat", encoding="utf-8") as archivo:
            datos_mareas = [
                (int(id_marea), float(inicio), float(fin))
                for id_marea, inicio, fin in map(str.split, archivo)
            ]
    return datos_barcos, datos_mareas, cantidad_amarras


def ruta_nueva(amarras, barcos, pruebas):
    CARPETA_SALIDA.mkdir(parents=True, exist_ok=True)
    base = f"resultado_{amarras}_{barcos}_{pruebas}"
    ruta = CARPETA_SALIDA / f"{base}.dat"
    numero = 2
    while ruta.exists():
        ruta = CARPETA_SALIDA / f"{base}_{numero}.dat"
        numero += 1
    return ruta


def guardar(ruta, fila):
    nuevo = not ruta.exists()
    with open(ruta, "a", encoding="utf-8", newline="") as archivo:
        writer = csv.DictWriter(
            archivo,
            fieldnames=COLUMNAS,
            delimiter="\t",
        )
        if nuevo:
            writer.writeheader()
        writer.writerow(fila)


def ejecutar_experimentos(
    amarras,
    barcos,
    mareas,
    factor,
    pruebas,
    duracion_minima=DURACION_MINIMA_POR_DEFECTO,
    duracion_maxima=DURACION_MAXIMA_POR_DEFECTO,
):
    """Ejecuta todas las seeds y devuelve el archivo generado."""

    validar_rango_duraciones(duracion_minima, duracion_maxima)

    ruta = ruta_nueva(amarras, barcos, pruebas)
    generador = obtener_generador()
    print(f"Resultados: {ruta}")

    for seed in range(1, pruebas + 1):
        print(f"Instancia {seed}/{pruebas}", end=" ... ", flush=True)
        try:
            datos_barcos, datos_mareas, cantidad_amarras = generar_instancia(
                generador,
                amarras,
                barcos,
                mareas,
                factor,
                seed,
                duracion_minima,
                duracion_maxima,
            )
            resultado = ejecutar_instancia(
                datos_barcos,
                datos_mareas,
                cantidad_amarras,
            )
            guardar(
                ruta,
                {
                    "seed": seed,
                    "cantidad_mareas": mareas,
                    "factor": factor,
                    "duracion_barco_min": duracion_minima,
                    "duracion_barco_max": duracion_maxima,
                    "estado": "OK",
                    "error": "",
                    **resultado,
                },
            )
            print(
                f"OK | Tmax {resultado['tmax_constructor']} "
                f"-> {resultado['tmax_completo']}"
            )
        except Exception as error:
            fila = {columna: "" for columna in COLUMNAS}
            fila.update(
                {
                    "seed": seed,
                    "cantidad_barcos": barcos,
                    "cantidad_amarras": amarras,
                    "cantidad_mareas": mareas,
                    "factor": factor,
                    "duracion_barco_min": duracion_minima,
                    "duracion_barco_max": duracion_maxima,
                    "estado": "ERROR",
                    "error": str(error).replace("\n", " "),
                }
            )
            guardar(ruta, fila)
            print(f"ERROR: {error}")

    return ruta


def pedir(valor, mensaje, tipo, predeterminado=None):
    while valor is None:
        try:
            texto = input(mensaje).strip()
            if texto == "" and predeterminado is not None:
                return predeterminado
            valor = tipo(texto)
        except ValueError:
            print("Valor inválido. Intente nuevamente.")
    return valor


def validar_rango_duraciones(duracion_minima, duracion_maxima):
    if duracion_minima <= 0:
        raise ValueError("La duración mínima debe ser positiva.")
    if duracion_maxima < duracion_minima:
        raise ValueError(
            "La duración máxima no puede ser menor que la mínima."
        )
