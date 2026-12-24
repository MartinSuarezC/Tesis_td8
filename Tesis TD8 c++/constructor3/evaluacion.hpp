#ifndef CONSTRUCTOR3_EVALUACION_HPP
#define CONSTRUCTOR3_EVALUACION_HPP

#include "../solver/objetos.hpp"

#include <cstddef>
#include <vector>

// Tupla lexicografica: vector de cargas descendente y, solamente despues,
// desperdicio total. Una evaluacion menor es mejor.
struct EvaluacionConstructor3
{
    std::vector<double> tiempos;
    double desperdicio = 0.0;
};

bool operator<(const EvaluacionConstructor3& izquierda,
               const EvaluacionConstructor3& derecha);
bool operator==(const EvaluacionConstructor3& izquierda,
                const EvaluacionConstructor3& derecha);

struct AlternativaInsercionConstructor3
{
    std::size_t indice_amarra = 0;
    std::size_t posicion = 0;
    EvaluacionConstructor3 evaluacion;
};

struct RegretConstructor3
{
    bool alternativa_unica = false;
    std::vector<double> diferencias_tiempos;
    double diferencia_desperdicio = 0.0;
};

EvaluacionConstructor3 evaluar_solucion_constructor3(const PuertoPtr& puerto);

EvaluacionConstructor3 evaluar_insercion_constructor3(
    const PuertoPtr& puerto,
    std::size_t indice_amarra,
    const ResultadoEntrada& resultado);

std::vector<AlternativaInsercionConstructor3>
alternativas_insercion_constructor3(const PuertoPtr& puerto,
                                    const BarcoPtr& barco);

RegretConstructor3 calcular_regret_constructor3(
    const EvaluacionConstructor3& mejor,
    const EvaluacionConstructor3& segunda);

bool regret_mayor_constructor3(const RegretConstructor3& izquierda,
                               const RegretConstructor3& derecha);

#endif // CONSTRUCTOR3_EVALUACION_HPP
