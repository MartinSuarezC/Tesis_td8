#ifndef CONSTRUCTOR2_SIMULACION_HPP
#define CONSTRUCTOR2_SIMULACION_HPP

#include "evaluacion.hpp"

#include <cstddef>
#include <optional>
#include <vector>

struct AlternativaInsercionConstructor2
{
    AmarraPtr amarra;
    std::size_t posicion = 0;
    EvaluacionConstructor2 evaluacion;
};

struct SimulacionEliminacionConstructor2
{
    PuertoPtr puerto;
    EvaluacionConstructor2 evaluacion;
    int id_amarra_eliminada = 0;
};

// Copia solamente el estado mutable de la solucion. Barcos y mareas son
// compartidos porque el constructor no los modifica.
PuertoPtr clonar_estado_constructor2(const PuertoPtr& puerto);

std::vector<AlternativaInsercionConstructor2> alternativas_insercion(
    const PuertoPtr& puerto,
    const BarcoPtr& barco);

bool reubicar_barcos_balanceado(
    const PuertoPtr& puerto,
    const std::vector<BarcoPtr>& barcos_a_reubicar);

// La simulacion es independiente: nunca modifica puerto. Devuelve nullopt si
// al menos uno de los barcos de la amarra eliminada no puede ser reubicado.
std::optional<SimulacionEliminacionConstructor2> simular_eliminacion(
    const PuertoPtr& puerto,
    std::size_t indice_amarra);

#endif // CONSTRUCTOR2_SIMULACION_HPP
