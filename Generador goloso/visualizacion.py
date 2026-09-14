import matplotlib.pyplot as plt



def visualizacion(puerto):

    cantidad_amarras = len(puerto.amarras)

    fig, ax = plt.subplots(
        figsize=(14, max(5, cantidad_amarras * 0.8))
    )

    # --------------------------------------------------
    # MAREAS
    # --------------------------------------------------

    for marea in puerto.mareas:

        ax.axvspan(
            marea.inicio,
            marea.fin,
            color="lightblue",
            alpha=0.20
        )

        ax.text(
            (marea.inicio + marea.fin) / 2,
            cantidad_amarras + 0.6,
            f"Marea {marea.ID}",
            ha="center",
            va="bottom",
            fontsize=8,
            rotation=90
        )

    # --------------------------------------------------
    # AMARRAS Y BARCOS
    # --------------------------------------------------

    for i, amarra in enumerate(puerto.amarras):

        y = i + 1

        for barco, info in zip(
            amarra.barcos,
            amarra.tiempo_barco
        ):

            id_barco = info[0]
            tiempo_en_amarra = info[1]
            tiempo_desperdiciado = info[2]
            hora_entrada = info[3]

            tiempo_servicio = barco.tiempo_servicio

            # --------------------------------------------------
            # COLOR SEGÚN TIEMPO DE SERVICIO
            # --------------------------------------------------

            if tiempo_servicio <= 5:
                color_barco = "gold"

            elif tiempo_servicio <= 10:
                color_barco = "orange"

            else:
                color_barco = "red"

            # --------------------------------------------------
            # TIEMPO DE SERVICIO DEL BARCO
            # --------------------------------------------------

            ax.barh(
                y,
                tiempo_servicio,
                left=hora_entrada,
                height=0.5,
                color=color_barco,
                edgecolor="black"
            )

            # --------------------------------------------------
            # TIEMPO DESPERDICIADO
            # --------------------------------------------------

            if tiempo_desperdiciado > 0:

                inicio_desperdicio = (
                    hora_entrada
                    + tiempo_servicio
                )

                ax.barh(
                    y,
                    tiempo_desperdiciado,
                    left=inicio_desperdicio,
                    height=0.5,
                    color="gray",
                    edgecolor="black",
                    hatch="//"
                )

            # --------------------------------------------------
            # ID DEL BARCO
            # --------------------------------------------------

            centro_barco = (
                hora_entrada
                + tiempo_servicio / 2
            )

            ax.text(
                centro_barco,
                y,
                f"B{id_barco}",
                ha="center",
                va="center",
                fontsize=9,
                fontweight="bold"
            )

    # --------------------------------------------------
    # EJES
    # --------------------------------------------------

    ax.set_yticks(
        range(1, cantidad_amarras + 1)
    )

    ax.set_yticklabels(
        [
            f"Amarra {amarra.ID}"
            for amarra in puerto.amarras
        ]
    )

    ax.set_xlabel("Tiempo")
    ax.set_ylabel("Amarras")

    ax.set_title("Visualización del Puerto")

    ax.grid(
        axis="x",
        linestyle="--",
        alpha=0.35
    )

    plt.tight_layout()

    plt.show()