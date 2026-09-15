from copy import deepcopy

from objetos import Puerto


def constructor_reduccion_amarras(barcos, mareas, amarras):

    cantidad_amarras_objetivo = amarras
    """
    mareas_2 = mareas.copy()

    desplazamiento = mareas[-1][2]

    for id_marea, inicio, fin in mareas:

        mareas_2.append(
            (
                id_marea + len(mareas),
                inicio + desplazamiento,
                fin + desplazamiento
            )
        )"""
    # Creo inicialmente una amarra por cada barco
    puerto = Puerto(
        len(barcos),
        barcos,
        mareas
    )

    # Como hay una amarra por barco, asigno directamente
    # barco i -> amarra i
    for i in range(len(puerto.barcos)):

        barco = puerto.barcos[i]
        amarra = puerto.amarras[i]

        if not amarra.agregar_barco(barco):
            return None

    # Actualizo el estado global una sola vez
    puerto.cantidad_barcos_colocados = len(puerto.barcos)
    puerto.cantidad_barcos_no_colocados = 0

    puerto.actualizar_costes_amarras()

    # Voy reduciendo la cantidad de amarras
    while len(puerto.amarras) > cantidad_amarras_objetivo:
    
        # Selecciono qué amarra borrar
        amarra_a_borrar = seleccionar_amarra_a_borrar(puerto)
    
        if amarra_a_borrar is None:
            break
        
        # La borro y recupero sus barcos
        barcos_a_reubicar = puerto.borrar_amarra(amarra_a_borrar)
    
        # Reubico los barcos
        if not asignacion_de_barcos(puerto, barcos_a_reubicar):
            return None
    
    return puerto


def seleccionar_amarra_a_borrar(puerto):

    indice_mejor_amarra = None
    mejor_coste = None

    for indice_amarra in range(len(puerto.amarras)):

        # Cada candidata se evalúa sobre una copia independiente del puerto.
        puerto_simulado = deepcopy(puerto)
        amarra_simulada = puerto_simulado.amarras[indice_amarra]
        barcos_a_reubicar = puerto_simulado.borrar_amarra(amarra_simulada)

        if not asignacion_de_barcos(puerto_simulado, barcos_a_reubicar):
            continue

        coste_amarra = sum(
            amarra.tiempo_desperdiciado
            for amarra in puerto_simulado.amarras
        )

        if (
            mejor_coste is None
            or coste_amarra < mejor_coste
        ):
            mejor_coste = coste_amarra
            indice_mejor_amarra = indice_amarra

    if indice_mejor_amarra is None:
        return None

    return puerto.amarras[indice_mejor_amarra]


def asignacion_de_barcos(puerto, barcos_a_reubicar):

    barcos_pendientes = barcos_a_reubicar.copy()

    while len(barcos_pendientes) > 0:

        mejor_barco = None
        mejor_amarra = None
        mejor_posicion = None
        mayor_regret = None

        for barco in barcos_pendientes:

            alternativas = alternativas_para_barco(puerto, barco)

            # Agregar barcos no puede recuperar una alternativa inexistente.
            if len(alternativas) == 0:
                return False

            mejor_alternativa = alternativas[0]

            if len(alternativas) == 1:
                regret = float("inf")
            else:
                regret = (
                    alternativas[1][3]
                    - mejor_alternativa[3]
                )

            if (
                mayor_regret is None
                or regret > mayor_regret
            ):
                mejor_barco = barco
                mejor_amarra = mejor_alternativa[0]
                mejor_posicion = mejor_alternativa[1]
                mayor_regret = regret

        # Ningún barco pendiente puede ser colocado
        if mejor_barco is None:
            return False

        # Coloco realmente el barco elegido
        if not puerto.agregar_barco(
            mejor_amarra,
            mejor_barco,
            mejor_posicion
        ):
            return False

        barcos_pendientes.remove(mejor_barco)

    return True


def mejor_amarra_para_barco(puerto, barco):

    alternativas = alternativas_para_barco(puerto, barco)

    if len(alternativas) == 0:
        return None

    amarra, posicion, tiempo_total, desperdicio = alternativas[0]

    return amarra, tiempo_total, desperdicio, posicion


def alternativas_para_barco(puerto, barco):

    alternativas = []

    for amarra in puerto.amarras:

        for posicion in range(len(amarra.barcos) + 1):

            resultado = puerto.consulta_agregar_barco(
                amarra,
                barco,
                posicion
            )

            # El barco no puede entrar en esta posición.
            if resultado is None:
                continue

            tiempo_total, tiempo_desperdiciado_total = resultado

            # La inserción puede incluso reducir el desperdicio existente.
            desperdicio_barco = (
                tiempo_desperdiciado_total
                - amarra.tiempo_desperdiciado
            )

            alternativas.append(
                (
                    amarra,
                    posicion,
                    tiempo_total,
                    desperdicio_barco
                )
            )

    # sort es estable: los empates conservan el orden de amarras y posiciones.
    alternativas.sort(key=lambda alternativa: alternativa[3])

    return alternativas
