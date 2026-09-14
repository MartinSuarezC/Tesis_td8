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
        asignacion_de_barcos(puerto, barcos_a_reubicar)
    
    return puerto


def seleccionar_amarra_a_borrar(puerto):

    mejor_amarra = None
    mejor_coste = None

    for amarra in puerto.amarras:

        coste_amarra = 0
        se_puede_borrar = True

        # Miro cuánto costaría reubicar cada barco de esta amarra
        for barco in amarra.barcos:

            mejor_desperdicio_barco = None

            for otra_amarra in puerto.amarras:

                # No puedo reubicarlo en la amarra que estoy evaluando borrar
                if otra_amarra == amarra:
                    continue

                resultado = puerto.consulta_agregar_barco(
                    otra_amarra,
                    barco
                )

                # El barco no puede entrar en esta amarra
                if resultado is None:
                    continue

                _, tiempo_desperdiciado_total = resultado

                # Desperdicio nuevo provocado por meter este barco
                desperdicio_barco = (
                    tiempo_desperdiciado_total
                    - otra_amarra.tiempo_desperdiciado
                )

                if (
                    mejor_desperdicio_barco is None
                    or desperdicio_barco < mejor_desperdicio_barco
                ):
                    mejor_desperdicio_barco = desperdicio_barco

            # Si este barco no puede ir a ninguna otra amarra,
            # esta amarra no puede ser eliminada
            if mejor_desperdicio_barco is None:
                se_puede_borrar = False
                break

            coste_amarra += mejor_desperdicio_barco

        if not se_puede_borrar:
            continue

        if (
            mejor_coste is None
            or coste_amarra < mejor_coste
        ):
            mejor_coste = coste_amarra
            mejor_amarra = amarra

    return mejor_amarra


def asignacion_de_barcos(puerto, barcos_a_reubicar):

    barcos_pendientes = barcos_a_reubicar.copy()

    while len(barcos_pendientes) > 0:

        mejor_barco = None
        mejor_amarra = None
        mejor_desperdicio = None

        for barco in barcos_pendientes:

            resultado = mejor_amarra_para_barco(puerto, barco)

            if resultado is None:
                continue

            amarra, tiempo_total, tiempo_desperdiciado = resultado

            if (
                mejor_desperdicio is None
                or tiempo_desperdiciado < mejor_desperdicio
            ):
                mejor_barco = barco
                mejor_amarra = amarra
                mejor_desperdicio = tiempo_desperdiciado

        # Ningún barco pendiente puede ser colocado
        if mejor_barco is None:
            return False

        # Coloco realmente el barco elegido
        if not puerto.agregar_barco(mejor_amarra, mejor_barco):
            return False

        barcos_pendientes.remove(mejor_barco)

    return True


def mejor_amarra_para_barco(puerto, barco):

    mejor_amarra = None
    mejor_tiempo_total = None
    mejor_desperdicio = None

    for amarra in puerto.amarras:

        resultado = puerto.consulta_agregar_barco(amarra, barco)

        # El barco no puede entrar en esta amarra
        if resultado is None:
            continue

        tiempo_total, tiempo_desperdiciado_total = resultado

        # Desperdicio provocado únicamente por el nuevo barco
        desperdicio_barco = (
            tiempo_desperdiciado_total
            - amarra.tiempo_desperdiciado
        )

        if (
            mejor_desperdicio is None
            or desperdicio_barco < mejor_desperdicio
        ):
            mejor_amarra = amarra
            mejor_tiempo_total = tiempo_total
            mejor_desperdicio = desperdicio_barco

    if mejor_amarra is None:
        return None

    return mejor_amarra, mejor_tiempo_total, mejor_desperdicio