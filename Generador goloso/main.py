from constructor_reduccion_amarras import constructor_reduccion_amarras
from visualizacion import visualizacion
from busqueda_local import busqueda_local

def leer_datos(archivo_barcos="ships.dat", archivo_mareas="tides.dat"):

    barcos = []
    mareas = []

    # Leo ships.dat
    with open(archivo_barcos, "r") as archivo:

        # Primera línea = cantidad de amarras
        cant_amarras = int(archivo.readline())

        # Resto = ID barco + tiempo de servicio
        for linea in archivo:
            id_barco, tiempo = linea.split()

            barcos.append(
                (int(id_barco), int(tiempo))
            )

    # Leo tides.dat
    with open(archivo_mareas, "r") as archivo:

        for linea in archivo:
            id_marea, inicio, fin = linea.split()

            mareas.append(
                (int(id_marea),float(inicio), float(fin))
            )

    return barcos, mareas, cant_amarras



if __name__ == "__main__":

    # Leo los archivos
    barcos, mareas, cant_amarras = leer_datos()

    # Ejecuto todo el constructor
    puerto = constructor_reduccion_amarras(
        barcos,
        mareas,
        cant_amarras
    )

    #puerto = busqueda_local(puerto)

    # Muestro el resultado
    visualizacion(puerto)
    print(barcos)