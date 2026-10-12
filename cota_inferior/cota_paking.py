from pyscipopt import Model, quicksum


def tiempo_maximo_minimo(barcos, cantidad_amarras):
    """
    barcos: dict {barco: tiempo}
    cantidad_amarras: int

    Devuelve el mínimo tiempo máximo posible entre todas las amarras.
    """

    B = list(barcos.keys())
    A = range(1, cantidad_amarras + 1)

    model = Model("asignacion_barcos")

    # Variables binarias:
    # x[i,j] = 1 si el barco i va a la amarra j
    x = {
        (i, j): model.addVar(vtype="B", name=f"x_{i}_{j}")
        for i in B
        for j in A
    }

    # z = carga máxima entre todas las amarras
    z = model.addVar(vtype="C", lb=0, name="z")

    # Cada barco va a exactamente una amarra
    for i in B:
        model.addCons(
            quicksum(x[i, j] for j in A) == 1
        )

    # La carga de cada amarra no puede superar z
    for j in A:
        model.addCons(
            quicksum(barcos[i] * x[i, j] for i in B) <= z
        )

    # Minimizar la máxima carga
    model.setObjective(z, "minimize")

    # Para que SCIP no imprima todo el log
    model.hideOutput()

    # Resolver
    model.optimize()

    # Una solución factible no certifica una cota inferior: sólo el estado
    # optimal prueba que el valor objetivo es el mínimo del modelo relajado.
    if model.getStatus() != "optimal":
        return None

    return model.getObjVal()


def calcular_cota(entrada):
    """Devuelve la cota de packing para la estructura de entrada común.

    ``entrada`` contiene ``barcos`` (pares ``(id, tiempo_servicio)``) y
    ``cantidad_amarras``.

    Devuelve ``None`` si SCIP no demuestra optimalidad. En particular, no se
    usa una solución factible incumbente como si fuera una cota inferior.
    """

    cantidad_amarras = entrada["cantidad_amarras"]
    if cantidad_amarras <= 0:
        raise ValueError("La cantidad de amarras debe ser positiva.")

    barcos = {
        id_barco: float(tiempo_servicio)
        for id_barco, tiempo_servicio in entrada["barcos"]
    }
    return tiempo_maximo_minimo(barcos, cantidad_amarras)
