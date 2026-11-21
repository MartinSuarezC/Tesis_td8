#include "constructor3.hpp"
#include "evaluacion.hpp"

#include "../constructor2/constructor2.hpp"
#include "../solver/busqueda_local.hpp"
#include "../solver/constructor_reduccion_amarras.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <iomanip>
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
using Reloj = std::chrono::steady_clock;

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

Mareas mareas_de_comparacion()
{
    Mareas mareas;
    for (int i = 0; i < 20; ++i)
    {
        const double inicio = i * 10.0;
        mareas.emplace_back(i + 1, inicio, inicio + 5.0);
    }
    return mareas;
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

bool salida_en_marea(double salida, const Mareas& mareas)
{
    for (const auto& marea : mareas)
    {
        if (std::get<1>(marea) <= salida && salida <= std::get<2>(marea))
        {
            return true;
        }
    }
    return false;
}

void comprobar_mareas(const PuertoPtr& puerto, const Mareas& mareas)
{
    for (const AmarraPtr& amarra : puerto->amarras)
    {
        for (const InfoBarco& info : amarra->tiempo_barco)
        {
            comprobar(salida_en_marea(info.hora_entrada
                                          + info.tiempo_en_amarra,
                                      mareas),
                      "cada barco debe salir dentro de una marea real");
        }
    }
}

void prueba_criterio_lexicografico()
{
    const EvaluacionConstructor3 a{{100.0, 10.0}, 0.0};
    const EvaluacionConstructor3 b{{90.0, 80.0}, 1000.0};
    const EvaluacionConstructor3 c{{90.0, 70.0}, 2000.0};
    comprobar(b < a, "Tmax debe dominar completamente al desperdicio");
    comprobar(c < b, "la segunda carga debe desempatar antes del desperdicio");
}

void prueba_k_uno()
{
    const Barcos barcos{{1, 6.0}, {2, 4.0}};
    const Mareas mareas{{1, 0.0, 5.0}, {2, 10.0, 10.0}};
    const PuertoPtr puerto = constructor3(barcos, mareas, 1);
    comprobar_completa(puerto, barcos, 1);
    comprobar_mareas(puerto, mareas);
}

void prueba_k_igual_n()
{
    const Barcos barcos{{1, 9.0}, {2, 7.0}, {3, 5.0}, {4, 3.0}};
    const PuertoPtr puerto = constructor3(barcos, marea_amplia(), 4);
    comprobar_completa(puerto, barcos, 4);
    for (const AmarraPtr& amarra : puerto->amarras)
    {
        comprobar(amarra->barcos.size() == 1,
                  "con K=N debe quedar un barco por amarra");
    }
}

void prueba_mas_barcos_que_amarras_y_duraciones()
{
    const Barcos barcos{{1, 1.0}, {2, 30.0}, {3, 2.0}, {4, 20.0},
                        {5, 3.0}, {6, 10.0}, {7, 4.0}};
    const PuertoPtr puerto = constructor3(barcos, marea_amplia(), 3);
    comprobar_completa(puerto, barcos, 3);
    const EvaluacionConstructor3 evaluacion =
        evaluar_solucion_constructor3(puerto);
    comprobar(evaluacion.tiempos.front() - evaluacion.tiempos.back() <= 10.0,
              "las duraciones diferentes deben repartirse balanceadamente");
}

void prueba_restricciones_e_insercion_intermedia()
{
    const Mareas mareas{{1, 0.0, 2.0}, {2, 5.0, 6.0},
                        {3, 10.0, 11.0}, {4, 15.0, 16.0}};
    const Barcos barcos{{1, 1.0}, {2, 6.0}, {3, 7.0}};
    PuertoPtr parcial = std::make_shared<Puerto>(1, barcos, mareas);
    comprobar(parcial->agregar_barco(parcial->amarras[0],
                                     parcial->barcos[0]),
              "el primer barco del caso intermedio debe entrar");
    comprobar(parcial->agregar_barco(parcial->amarras[0],
                                     parcial->barcos[1]),
              "el segundo barco del caso intermedio debe entrar");

    const auto alternativas = alternativas_insercion_constructor3(
        parcial, parcial->barcos[2]);
    comprobar(!alternativas.empty(), "debe existir la insercion intermedia");
    for (const AlternativaInsercionConstructor3& alternativa : alternativas)
    {
        comprobar(alternativa.posicion == 1,
                  "la unica posicion factible debe ser intermedia");
    }

    const PuertoPtr completo = constructor3(barcos, mareas, 1);
    comprobar_completa(completo, barcos, 1);
    comprobar_mareas(completo, mareas);
}

void prueba_backtracking_recupera_bloqueo()
{
    const Barcos barcos{{1, 3.0}, {2, 6.0}, {3, 4.0},
                        {4, 8.0}, {5, 1.0}, {6, 4.0}};
    const Mareas mareas{{1, 4.0, 5.0}, {2, 10.0, 11.0},
                        {3, 13.0, 15.0}, {4, 17.0, 19.0},
                        {5, 23.0, 26.0}};

    ConfiguracionConstructor3 goloso;
    goloso.max_retrocesos = 0;
    EstadisticasConstructor3 estadisticas_goloso;
    DiagnosticoConstruccion diagnostico_goloso;
    const PuertoPtr bloqueado = constructor3(
        barcos, mareas, 1, goloso, &diagnostico_goloso,
        &estadisticas_goloso);
    comprobar(bloqueado == nullptr && estadisticas_goloso.limite_agotado,
              "la primera rama debe bloquearse sin permiso para reparar");

    ConfiguracionConstructor3 reparador;
    reparador.max_retrocesos = 100;
    EstadisticasConstructor3 estadisticas;
    const PuertoPtr reparado = constructor3(
        barcos, mareas, 1, reparador, nullptr, &estadisticas);
    comprobar_completa(reparado, barcos, 1);
    comprobar(estadisticas.retrocesos > 0
                  && !estadisticas.limite_agotado,
              "el caso debe resolverse probando alternativas posteriores");
    comprobar_mareas(reparado, mareas);
}

void prueba_instancia_realmente_no_factible()
{
    DiagnosticoConstruccion diagnostico;
    EstadisticasConstructor3 estadisticas;
    const PuertoPtr puerto = constructor3(
        Barcos{{1, 11.0}}, marea_amplia(10.0), 1,
        ConfiguracionConstructor3(), &diagnostico, &estadisticas);
    comprobar(puerto == nullptr, "la instancia imposible debe fallar");
    comprobar(!estadisticas.limite_agotado,
              "el fallo estructural no debe confundirse con el presupuesto");
    comprobar(!diagnostico.objetivo_alcanzado,
              "el mecanismo habitual debe informar el fallo");
}

void prueba_determinismo()
{
    const Barcos barcos{{1, 5.0}, {2, 5.0}, {3, 5.0},
                        {4, 5.0}, {5, 5.0}, {6, 5.0}};
    std::string referencia;
    for (int repeticion = 0; repeticion < 20; ++repeticion)
    {
        const PuertoPtr puerto = constructor3(barcos, marea_amplia(), 3);
        comprobar_completa(puerto, barcos, 3);
        if (repeticion == 0) referencia = serializar(puerto);
        else comprobar(serializar(puerto) == referencia,
                       "la configuracion predeterminada debe ser determinista");
    }
}

struct Metricas
{
    double tmax = 0.0;
    double diferencia = 0.0;
    double desperdicio = 0.0;
};

Metricas medir(const PuertoPtr& puerto)
{
    Metricas metricas;
    double tmin = puerto->amarras.empty()
                      ? 0.0 : puerto->amarras.front()->tiempo_total;
    for (const AmarraPtr& amarra : puerto->amarras)
    {
        metricas.tmax = std::max(metricas.tmax, amarra->tiempo_total);
        tmin = std::min(tmin, amarra->tiempo_total);
        metricas.desperdicio += amarra->tiempo_desperdiciado;
    }
    metricas.diferencia = metricas.tmax - tmin;
    return metricas;
}

struct ResultadoPipeline
{
    Metricas constructor;
    Metricas relocate;
    Metricas completo;
    double tiempo_constructor_ms = 0.0;
    double tiempo_relocate_ms = 0.0;
    double tiempo_swap_ms = 0.0;
    double tiempo_total_ms = 0.0;
};

ResultadoPipeline medir_pipeline(
    const std::function<PuertoPtr()>& construir,
    int repeticiones_constructor)
{
    PuertoPtr puerto;
    const auto inicio_constructor = Reloj::now();
    for (int i = 0; i < repeticiones_constructor; ++i) puerto = construir();
    const auto fin_constructor = Reloj::now();
    comprobar(puerto != nullptr, "el pipeline comparado debe construirse");

    ResultadoPipeline resultado;
    resultado.constructor = medir(puerto);
    resultado.tiempo_constructor_ms =
        std::chrono::duration<double, std::milli>(fin_constructor
                                                  - inicio_constructor).count()
        / repeticiones_constructor;

    PuertoPtr mejorado = clonar_puerto(puerto);
    const auto inicio_relocate = Reloj::now();
    busqueda_local(mejorado, false);
    const auto fin_relocate = Reloj::now();
    resultado.relocate = medir(mejorado);
    resultado.tiempo_relocate_ms =
        std::chrono::duration<double, std::milli>(fin_relocate
                                                  - inicio_relocate).count();

    const auto inicio_swap = Reloj::now();
    busqueda_local(mejorado, true);
    const auto fin_swap = Reloj::now();
    resultado.completo = medir(mejorado);
    resultado.tiempo_swap_ms =
        std::chrono::duration<double, std::milli>(fin_swap
                                                  - inicio_swap).count();
    resultado.tiempo_total_ms = resultado.tiempo_constructor_ms
                                + resultado.tiempo_relocate_ms
                                + resultado.tiempo_swap_ms;
    return resultado;
}

void imprimir_pipeline(const std::string& nombre,
                       const ResultadoPipeline& r)
{
    std::cout << std::fixed << std::setprecision(3)
              << "PIPELINE " << nombre
              << " Tmax=" << r.constructor.tmax
              << " Tmax-Tmin=" << r.constructor.diferencia
              << " desperdicio=" << r.constructor.desperdicio
              << " relocate_Tmax=" << r.relocate.tmax
              << " swap_Tmax=" << r.completo.tmax
              << " constructor_ms=" << r.tiempo_constructor_ms
              << " relocate_ms=" << r.tiempo_relocate_ms
              << " swap_ms=" << r.tiempo_swap_ms
              << " total_ms=" << r.tiempo_total_ms << '\n';
}

void prueba_comparacion_y_pipeline()
{
    const Barcos barcos{{1, 9.0}, {2, 3.0}, {3, 8.0}, {4, 4.0},
                        {5, 7.0}, {6, 5.0}, {7, 6.0}, {8, 2.0},
                        {9, 8.0}, {10, 3.0}};
    const Mareas mareas = mareas_de_comparacion();
    constexpr int k = 3;
    constexpr int repeticiones = 20;

    const ResultadoPipeline original = medir_pipeline(
        [&]() { return constructor_reduccion_amarras(barcos, mareas, k); },
        repeticiones);
    const ResultadoPipeline segundo = medir_pipeline(
        [&]() { return constructor2(barcos, mareas, k); }, repeticiones);
    const ResultadoPipeline tercero = medir_pipeline(
        [&]() { return constructor3(barcos, mareas, k); }, repeticiones);

    comprobar_completa(constructor_reduccion_amarras(barcos, mareas, k),
                       barcos, k);
    comprobar_completa(constructor2(barcos, mareas, k), barcos, k);
    comprobar_completa(constructor3(barcos, mareas, k), barcos, k);
    imprimir_pipeline("original", original);
    imprimir_pipeline("constructor2", segundo);
    imprimir_pipeline("constructor3", tercero);
}

} // namespace

int main()
{
    prueba_criterio_lexicografico();
    prueba_k_uno();
    prueba_k_igual_n();
    prueba_mas_barcos_que_amarras_y_duraciones();
    prueba_restricciones_e_insercion_intermedia();
    prueba_backtracking_recupera_bloqueo();
    prueba_instancia_realmente_no_factible();
    prueba_determinismo();
    prueba_comparacion_y_pipeline();
    std::cout << "OK: constructor3 (factibilidad, backtracking, balance y "
                 "determinismo)\n";
    return 0;
}
