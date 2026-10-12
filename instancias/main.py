"""Ejecuta experimento, análisis y visualización en un único flujo."""

from argparse import ArgumentParser

from analizador import analizar_archivo
from experimentador import (
    DURACION_MAXIMA_POR_DEFECTO,
    DURACION_MINIMA_POR_DEFECTO,
    ejecutar_experimentos,
    pedir,
    validar_rango_duraciones,
)
from visualizador import visualizar_archivo


def ejecutar_pipeline(
    amarras,
    barcos,
    mareas,
    factor,
    pruebas,
    mostrar=False,
    duracion_minima=DURACION_MINIMA_POR_DEFECTO,
    duracion_maxima=DURACION_MAXIMA_POR_DEFECTO,
):
    """Ejecuta las tres etapas y devuelve las rutas generadas."""

    print("\n========== 1. EXPERIMENTO ==========")
    archivo_resultados = ejecutar_experimentos(
        amarras,
        barcos,
        mareas,
        factor,
        pruebas,
        duracion_minima,
        duracion_maxima,
    )

    print("\n========== 2. ANALISIS ==========")
    archivo_analizado = analizar_archivo(archivo_resultados)

    print("\n========== 3. VISUALIZACION ==========")
    archivo_grafico = visualizar_archivo(
        archivo_analizado,
        mostrar=mostrar,
    )

    print("\n========== PROCESO COMPLETO ==========")
    print(f"Resultados:    {archivo_resultados}")
    print(f"Analisis:      {archivo_analizado}")
    print(f"Visualizacion: {archivo_grafico}")

    return {
        "resultados": archivo_resultados,
        "analisis": archivo_analizado,
        "visualizacion": archivo_grafico,
    }


def main():
    parser = ArgumentParser(
        description=(
            "Genera las instancias, analiza la optimalidad y crea el grafico."
        )
    )
    parser.add_argument("amarras", type=int, nargs="?")
    parser.add_argument("barcos", type=int, nargs="?")
    parser.add_argument("mareas", type=int, nargs="?")
    parser.add_argument("factor", type=float, nargs="?")
    parser.add_argument("duracion_minima", type=int, nargs="?")
    parser.add_argument("duracion_maxima", type=int, nargs="?")
    parser.add_argument("--pruebas", "--instancias", type=int)
    parser.add_argument(
        "--mostrar",
        action="store_true",
        help="abre el grafico al finalizar, además de guardarlo",
    )
    args = parser.parse_args()

    argumentos_originales_completos = all(
        valor is not None
        for valor in (
            args.amarras,
            args.barcos,
            args.mareas,
            args.factor,
            args.pruebas,
        )
    )
    if (
        argumentos_originales_completos
        and args.duracion_minima is None
        and args.duracion_maxima is None
    ):
        args.duracion_minima = DURACION_MINIMA_POR_DEFECTO
        args.duracion_maxima = DURACION_MAXIMA_POR_DEFECTO
    elif (
        argumentos_originales_completos
        and (args.duracion_minima is None or args.duracion_maxima is None)
    ):
        parser.error(
            "Indique ambas duraciones o ninguna para usar el rango predeterminado."
        )

    args.amarras = pedir(
        args.amarras,
        "Cantidad de amarras: ",
        int,
    )
    args.barcos = pedir(
        args.barcos,
        "Cantidad de barcos: ",
        int,
    )
    args.mareas = pedir(
        args.mareas,
        "Cantidad de mareas: ",
        int,
    )
    args.factor = pedir(args.factor, "Factor: ", float)
    args.duracion_minima = pedir(
        args.duracion_minima,
        f"Duración mínima de barco [{DURACION_MINIMA_POR_DEFECTO} h]: ",
        int,
        DURACION_MINIMA_POR_DEFECTO,
    )
    args.duracion_maxima = pedir(
        args.duracion_maxima,
        f"Duración máxima de barco [{DURACION_MAXIMA_POR_DEFECTO} h]: ",
        int,
        DURACION_MAXIMA_POR_DEFECTO,
    )
    try:
        validar_rango_duraciones(args.duracion_minima, args.duracion_maxima)
    except ValueError as error:
        parser.error(str(error))
    args.pruebas = pedir(
        args.pruebas,
        "Cantidad de pruebas: ",
        int,
    )

    ejecutar_pipeline(
        args.amarras,
        args.barcos,
        args.mareas,
        args.factor,
        args.pruebas,
        mostrar=args.mostrar,
        duracion_minima=args.duracion_minima,
        duracion_maxima=args.duracion_maxima,
    )


if __name__ == "__main__":
    main()
