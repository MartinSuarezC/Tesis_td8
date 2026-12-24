#ifndef CONSTRUCTOR2_CONSTRUCTOR2_HPP
#define CONSTRUCTOR2_CONSTRUCTOR2_HPP

#include "../solver/constructor_reduccion_amarras.hpp"

#include <tuple>
#include <utility>
#include <vector>

// Interfaz compatible con constructor_reduccion_amarras: recibe la misma
// instancia, la cantidad objetivo y el mismo diagnostico opcional.
//
// A diferencia del constructor original, devuelve nullptr si no puede llegar
// exactamente a la cantidad solicitada; nunca devuelve una solucion parcial.
PuertoPtr constructor2(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    DiagnosticoConstruccion* diagnostico = nullptr);

#endif // CONSTRUCTOR2_CONSTRUCTOR2_HPP
