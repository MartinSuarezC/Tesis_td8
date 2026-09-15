class Barco:

    def __init__(self,id,tiempo_servicio):
        self.tiempo_servicio = tiempo_servicio
        self.ID = id
    
class Amarra:

    def __init__(self,id,mareas):
        self.ID = id
        self.barcos = list()
        self.tiempo_barco = list() # una lista de barcos, con el siguiente frormato => [id,tiempo en la amarra, tiempo perdido,hora en la que entro]
        self.tiempo_total = 0 # Va a ser el tiempo en el que el ultimo barco se va de la marea
        self.tiempo_desperdiciado = 0 # Tiempo que un barco esta ocupando la marea inesesariamente (cuando se paso del tiempo pedido por el barco)
        self.mareas = self.setear_mareas(mareas)

    def setear_mareas(self,mareas):
        res = []
        for marea in mareas:
            res.append([marea.inicio,marea.fin])
        return res

    # Pregunta si se puede agregar un barco, devuelve true si hay una marea en la cual pueda salir
    def barco_entra(self,barco):
        tiempos = self.calcular_entrada(barco)

        if tiempos is None:
            return False
        
        return True

    # Pregunta si se puede borrar un barco, devuelve true si ya esta el barco en la amarra
    def barco_sale(self,barco):
        for i in self.barcos:
            if i.ID == barco.ID:
                return True
        return False

    # Calcula cómo quedarían los tiempos si agregamos un barco en una posición
    def calcular_entrada(self, barco, pos=None):
    
        # Si no pasan posición, agrego al final como hacía antes
        if pos is None:
            pos = len(self.barcos)
    
        # Posición inválida
        if pos < 0 or pos > len(self.barcos):
            return None
    
        # Mantengo los tiempos de los barcos anteriores a pos
        tiempo_barco = self.tiempo_barco[:pos]
    
        # Busco desde qué tiempo tengo que empezar a recalcular
        if pos == 0:
            tiempo_total = 0
            tiempo_desperdiciado = 0
    
        else:
            anterior = self.tiempo_barco[pos - 1]
    
            tiempo_total = anterior[3] + anterior[1]
    
            tiempo_desperdiciado = 0
            for info in tiempo_barco:
                tiempo_desperdiciado += info[2]
    
        # El nuevo barco va primero y después todos los que desplazó
        barcos_a_calcular = [barco] + self.barcos[pos:]
    
        for b in barcos_a_calcular:
        
            tiempo_min = b.tiempo_servicio + tiempo_total
            tiempo_tardado = tiempo_min
    
            for inicio, fin in self.mareas:
            
                if inicio <= tiempo_min <= fin:
                    break
                
                if tiempo_min < inicio:
                    tiempo_tardado = inicio
                    break
                
            else:
                return None
    
            desperdicio = tiempo_tardado - tiempo_min
    
            info_barco = [
                b.ID,
                tiempo_tardado - tiempo_total,
                desperdicio,
                tiempo_total
            ]
    
            tiempo_barco.append(info_barco)
    
            tiempo_total = tiempo_tardado
            tiempo_desperdiciado += desperdicio
    
        return tiempo_total, tiempo_desperdiciado, tiempo_barco

    # Calcula como quedarian todos los tiempos si sacamos ese barco
    def calcular_salida(self, barco):

        if not self.barco_sale(barco):
            return None

        # Busco la posición del barco que quiero sacar
        pos = 0

        while self.barcos[pos].ID != barco.ID:
            pos += 1

        # Copio los barcos que van a quedar
        barcos = self.barcos[:pos] + self.barcos[pos + 1:]

        # Copio los tiempos de los barcos ANTERIORES
        tiempo_barco = self.tiempo_barco[:pos]

        # -----------------------------------
        # Estado desde donde empiezo a recalcular
        # -----------------------------------

        if pos == 0:
            # Si saco el primer barco, arranco desde cero
            tiempo_total = 0
            tiempo_desperdiciado = 0

        else:
            # Barco anterior al que saco
            anterior = self.tiempo_barco[pos - 1]

            tiempo_en_amarra = anterior[1]
            hora_entrada = anterior[3]

            # Momento en que salió el barco anterior
            tiempo_total = hora_entrada + tiempo_en_amarra

            # Mantengo el desperdicio de los barcos anteriores
            tiempo_desperdiciado = 0

            for info in tiempo_barco:
                tiempo_desperdiciado += info[2]

        # -----------------------------------
        # Recalculo SOLO desde el barco siguiente
        # -----------------------------------

        for b in self.barcos[pos + 1:]:

            tiempo_min = tiempo_total + b.tiempo_servicio
            tiempo_tardado = tiempo_min

            for inicio, fin in self.mareas:

                if inicio <= tiempo_min <= fin:
                    break

                if tiempo_min < inicio:
                    tiempo_tardado = inicio
                    break

            else:
                return None

            desperdicio = tiempo_tardado - tiempo_min

            info_barco = [
                b.ID,
                tiempo_tardado - tiempo_total,
                desperdicio,
                tiempo_total
            ]

            tiempo_barco.append(info_barco)

            tiempo_total = tiempo_tardado
            tiempo_desperdiciado += desperdicio

        # La respuesta que da es la siguiente barcos: lista de objetos barco; tiempo barco: lista de listas de barcos con su info, como el atributo del objeto amarras
        return barcos, tiempo_total, tiempo_desperdiciado, tiempo_barco

    def borrar_barco(self, barco):
        resultado = self.calcular_salida(barco)

        if resultado is None:
            return False

        barcos, tiempo_total, tiempo_desperdiciado, tiempo_barco = resultado

        self.barcos = barcos
        self.tiempo_total = tiempo_total
        self.tiempo_desperdiciado = tiempo_desperdiciado
        self.tiempo_barco = tiempo_barco

        return True


    def agregar_barco(self, barco, pos=None):

        if pos is None:
            pos = len(self.barcos)

        tiempos = self.calcular_entrada(barco, pos)

        if tiempos is None:
            return False

        tiempo_total, tiempo_desperdiciado, tiempo_barco = tiempos

        self.barcos.insert(pos, barco)

        self.tiempo_total = tiempo_total
        self.tiempo_desperdiciado = tiempo_desperdiciado
        self.tiempo_barco = tiempo_barco

        return True
    

    
class Marea:

    def __init__(self,id,inicio,fin):
        self.ID = id
        self.inicio = inicio
        self.fin = fin


class Puerto:

    def __init__(self, cantidad_amarras, barcos, mareas):

        self.mareas = list()
        self.amarras = list()
        self.barcos = list()

        self.amarra_de_menor_coste = (None, None)
        self.amarra_de_mayor_coste = (None, None)
        
        self.cantidad_barcos_colocados = 0
        self.cantidad_barcos_no_colocados = 0
        
        self.settear_mareas(mareas)
        self.settear_amarras(cantidad_amarras)
        self.settear_barcos(barcos)


    def settear_mareas(self, mareas):

        self.mareas = list()

        for id_marea, inicio, fin in mareas:
            marea = Marea(id_marea, inicio, fin)
            self.mareas.append(marea)

    def settear_amarras(self, cantidad_amarras):

        self.amarras = list()

        for i in range(cantidad_amarras):
            amarra = Amarra(i + 1, self.mareas)
            self.amarras.append(amarra)
        self.actualizar_costes_amarras()

    def settear_barcos(self, barcos):

        self.barcos = list()

        for id_barco, tiempo_servicio in barcos:
            barco = Barco(id_barco, tiempo_servicio)
            self.barcos.append(barco)

        self.cantidad_barcos_colocados = 0
        self.cantidad_barcos_no_colocados = len(self.barcos)

    def actualizar_costes_amarras(self):

        if len(self.amarras) == 0:
            self.amarra_de_menor_coste = (None, None)
            self.amarra_de_mayor_coste = (None, None)
            return

        menor_tiempo_total = self.amarras[0]
        menor_tiempo_desperdiciado = self.amarras[0]

        mayor_tiempo_total = self.amarras[0]
        mayor_tiempo_desperdiciado = self.amarras[0]

        for amarra in self.amarras:

            if amarra.tiempo_total < menor_tiempo_total.tiempo_total:
                menor_tiempo_total = amarra

            if amarra.tiempo_desperdiciado < menor_tiempo_desperdiciado.tiempo_desperdiciado:
                menor_tiempo_desperdiciado = amarra

            if amarra.tiempo_total > mayor_tiempo_total.tiempo_total:
                mayor_tiempo_total = amarra

            if amarra.tiempo_desperdiciado > mayor_tiempo_desperdiciado.tiempo_desperdiciado:
                mayor_tiempo_desperdiciado = amarra

        self.amarra_de_menor_coste = (
            menor_tiempo_total,
            menor_tiempo_desperdiciado
        )

        self.amarra_de_mayor_coste = (
            mayor_tiempo_total,
            mayor_tiempo_desperdiciado
        )

    def agregar_amarra(self):

        id = len(self.amarras) + 1

        nueva_amarra = Amarra(id, self.mareas)

        self.amarras.append(nueva_amarra)

        self.actualizar_costes_amarras()
    
    def borrar_amarra(self, amarra):

        if amarra not in self.amarras:
            return None

        barcos = amarra.barcos.copy()

        self.amarras.remove(amarra)

        # Actualizo los IDs para que vayan de 1 a cantidad de amarras
        for i in range(len(self.amarras)):
            self.amarras[i].ID = i + 1

        # Actualizo cantidad de barcos colocados
        self.cantidad_barcos_colocados = 0

        for a in self.amarras:
            self.cantidad_barcos_colocados += len(a.barcos)

        # Los que no están en ninguna amarra son los no colocados
        self.cantidad_barcos_no_colocados = (
            len(self.barcos) - self.cantidad_barcos_colocados
        )
        self.actualizar_costes_amarras()

        return barcos
    
    def consulta_agregar_barco(self, amarra, barco, pos=None):

        if amarra not in self.amarras:
            return None

        resultado = amarra.calcular_entrada(barco, pos)

        if resultado is None:
            return None

        tiempo_total, tiempo_desperdiciado, _ = resultado

        return tiempo_total, tiempo_desperdiciado
    
    def consulta_borrar_barco(self, amarra, barco):

        if amarra not in self.amarras:
            return None

        resultado = amarra.calcular_salida(barco)

        if resultado is None:
            return None

        _, tiempo_total, tiempo_desperdiciado, _ = resultado

        return tiempo_total, tiempo_desperdiciado
    
    def agregar_barco(self, amarra, barco, pos=None):

        if amarra not in self.amarras:
            return False

        if not amarra.agregar_barco(barco, pos):
            return False

        self.cantidad_barcos_colocados += 1
        self.cantidad_barcos_no_colocados -= 1

        self.actualizar_costes_amarras()

        return True
    
    def borrar_barco(self, amarra, barco):

        if amarra not in self.amarras:
            return False
    
        if not amarra.borrar_barco(barco):
            return False
    
        self.cantidad_barcos_colocados -= 1
        self.cantidad_barcos_no_colocados += 1
    
        self.actualizar_costes_amarras()
    
        return True

    def consulta_relocate(
        self,
        amarra_origen,
        barco,
        amarra_destino,
        pos
    ):

        # Las amarras tienen que pertenecer al puerto
        if (
            amarra_origen not in self.amarras
            or amarra_destino not in self.amarras
        ):
            return None

        # Relocate significa mover entre amarras distintas
        if amarra_origen == amarra_destino:
            return None
        
        # Simulo sacar el barco de la amarra origen

        resultado_origen = self.consulta_borrar_barco(
            amarra_origen,
            barco
        )

        if resultado_origen is None:
            return None

        tiempo_origen, desperdicio_origen = resultado_origen

        # Simulo insertarlo en la amarra destino

        resultado_destino = self.consulta_agregar_barco(
            amarra_destino,
            barco,
            pos
        )

        if resultado_destino is None:
            return None

        tiempo_destino, desperdicio_destino = resultado_destino

        # Calculo como quedaria el puerto

        tiempos = []
        desperdicio_total = 0

        for amarra in self.amarras:

            if amarra == amarra_origen:

                tiempos.append(tiempo_origen)
                desperdicio_total += desperdicio_origen

            elif amarra == amarra_destino:

                tiempos.append(tiempo_destino)
                desperdicio_total += desperdicio_destino

            else:

                tiempos.append(amarra.tiempo_total)
                desperdicio_total += amarra.tiempo_desperdiciado

        # Vector ordenado de mayor a menor
        vector_tiempos = tuple(
            sorted(tiempos, reverse=True)
        )

        tmax = vector_tiempos[0]

        return (
            tmax,
            vector_tiempos,
            desperdicio_total
        )

    def __str__(self):
    
        res = ""
    
        res += "========== PUERTO ==========\n"
        res += f"Cantidad de amarras: {len(self.amarras)}\n"
        res += f"Barcos colocados: {self.cantidad_barcos_colocados}\n"
        res += f"Barcos no colocados: {self.cantidad_barcos_no_colocados}\n"
        res += "\n"
    
        for amarra in self.amarras:
        
            res += f"--- Amarra {amarra.ID} ---\n"
            res += f"Tiempo total: {amarra.tiempo_total}\n"
            res += f"Tiempo desperdiciado: {amarra.tiempo_desperdiciado}\n"
    
            if len(amarra.barcos) == 0:
                res += "Barcos: vacía\n"
    
            else:
                res += "Barcos:\n"
    
                for info in amarra.tiempo_barco:
                
                    id_barco = info[0]
                    tiempo_en_amarra = info[1]
                    tiempo_desperdiciado = info[2]
                    hora_entrada = info[3]
                    hora_salida = hora_entrada + tiempo_en_amarra
    
                    res += (
                        f"  Barco {id_barco} | "
                        f"Entrada: {hora_entrada} | "
                        f"Salida: {hora_salida} | "
                        f"Tiempo en amarra: {tiempo_en_amarra} | "
                        f"Desperdicio: {tiempo_desperdiciado}\n"
                    )
    
            res += "\n"
    
        return res