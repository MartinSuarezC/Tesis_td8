"""Creación del resumen gráfico de una corrida analizada."""

import csv
import math
import re
from collections import Counter
from pathlib import Path


CARPETA_SALIDA = Path(__file__).resolve().parent / "visualizacion"

COLORES = {
    "OPTIMO_GARANTIZADO": "#2e9d57",
    "NO_GARANTIZADO": "#e28b2d",
    "NO_EVALUABLE": "#8c96a3",
}

ETIQUETAS = {
    "OPTIMO_GARANTIZADO": "Óptimo garantizado",
    "NO_GARANTIZADO": "No garantizado",
    "NO_EVALUABLE": "No evaluable",
}


def numero(valor, tipo=float):
    if valor in (None, ""):
        return None
    try:
        return tipo(float(valor))
    except ValueError:
        return None


def ruta_nueva(analisis):
    CARPETA_SALIDA.mkdir(parents=True, exist_ok=True)
    nombre = re.sub(r"^analizado_", "grafico_", analisis.stem)
    ruta = CARPETA_SALIDA / f"{nombre}.png"
    contador = 2
    while ruta.exists():
        ruta = CARPETA_SALIDA / f"{nombre}_{contador}.png"
        contador += 1
    return ruta


def titulo_desde_nombre(analisis, cantidad):
    coincidencia = re.match(
        r"analizado_(\d+)_(\d+)_(\d+)",
        analisis.stem,
    )
    if not coincidencia:
        return f"Resultados de {cantidad} pruebas"
    amarras, barcos, pruebas = coincidencia.groups()
    return f"Resultados: {amarras} amarras · {barcos} barcos · {pruebas} pruebas"


def sin_datos(ax, mensaje):
    ax.text(
        0.5,
        0.5,
        mensaje,
        ha="center",
        va="center",
        transform=ax.transAxes,
        color="#667085",
    )
    ax.set_xticks([])
    ax.set_yticks([])


def preparar_datos(filas):
    estados = Counter(fila["resultado"] for fila in filas)
    datos = []
    for fila in filas:
        seed = numero(fila.get("seed"), int)
        diferencia = numero(fila.get("diferencia_horas"))
        mareas = numero(fila.get("diferencia_cantidad_mareas"), int)
        if seed is not None and diferencia is not None:
            datos.append(
                {
                    "seed": seed,
                    "diferencia": diferencia,
                    "mareas": mareas,
                }
            )
    return estados, datos


def grafico_estados(ax, estados):
    orden = [estado for estado in COLORES if estados.get(estado, 0)]
    if not orden:
        sin_datos(ax, "Sin estados para mostrar")
        return

    valores = [estados[estado] for estado in orden]
    ax.pie(
        valores,
        labels=[ETIQUETAS[estado] for estado in orden],
        colors=[COLORES[estado] for estado in orden],
        autopct=lambda porcentaje: f"{porcentaje:.1f}%",
        startangle=90,
        wedgeprops={"width": 0.48, "edgecolor": "white"},
        textprops={"fontsize": 10},
    )
    ax.text(
        0,
        0,
        f"{sum(valores)}\nseeds",
        ha="center",
        va="center",
        fontsize=15,
        fontweight="bold",
    )
    ax.set_title("Resultado del criterio de optimalidad", fontweight="bold")


def grafico_horas(ax, datos):
    diferencias = [fila["diferencia"] for fila in datos]
    if not diferencias:
        sin_datos(ax, "Sin diferencias horarias")
        return

    bins = min(20, max(5, round(math.sqrt(len(diferencias)))))
    ax.hist(
        diferencias,
        bins=bins,
        color="#3867d6",
        edgecolor="white",
        alpha=0.88,
    )
    ax.axvline(
        0,
        color="#2e9d57",
        linewidth=2,
        label="Sin diferencia horaria",
    )
    promedio = sum(diferencias) / len(diferencias)
    ax.axvline(
        promedio,
        color="#e28b2d",
        linestyle="--",
        linewidth=2,
        label=f"Promedio: {promedio:.2f} h",
    )
    ax.legend(frameon=True, fontsize=9)
    ax.set_xlabel("Horas entre la cota y el Tmax")
    ax.set_ylabel("Cantidad de seeds")
    ax.set_title("Distribución de la brecha en horas", fontweight="bold")


def grafico_mareas(ax, datos):
    conteos = Counter(
        fila["mareas"] for fila in datos if fila["mareas"] is not None
    )
    if not conteos:
        sin_datos(ax, "Sin diferencias entre mareas")
        return

    distancias = sorted(conteos)
    cantidades = [conteos[distancia] for distancia in distancias]
    etiquetas = []
    for distancia in distancias:
        if distancia == 0:
            etiquetas.append("Misma\nmarea")
        elif distancia == 1:
            etiquetas.append("1 marea\ndespués")
        else:
            etiquetas.append(f"{distancia} mareas\ndespués")

    posiciones = range(len(distancias))
    barras = ax.bar(
        posiciones,
        cantidades,
        color=[
            "#2e9d57" if distancia == 0 else "#e28b2d"
            for distancia in distancias
        ],
        width=0.65,
    )
    total = sum(cantidades)
    ax.bar_label(
        barras,
        labels=[
            f"{cantidad}\n({cantidad / total * 100:.1f}%)"
            for cantidad in cantidades
        ],
        padding=4,
        fontsize=9,
    )
    ax.set_xticks(list(posiciones), etiquetas)
    ax.set_ylabel("Cantidad de seeds")
    ax.set_title("¿Cuántas mareas después terminó?", fontweight="bold")


def grafico_peores(ax, datos):
    peores = sorted(
        datos,
        key=lambda fila: fila["diferencia"],
        reverse=True,
    )[:10]
    peores.reverse()
    if not peores:
        sin_datos(ax, "Sin seeds evaluables")
        return

    valores = [fila["diferencia"] for fila in peores]
    barras = ax.barh(
        [f"Seed {fila['seed']}" for fila in peores],
        valores,
        color="#e28b2d",
        height=0.68,
    )
    ax.bar_label(
        barras,
        labels=[f"{valor:.2f} h" for valor in valores],
        padding=4,
        fontsize=9,
    )
    ax.set_xlim(0, max(1, max(valores) * 1.18))
    ax.set_xlabel("Horas por encima de la cota")
    ax.grid(axis="y", visible=False)
    ax.set_title("10 seeds con mayor diferencia", fontweight="bold")


def visualizar_archivo(analisis, mostrar=False):
    """Crea el PNG de un análisis y devuelve su ruta."""

    import matplotlib

    if not mostrar:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    analisis = Path(analisis)
    with open(analisis, encoding="utf-8", newline="") as archivo:
        filas = list(csv.DictReader(archivo, delimiter="\t"))
    if not filas:
        raise ValueError("El archivo analizado no contiene filas.")

    estados, datos = preparar_datos(filas)
    plt.style.use("seaborn-v0_8-whitegrid")
    figura, ejes = plt.subplots(2, 2, figsize=(15, 10))
    figura.patch.set_facecolor("#f8fafc")
    for ax in ejes.flat:
        ax.set_facecolor("white")

    grafico_estados(ejes[0, 0], estados)
    grafico_horas(ejes[0, 1], datos)
    grafico_mareas(ejes[1, 0], datos)
    grafico_peores(ejes[1, 1], datos)

    figura.suptitle(
        titulo_desde_nombre(analisis, len(filas)),
        fontsize=18,
        fontweight="bold",
        y=0.98,
    )
    figura.text(
        0.5,
        0.02,
        "Óptimo garantizado cuando el Tmax termina en la misma marea "
        "que la cota ideal.",
        ha="center",
        fontsize=10,
        color="#475467",
    )
    figura.tight_layout(rect=(0, 0.045, 1, 0.95), h_pad=2.4, w_pad=2.0)

    salida = ruta_nueva(analisis)
    figura.savefig(salida, dpi=180, bbox_inches="tight")
    if mostrar:
        plt.show()
    else:
        plt.close(figura)
    print(f"Gráfico guardado en: {salida}")
    return salida
