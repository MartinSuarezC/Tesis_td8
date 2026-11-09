"""Busqueda local para reducir el tiempo maximo de las amarras.

La funcion publica :func:`busqueda_local` parte de un ``Puerto`` factible,
mantiene el orden relativo construido por el algoritmo goloso y aplica dos
vecindarios:

1. ``relocate``: mueve un barco de una amarra critica a otra amarra.
2. ``swap``: intercambia un barco de una amarra critica con uno de otra.

Las soluciones se comparan por el vector de tiempos de las amarras ordenado
de mayor a menor. De esta forma primero se minimiza ``Tmax`` y, en caso de
empate, se intenta bajar la segunda amarra mas cargada, luego la tercera, etc.
El desperdicio total se usa como ultimo criterio de desempate.
"""

from dataclasses import dataclass


@dataclass
class _EstadoAmarra:
    """Estado completo de una amarra despues de simular un movimiento."""

    barcos: list
    tiempo_total: float
    tiempo_desperdiciado: float
    tiempo_barco: list


@dataclass
class _Movimiento:
    """Movimiento factible junto con los dos estados que produce."""

    tipo: str
    amarra_1: object
    amarra_2: object
    estado_1: _EstadoAmarra
    estado_2: _EstadoAmarra
    evaluacion: tuple


def evaluar_solucion(puerto):
    """Devuelve el criterio lexicografico usado por la busqueda.

    El primer componente es el vector de tiempos ordenado de mayor a menor;
    el segundo es el desperdicio total. Una tupla menor representa una mejor
    solucion.
    """

    tiempos = tuple(
        sorted(
            (amarra.tiempo_total for amarra in puerto.amarras),
            reverse=True,
        )
    )
    desperdicio = sum(
        amarra.tiempo_desperdiciado for amarra in puerto.amarras
    )
    return tiempos, desperdicio


def consulta_relocate(
    puerto,
    amarra_origen,
    barco,
    amarra_destino,
    posicion_destino,
):
    """Simula un ``relocate`` sin modificar el puerto.

    Devuelve ``(evaluacion, estado_origen, estado_destino)`` si el movimiento
    es factible, o ``None`` si los argumentos no describen un movimiento
    valido. El orden relativo de los barcos que permanecen en el origen no se
    modifica.
    """

    if (
        amarra_origen not in puerto.amarras
        or amarra_destino not in puerto.amarras
        or amarra_origen is amarra_destino
        or barco not in amarra_origen.barcos
        or posicion_destino < 0
        or posicion_destino > len(amarra_destino.barcos)
    ):
        return None

    salida = amarra_origen.calcular_salida(barco)
    entrada = amarra_destino.calcular_entrada(barco, posicion_destino)

    if salida is None or entrada is None:
        return None

    barcos_origen, total_origen, desperdicio_origen, tiempos_origen = salida
    total_destino, desperdicio_destino, tiempos_destino = entrada

    barcos_destino = amarra_destino.barcos.copy()
    barcos_destino.insert(posicion_destino, barco)

    estado_origen = _EstadoAmarra(
        barcos_origen,
        total_origen,
        desperdicio_origen,
        tiempos_origen,
    )
    estado_destino = _EstadoAmarra(
        barcos_destino,
        total_destino,
        desperdicio_destino,
        tiempos_destino,
    )
    evaluacion = _evaluar_reemplazos(
        puerto,
        {
            amarra_origen: estado_origen,
            amarra_destino: estado_destino,
        },
    )

    return evaluacion, estado_origen, estado_destino


def buscar_mejor_relocate(puerto):
    """Busca la mejor reubicacion estrictamente mejor desde una amarra critica."""

    if len(puerto.amarras) < 2:
        return None

    evaluacion_actual = evaluar_solucion(puerto)
    tmax = evaluacion_actual[0][0]
    mejor_movimiento = None

    for amarra_origen in puerto.amarras:
        if amarra_origen.tiempo_total != tmax:
            continue

        for barco in amarra_origen.barcos:
            for amarra_destino in puerto.amarras:
                if amarra_destino is amarra_origen:
                    continue

                for posicion in range(len(amarra_destino.barcos) + 1):
                    resultado = consulta_relocate(
                        puerto,
                        amarra_origen,
                        barco,
                        amarra_destino,
                        posicion,
                    )
                    if resultado is None:
                        continue

                    evaluacion, estado_origen, estado_destino = resultado
                    if evaluacion >= evaluacion_actual:
                        continue

                    if (
                        mejor_movimiento is None
                        or evaluacion < mejor_movimiento.evaluacion
                    ):
                        mejor_movimiento = _Movimiento(
                            "relocate",
                            amarra_origen,
                            amarra_destino,
                            estado_origen,
                            estado_destino,
                            evaluacion,
                        )

    return mejor_movimiento


def consulta_swap(puerto, amarra_1, barco_1, amarra_2, barco_2):
    """Busca las mejores posiciones para intercambiar dos barcos.

    La consulta no modifica el puerto. Devuelve
    ``(evaluacion, estado_1, estado_2)`` o ``None`` si el intercambio no es
    factible en ninguna combinacion de posiciones.
    """

    if (
        amarra_1 not in puerto.amarras
        or amarra_2 not in puerto.amarras
        or amarra_1 is amarra_2
        or barco_1 not in amarra_1.barcos
        or barco_2 not in amarra_2.barcos
    ):
        return None

    estado_1_sin_barco = _estado_sin_barco(amarra_1, barco_1)
    estado_2_sin_barco = _estado_sin_barco(amarra_2, barco_2)

    if estado_1_sin_barco is None or estado_2_sin_barco is None:
        return None

    mejor_resultado = None

    for posicion_1 in range(len(estado_1_sin_barco.barcos) + 1):
        estado_1 = _insertar_en_estado(
            amarra_1,
            estado_1_sin_barco,
            barco_2,
            posicion_1,
        )
        if estado_1 is None:
            continue

        for posicion_2 in range(len(estado_2_sin_barco.barcos) + 1):
            estado_2 = _insertar_en_estado(
                amarra_2,
                estado_2_sin_barco,
                barco_1,
                posicion_2,
            )
            if estado_2 is None:
                continue

            evaluacion = _evaluar_reemplazos(
                puerto,
                {
                    amarra_1: estado_1,
                    amarra_2: estado_2,
                },
            )

            if mejor_resultado is None or evaluacion < mejor_resultado[0]:
                mejor_resultado = evaluacion, estado_1, estado_2

    return mejor_resultado


def buscar_mejor_swap(puerto):
    """Busca el mejor intercambio estrictamente mejor desde una amarra critica."""

    if len(puerto.amarras) < 2:
        return None

    evaluacion_actual = evaluar_solucion(puerto)
    tmax = evaluacion_actual[0][0]
    mejor_movimiento = None

    for amarra_1 in puerto.amarras:
        if amarra_1.tiempo_total != tmax:
            continue

        for amarra_2 in puerto.amarras:
            if amarra_2 is amarra_1:
                continue

            for barco_1 in amarra_1.barcos:
                for barco_2 in amarra_2.barcos:
                    resultado = consulta_swap(
                        puerto,
                        amarra_1,
                        barco_1,
                        amarra_2,
                        barco_2,
                    )
                    if resultado is None:
                        continue

                    evaluacion, estado_1, estado_2 = resultado
                    if evaluacion >= evaluacion_actual:
                        continue

                    if (
                        mejor_movimiento is None
                        or evaluacion < mejor_movimiento.evaluacion
                    ):
                        mejor_movimiento = _Movimiento(
                            "swap",
                            amarra_1,
                            amarra_2,
                            estado_1,
                            estado_2,
                            evaluacion,
                        )

    return mejor_movimiento


def busqueda_local(puerto, usar_swap=True, max_iteraciones=None):
    """Mejora en el lugar una solucion factible y devuelve el mismo puerto.

    En cada iteracion se aplica el mejor ``relocate`` disponible. Cuando ese
    vecindario se estanca se prueba ``swap``; si un intercambio mejora la
    solucion, la busqueda vuelve a intentar ``relocate``.

    ``max_iteraciones`` puede usarse para limitar la cantidad de movimientos.
    Por defecto no hay limite: la terminacion esta garantizada porque cada
    movimiento aceptado mejora estrictamente la evaluacion lexicografica.
    """

    if puerto is None:
        raise ValueError("La busqueda local necesita un puerto valido.")
    if max_iteraciones is not None and max_iteraciones < 0:
        raise ValueError("max_iteraciones no puede ser negativo.")

    iteraciones = 0

    while max_iteraciones is None or iteraciones < max_iteraciones:
        movimiento = buscar_mejor_relocate(puerto)

        if movimiento is None and usar_swap:
            movimiento = buscar_mejor_swap(puerto)

        if movimiento is None:
            break

        _aplicar_movimiento(puerto, movimiento)
        iteraciones += 1

    return puerto


def _estado_sin_barco(amarra, barco):
    resultado = amarra.calcular_salida(barco)
    if resultado is None:
        return None

    barcos, tiempo_total, desperdicio, tiempo_barco = resultado
    return _EstadoAmarra(
        barcos,
        tiempo_total,
        desperdicio,
        tiempo_barco,
    )


def _insertar_en_estado(amarra_original, estado, barco, posicion):
    """Simula una insercion sobre un estado temporal de una amarra."""

    # No se usa deepcopy: los objetos Barco y las mareas son inmutables para
    # esta busqueda. Solo se copian las listas que el calculo puede reemplazar.
    amarra_temporal = object.__new__(type(amarra_original))
    amarra_temporal.ID = amarra_original.ID
    amarra_temporal.mareas = amarra_original.mareas
    amarra_temporal.barcos = estado.barcos.copy()
    amarra_temporal.tiempo_total = estado.tiempo_total
    amarra_temporal.tiempo_desperdiciado = estado.tiempo_desperdiciado
    amarra_temporal.tiempo_barco = [info.copy() for info in estado.tiempo_barco]

    resultado = amarra_temporal.calcular_entrada(barco, posicion)
    if resultado is None:
        return None

    tiempo_total, desperdicio, tiempo_barco = resultado
    barcos = estado.barcos.copy()
    barcos.insert(posicion, barco)

    return _EstadoAmarra(
        barcos,
        tiempo_total,
        desperdicio,
        tiempo_barco,
    )


def _evaluar_reemplazos(puerto, reemplazos):
    tiempos = []
    desperdicio = 0

    for amarra in puerto.amarras:
        estado = reemplazos.get(amarra)
        if estado is None:
            tiempos.append(amarra.tiempo_total)
            desperdicio += amarra.tiempo_desperdiciado
        else:
            tiempos.append(estado.tiempo_total)
            desperdicio += estado.tiempo_desperdiciado

    return tuple(sorted(tiempos, reverse=True)), desperdicio


def _aplicar_movimiento(puerto, movimiento):
    """Aplica atomicamente los dos estados ya validados por una consulta."""

    _aplicar_estado(movimiento.amarra_1, movimiento.estado_1)
    _aplicar_estado(movimiento.amarra_2, movimiento.estado_2)
    puerto.actualizar_costes_amarras()


def _aplicar_estado(amarra, estado):
    amarra.barcos = estado.barcos.copy()
    amarra.tiempo_total = estado.tiempo_total
    amarra.tiempo_desperdiciado = estado.tiempo_desperdiciado
    amarra.tiempo_barco = [info.copy() for info in estado.tiempo_barco]
