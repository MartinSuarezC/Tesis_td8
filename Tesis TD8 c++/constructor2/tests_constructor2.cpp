#include "constructor2.hpp"
#include "evaluacion.hpp"
#include "simulacion.hpp"

#include "../solver/constructor_reduccion_amarras.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{

using Barcos = std::vector<std::pair<int, double>>;
using Mareas = std::vector<std::tuple<int, double, double>>;

void comprobar(bool condicion, const std::string& mensaje)
{
    if (!condicion)
    {
        std::cerr << "FALLO: " << mensaje << '\n';
        std::exit(1);
    }
}

Mareas marea_amplia(double fin = 1000.0)
{
    return {{1, 0.0, fin}};
}

std::map<int, int> frecuencias(const PuertoPtr& puerto)
{
    std::map<int, int> resultado;

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        for (const BarcoPtr& barco : amarra->barcos)
        {
            ++resultado[barco->ID];
        }
    }

    return resultado;
}

void comprobar_completa(const PuertoPtr& puerto,
                        const Barcos& barcos,
                        std::size_t amarras)
{
    comprobar(puerto != nullptr, "el constructor debe devolver un puerto");
    comprobar(puerto->amarras.size() == amarras,
              "el resultado debe tener exactamente K amarras");
    comprobar(puerto->cantidad_barcos_colocados
                  == static_cast<int>(barcos.size()),
              "todos los barcos deben figurar como colocados");
    comprobar(puerto->cantidad_barcos_no_colocados == 0,
              "no deben quedar barcos sin colocar");

    const std::map<int, int> apariciones = frecuencias(puerto);
    comprobar(apariciones.size() == barcos.size(),
              "debe haber la misma cantidad de IDs que de barcos");

    for (const std::pair<int, double>& barco : barcos)
    {
        const auto encontrada = apariciones.find(barco.first);
        comprobar(encontrada != apariciones.end() && encontrada->second == 1,
                  "cada barco debe aparecer exactamente una vez");
    }
}

std::string serializar(const PuertoPtr& puerto)
{
    std::ostringstream salida;

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        salida << '[';
        for (const BarcoPtr& barco : amarra->barcos)
        {
            salida << barco->ID << ',';
        }
        salida << "]@" << amarra->tiempo_total << ';';
    }

    return salida.str();
}

double tmax(const PuertoPtr& puerto)
{
    double maximo = 0.0;
    for (const AmarraPtr& amarra : puerto->amarras)
    {
        maximo = std::max(maximo, amarra->tiempo_total);
    }
    return maximo;
}

double desperdicio(const PuertoPtr& puerto)
{
    double total = 0.0;
    for (const AmarraPtr& amarra : puerto->amarras)
    {
        total += amarra->tiempo_desperdiciado;
    }
    return total;
}

void prueba_criterio_lexicografico()
{
    const EvaluacionConstructor2 a{{100.0, 60.0, 55.0, 50.0}, 10.0};
    const EvaluacionConstructor2 b{{80.0, 78.0, 70.0, 65.0}, 20.0};
    comprobar(b < a,
              "el balance debe dominar al desperdicio en la evaluacion");
}

void prueba_n_igual_k()
{
    const Barcos barcos{{1, 9.0}, {2, 7.0}, {3, 5.0}};
    const PuertoPtr puerto = constructor2(barcos, marea_amplia(), 3);
    comprobar_completa(puerto, barcos, 3);

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        comprobar(amarra->barcos.size() == 1,
                  "con K=N debe quedar un barco por amarra");
    }
}

void prueba_k_uno_y_posiciones()
{
    const Barcos barcos{{1, 6.0}, {2, 4.0}};
    const Mareas mareas{{1, 0.0, 5.0}, {2, 10.0, 10.0}};
    const PuertoPtr puerto = constructor2(barcos, mareas, 1);
    comprobar_completa(puerto, barcos, 1);
    comprobar(puerto->amarras[0]->tiempo_total == 10.0,
              "K=1 debe conservar una secuencia factible con mareas");
}

void prueba_inserciones_en_distintas_posiciones()
{
    const Mareas mareas{{1, 0.0, 5.0}, {2, 10.0, 10.0}};

    PuertoPtr corto_pendiente = std::make_shared<Puerto>(
        1, Barcos{{1, 6.0}, {2, 4.0}}, mareas);
    comprobar(corto_pendiente->agregar_barco(
                  corto_pendiente->amarras[0],
                  corto_pendiente->barcos[0]),
              "el barco largo inicial debe ser factible");
    const auto al_principio = alternativas_insercion(
        corto_pendiente, corto_pendiente->barcos[1]);
    comprobar(al_principio.size() == 1 && al_principio[0].posicion == 0,
              "debe probar y aceptar la insercion al principio");

    PuertoPtr largo_pendiente = std::make_shared<Puerto>(
        1, Barcos{{1, 6.0}, {2, 4.0}}, mareas);
    comprobar(largo_pendiente->agregar_barco(
                  largo_pendiente->amarras[0],
                  largo_pendiente->barcos[1]),
              "el barco corto inicial debe ser factible");
    const auto al_final = alternativas_insercion(
        largo_pendiente, largo_pendiente->barcos[0]);
    comprobar(al_final.size() == 1 && al_final[0].posicion == 1,
              "debe probar y aceptar la insercion al final");
}

void prueba_balance_desbalanceado()
{
    const Barcos barcos{{1, 8.0}, {2, 7.0}, {3, 6.0}, {4, 5.0}};
    const PuertoPtr puerto = constructor2(barcos, marea_amplia(), 2);
    comprobar_completa(puerto, barcos, 2);
    const EvaluacionConstructor2 evaluacion = evaluar_balance(puerto);
    comprobar(evaluacion.tiempos == std::vector<double>({13.0, 13.0}),
              "la reduccion debe priorizar dos cargas balanceadas");
}

void prueba_empates_y_determinismo()
{
    const Barcos barcos{{1, 5.0}, {2, 5.0}, {3, 5.0}, {4, 5.0}};
    std::string referencia;

    for (int repeticion = 0; repeticion < 20; ++repeticion)
    {
        const PuertoPtr puerto = constructor2(barcos, marea_amplia(), 2);
        comprobar_completa(puerto, barcos, 2);

        if (repeticion == 0)
        {
            referencia = serializar(puerto);
        }
        else
        {
            comprobar(serializar(puerto) == referencia,
                      "los empates deben resolverse deterministicamente");
        }
    }
}

void prueba_restricciones_de_mareas()
{
    DiagnosticoConstruccion diagnostico;
    const PuertoPtr imposible = constructor2(
        Barcos{{1, 11.0}}, marea_amplia(10.0), 1, &diagnostico);
    comprobar(imposible == nullptr,
              "un barco fuera de todas las mareas debe ser rechazado");
    comprobar(!diagnostico.objetivo_alcanzado,
              "el diagnostico debe registrar el fallo de factibilidad");
}

void prueba_candidata_no_factible_y_fallo_exacto()
{
    const Barcos barcos{{1, 8.0}, {2, 3.0}, {3, 3.0}};
    const Mareas mareas = marea_amplia(10.0);
    PuertoPtr inicial = std::make_shared<Puerto>(3, barcos, mareas);

    for (std::size_t i = 0; i < barcos.size(); ++i)
    {
        comprobar(inicial->agregar_barco(inicial->amarras[i],
                                         inicial->barcos[i]),
                  "la solucion trivial debe ser factible");
    }

    comprobar(!simular_eliminacion(inicial, 0).has_value(),
              "eliminar la amarra del barco de 8 debe ser infactible");
    comprobar(simular_eliminacion(inicial, 1).has_value(),
              "otra candidata de la misma iteracion debe seguir evaluandose");

    const PuertoPtr posible = constructor2(barcos, mareas, 2);
    comprobar_completa(posible, barcos, 2);

    DiagnosticoConstruccion diagnostico;
    const PuertoPtr imposible = constructor2(barcos, mareas, 1, &diagnostico);
    comprobar(imposible == nullptr,
              "no debe devolverse una solucion parcial con mas de K amarras");
    comprobar(!diagnostico.objetivo_alcanzado
                  && diagnostico.amarras_obtenidas == 2,
              "el diagnostico debe informar donde se detuvo la reduccion");
}

void prueba_comparacion_constructor_actual()
{
    const Barcos barcos{{1, 8.0}, {2, 7.0}, {3, 6.0}, {4, 5.0}};
    const Mareas mareas = marea_amplia();
    constexpr int repeticiones = 200;

    PuertoPtr original;
    const auto inicio_original = std::chrono::steady_clock::now();
    for (int i = 0; i < repeticiones; ++i)
    {
        original = constructor_reduccion_amarras(barcos, mareas, 2);
    }
    const auto fin_original = std::chrono::steady_clock::now();

    PuertoPtr nuevo;
    const auto inicio_nuevo = std::chrono::steady_clock::now();
    for (int i = 0; i < repeticiones; ++i)
    {
        nuevo = constructor2(barcos, mareas, 2);
    }
    const auto fin_nuevo = std::chrono::steady_clock::now();

    comprobar(original != nullptr && nuevo != nullptr,
              "ambos constructores deben resolver la comparacion");
    const EvaluacionConstructor2 calidad_original = evaluar_balance(original);
    const EvaluacionConstructor2 calidad_nueva = evaluar_balance(nuevo);
    comprobar(calidad_nueva < calidad_original
                  || calidad_nueva == calidad_original,
              "constructor2 no debe empeorar la calidad de la instancia base");

    const double us_original =
        std::chrono::duration<double, std::micro>(fin_original
                                                  - inicio_original).count()
        / repeticiones;
    const double us_nuevo =
        std::chrono::duration<double, std::micro>(fin_nuevo
                                                  - inicio_nuevo).count()
        / repeticiones;

    std::cout << "COMPARACION_BASE original: Tmax=" << tmax(original)
              << " desperdicio=" << desperdicio(original)
              << " tiempo_us=" << us_original << '\n';
    std::cout << "COMPARACION_BASE constructor2: Tmax=" << tmax(nuevo)
              << " desperdicio=" << desperdicio(nuevo)
              << " tiempo_us=" << us_nuevo << '\n';
}

} // namespace

int main()
{
    prueba_criterio_lexicografico();
    prueba_n_igual_k();
    prueba_k_uno_y_posiciones();
    prueba_inserciones_en_distintas_posiciones();
    prueba_balance_desbalanceado();
    prueba_empates_y_determinismo();
    prueba_restricciones_de_mareas();
    prueba_candidata_no_factible_y_fallo_exacto();
    prueba_comparacion_constructor_actual();

    std::cout << "OK: constructor2 (balance, factibilidad y determinismo)\n";
    return 0;
}
