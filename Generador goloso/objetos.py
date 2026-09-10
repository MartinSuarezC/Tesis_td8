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


    def agregar_barco(self,barco):
        tiempos = self.calcular_entrada(barco)

        if tiempos is None:
            return False
        info_barco = [
            barco.ID,
            tiempos[0]-self.tiempo_total,
            tiempos[1],
            self.tiempo_total
            ]
        self.barcos.append(barco)
        self.tiempo_barco.append(info_barco)
        self.tiempo_total = tiempos[0]
        self.tiempo_desperdiciado += tiempos[1]
    


class Marea:

    def __init__(self,id,inicio,fin):
        self.ID = id
        self.inicio = inicio
        self.fin = fin


class Puerto:

    def __init__(self,amarras):
        self.amarras_objetivo = amarras
        self.amarras = list()
        self.mareas = list()
        self.amarra_de_menor_coste = 0
        self.amarra_de_mayor_coste = 0