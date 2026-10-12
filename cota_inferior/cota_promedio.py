"""Cota inferior por carga promedio, sin considerar las mareas."""


def calcular_cota(entrada):
    """Devuelve la carga promedio por amarra de ``entrada``.

    La interfaz de todas las cotas recibe un diccionario con ``barcos``
    (pares ``(id, tiempo_servicio)``) y ``cantidad_amarras``.
    """

    barcos = entrada["barcos"]
    cantidad_amarras = entrada["cantidad_amarras"]
    if cantidad_amarras <= 0:
        raise ValueError("La cantidad de amarras debe ser positiva.")

    return sum(float(barco[1]) for barco in barcos) / cantidad_amarras
