"""Ejecuta experimento, análisis y visualización en un único flujo."""

from argparse import ArgumentParser

from analizador import analizar_archivo
from experimentador import ejecutar_experimentos, pedir
from visualizador import visualizar_archivo


def ejecutar_pipeline(
    amarras,
    barcos,
    mareas,
    factor,
    pruebas,
    mostrar=False,
):
    """Ejecuta las tres etapas y devuelve las rutas generadas."""

    print("\n========== 1. EXPERIMENTO ==========")
    archivo_resultados = ejecutar_experimentos(
        amarras,
        barcos,
        mareas,
        factor,
        pruebas,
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
    parser.add_argument("--pruebas", "--instancias", type=int)
    parser.add_argument(
        "--mostrar",
        action="store_true",
        help="abre el grafico al finalizar, además de guardarlo",
    )
    args = parser.parse_args()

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
        args.mostrar,
    )


if __name__ == "__main__":
    main()
