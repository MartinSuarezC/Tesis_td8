"""Creación del resumen gráfico de una corrida analizada."""

import csv
import math
import re
from collections import Counter
from pathlib import Path
from statistics import mean, pstdev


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


def formato_numero(valor):
    numero_valor = numero(valor)
    return "N/D" if numero_valor is None else f"{numero_valor:g}"


def valor_metadato(filas, campo):
    for fila in filas:
        valor = fila.get(campo)
        if valor not in (None, ""):
            return valor
    return None


def titulo_desde_metadatos(filas):
    """Construye el encabezado sólo con datos conservados por el pipeline."""

    cota = valor_metadato(filas, "cota")
    cota = "N/D" if cota is None else str(cota).capitalize()
    cantidad_barcos = formato_numero(valor_metadato(filas, "cantidad_barcos"))
    cantidad_amarras = formato_numero(valor_metadato(filas, "cantidad_amarras"))
    factor = formato_numero(valor_metadato(filas, "factor"))
    minimo = formato_numero(valor_metadato(filas, "duracion_barco_min"))
    maximo = formato_numero(valor_metadato(filas, "duracion_barco_max"))
    return (
        f"Cota: {cota} | {cantidad_barcos} barcos | "
        f"{cantidad_amarras} amarras | Factor: {factor} | "
        f"Barcos: {minimo}–{maximo} h"
    )


def ruta_nueva(analisis):
    CARPETA_SALIDA.mkdir(parents=True, exist_ok=True)
    nombre = re.sub(r"^analizado_", "grafico_", analisis.stem)
    ruta = CARPETA_SALIDA / f"{nombre}.png"
    contador = 2
    while ruta.exists():
        ruta = CARPETA_SALIDA / f"{nombre}_{contador}.png"
        contador += 1
    return ruta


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
    estados = Counter(fila.get("resultado", "NO_EVALUABLE") for fila in filas)
    brechas = []
    tiempos = []
    for fila in filas:
        seed = numero(fila.get("seed"), int)
        diferencia = numero(fila.get("brecha_horas"))
        mareas = numero(fila.get("brecha_mareas"), int)
        if (
            fila.get("resultado") != "NO_EVALUABLE"
            and seed is not None
            and diferencia is not None
        ):
            brechas.append(
                {
                    "seed": seed,
                    "diferencia": diferencia,
                    "mareas": mareas,
                }
            )

        tiempo = numero(fila.get("tiempo_resolucion"))
        if tiempo is not None and tiempo >= 0:
            tiempos.append(tiempo)
    return estados, brechas, tiempos


def grafico_estados(ax, estados):
    orden = [estado for estado in COLORES if estados.get(estado, 0)]
    if not orden:
        sin_datos(ax, "Sin resultados para mostrar")
        return

    valores = [estados[estado] for estado in orden]
    total = sum(valores)

    def porcentaje_y_cantidad(porcentaje):
        cantidad = round(porcentaje * total / 100)
        return f"{porcentaje:.1f}%\n({cantidad})"

    ax.pie(
        valores,
        labels=[ETIQUETAS[estado] for estado in orden],
        colors=[COLORES[estado] for estado in orden],
        autopct=porcentaje_y_cantidad,
        startangle=90,
        wedgeprops={"width": 0.48, "edgecolor": "white"},
        textprops={"fontsize": 10},
    )
    ax.text(
        0,
        0,
        f"{total}\ninstancias",
        ha="center",
        va="center",
        fontsize=15,
        fontweight="bold",
    )
    ax.set_title("Calidad de la solución", fontweight="bold")


def cantidad_bins(valores):
    return min(20, max(1, math.ceil(math.sqrt(len(valores)))))


def grafico_horas(ax, brechas):
    diferencias = [fila["diferencia"] for fila in brechas]
    ax.set_title("Diferencia horaria respecto de la cota", fontweight="bold")
    if not diferencias:
        sin_datos(ax, "Sin brechas horarias evaluables")
        return

    ax.hist(
        diferencias,
        bins=cantidad_bins(diferencias),
        color="#3867d6",
        edgecolor="white",
        alpha=0.88,
    )
    promedio = mean(diferencias)
    ax.axvline(promedio, color="#e28b2d", linestyle="--", linewidth=2)
    ax.text(
        0.98,
        0.95,
        f"Promedio: {promedio:.2f} h",
        transform=ax.transAxes,
        ha="right",
        va="top",
        fontsize=10,
        color="#9a5d1e",
    )
    ax.set_xlabel("Tmax − cota ajustada (horas)")
    ax.set_ylabel("Cantidad de instancias")


def grafico_mareas(ax, brechas):
    conteos = Counter(
        fila["mareas"] for fila in brechas if fila["mareas"] is not None
    )
    ax.set_title("Diferencia en cantidad de mareas", fontweight="bold")
    if not conteos:
        sin_datos(ax, "Sin brechas entre mareas evaluables")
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
    ax.set_ylabel("Cantidad de instancias")


def formato_tiempo(segundos):
    if segundos >= 60:
        return f"{segundos / 60:.2f} min"
    return f"{segundos:.2f} s"


def grafico_tiempos(ax, tiempos):
    ax.set_title("Tiempo de ejecución por instancia", fontweight="bold")
    if not tiempos:
        sin_datos(ax, "Sin tiempos de resolución disponibles")
        return

    divisor = 60 if max(tiempos) >= 60 else 1
    unidad = "minutos" if divisor == 60 else "segundos"
    valores = [tiempo / divisor for tiempo in tiempos]
    minimo = min(tiempos)
    promedio = mean(tiempos)
    maximo = max(tiempos)
    dispersion = pstdev(tiempos)

    ax.hist(
        valores,
        bins=cantidad_bins(valores),
        color="#7a5af8",
        edgecolor="white",
        alpha=0.88,
    )
    ax.axvline(promedio / divisor, color="#344054", linestyle="--", linewidth=2)
    ax.text(
        0.98,
        0.95,
        "\n".join(
            (
                f"Mín.: {formato_tiempo(minimo)}",
                f"Prom.: {formato_tiempo(promedio)}",
                f"Máx.: {formato_tiempo(maximo)}",
                f"Desv. estándar: {formato_tiempo(dispersion)}",
            )
        ),
        transform=ax.transAxes,
        ha="right",
        va="top",
        fontsize=9,
        color="#344054",
    )
    ax.set_xlabel(f"Tiempo de resolución ({unidad})")
    ax.set_ylabel("Cantidad de instancias")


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

    estados, brechas, tiempos = preparar_datos(filas)
    plt.style.use("seaborn-v0_8-whitegrid")
    figura, ejes = plt.subplots(2, 2, figsize=(15, 10))
    figura.patch.set_facecolor("#f8fafc")
    for ax in ejes.flat:
        ax.set_facecolor("white")

    grafico_estados(ejes[0, 0], estados)
    grafico_horas(ejes[0, 1], brechas)
    grafico_mareas(ejes[1, 0], brechas)
    grafico_tiempos(ejes[1, 1], tiempos)

    figura.suptitle(
        titulo_desde_metadatos(filas),
        fontsize=16,
        fontweight="bold",
        y=0.98,
    )
    figura.tight_layout(rect=(0, 0, 1, 0.94), h_pad=2.4, w_pad=2.0)

    salida = ruta_nueva(analisis)
    figura.savefig(salida, dpi=180, bbox_inches="tight")
    if mostrar:
        plt.show()
    else:
        plt.close(figura)
    print(f"Gráfico guardado en: {salida}")
    return salida
