#ifndef CONSTRUCTOR3_CONSTRUCTOR3_HPP
#define CONSTRUCTOR3_CONSTRUCTOR3_HPP

#include "../solver/constructor_reduccion_amarras.hpp"

#include <cstddef>
#include <tuple>
#include <utility>
#include <vector>

// Configuracion determinista del mecanismo de reparacion. Un retroceso se
// consume solamente cuando una rama fallo y existe otra alternativa para la
// misma decision. El valor cero equivale a una construccion puramente golosa.
struct ConfiguracionConstructor3
{
    std::size_t max_retrocesos = 100000;
};

struct EstadisticasConstructor3
{
    std::size_t decisiones = 0;
    std::size_t alternativas_evaluadas = 0;
    std::size_t retrocesos = 0;
    std::size_t estados_descartados = 0;
    bool limite_agotado = false;
};

// Interfaz compatible con los constructores existentes.
PuertoPtr constructor3(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    DiagnosticoConstruccion* diagnostico = nullptr);

// Variante configurable. La ejecucion sigue siendo determinista: no usa
// aleatoriedad ni depende del orden de un contenedor hash.
PuertoPtr constructor3(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    const ConfiguracionConstructor3& configuracion,
    DiagnosticoConstruccion* diagnostico = nullptr,
    EstadisticasConstructor3* estadisticas = nullptr);

#endif // CONSTRUCTOR3_CONSTRUCTOR3_HPP
