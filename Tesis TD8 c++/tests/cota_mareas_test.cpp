#include "../cota_inferior/cota_inferior.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>

namespace
{

void comprobar(bool condicion, const std::string& mensaje)
{
    if (!condicion)
    {
        std::cerr << "FALLO: " << mensaje << '\n';
        std::exit(1);
    }
}

cota_mareas::Tiempo horas(long long valor)
{
    return valor * cota_mareas::UNIDADES_POR_HORA;
}

} // namespace

int main()
{
    using cota_mareas::Tiempo;
    using cota_mareas::Ventana;

    // Regresion del caso que con double puede dar
    // 4.1 - 0.1 == 3.9999999999999996.
    const std::vector<std::tuple<int, double, double>> marea_frontera = {
        {1, 0.1, 4.1},
    };
    const std::vector<Ventana> fusionadas =
        cota_mareas::fusionar_mareas(marea_frontera);
    const std::vector<Tiempo> D = cota_mareas::umbrales(fusionadas);
    const Tiempo servicio_cuatro =
        cota_mareas::horas_a_tiempo_inferior(4.0);

    comprobar(fusionadas.size() == 1,
              "la ventana de frontera debe conservarse");
    comprobar(D.size() == 1 && D[0] >= servicio_cuatro,
              "el tramo [0.1, 4.1] debe alcanzar para cuatro horas");
    comprobar(cota_mareas::avance_minimo(servicio_cuatro, D) == 0,
              "un barco de cuatro horas no debe consumir otra marea");

    // Una entrada con mas precision que la escala se relaja hacia afuera:
    // inicio hacia abajo y fin hacia arriba. Nunca puede crear un avance de
    // mas por cuantizacion.
    const std::vector<Ventana> submicro = cota_mareas::fusionar_mareas({
        {1, 0.1000004, 4.0999996},
    });
    const std::vector<Tiempo> D_submicro =
        cota_mareas::umbrales(submicro);

    comprobar(D_submicro[0] >= servicio_cuatro,
              "la cuantizacion debe ser conservadora");
    comprobar(cota_mareas::avance_minimo(servicio_cuatro, D_submicro) == 0,
              "la cuantizacion no debe sumar una marea");

    // Las mareas pueden tener largos y huecos completamente irregulares.
    const std::vector<Ventana> irregulares = {
        {horas(2), horas(4)},
        {horas(7), horas(20)},
        {horas(21), horas(22)},
        {horas(50), horas(55)},
    };
    const std::vector<Tiempo> D_irregular =
        cota_mareas::umbrales(irregulares);

    comprobar(D_irregular == std::vector<Tiempo>({
                  horas(13), horas(34), horas(48), horas(53)}),
              "los umbrales irregulares deben usar el mejor bloque");
    comprobar(cota_mareas::avance_minimo(horas(14), D_irregular) == 1,
              "un servicio de 14 horas debe avanzar al menos una marea");

    // Prueba integrada: la cota numerica no puede adelantarse por encima del
    // comienzo real de la primera ventana debido al redondeo.
    cota_inferior::EntradaCota entrada;
    entrada.barcos = {{1, 4.0}};
    entrada.cantidad_amarras = 1;
    entrada.mareas = marea_frontera;

    const std::optional<double> cota = cota_mareas::calcular_cota(entrada);

    comprobar(cota.has_value(), "la cota integrada debe existir");
    comprobar(cota.value() <= 0.1,
              "la conversion final debe conservar una cota inferior");

    std::cout << "OK: cota de mareas con aritmetica entera\n";
    return 0;
}
