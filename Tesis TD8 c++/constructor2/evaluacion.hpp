#ifndef CONSTRUCTOR2_EVALUACION_HPP
#define CONSTRUCTOR2_EVALUACION_HPP

#include "../solver/objetos.hpp"

#include <vector>

// Criterio completo del constructor2. Una evaluacion menor es mejor:
// primero se compara el vector de tiempos ordenado de mayor a menor y,
// solamente si esos vectores empatan, el desperdicio total.
struct EvaluacionConstructor2
{
    std::vector<double> tiempos;
    double desperdicio = 0.0;
};

bool operator<(const EvaluacionConstructor2& izquierda,
               const EvaluacionConstructor2& derecha);

bool operator==(const EvaluacionConstructor2& izquierda,
                const EvaluacionConstructor2& derecha);

EvaluacionConstructor2 evaluar_balance(const PuertoPtr& puerto);

// Evalua una insercion sin copiar ni modificar el puerto: reemplaza solamente
// el coste de la amarra indicada por el resultado simulado de calcular_entrada.
EvaluacionConstructor2 evaluar_insercion(
    const PuertoPtr& puerto,
    const AmarraPtr& amarra,
    const ResultadoEntrada& resultado);

// Regret lexicografico entre la segunda y la primera alternativa. Se conserva
// el orden de los componentes del criterio: diferencias de tiempos y al final
// diferencia de desperdicio. Un regret mayor identifica una decision mas cara
// de postergar.
struct RegretConstructor2
{
    bool alternativa_unica = false;
    std::vector<double> diferencias_tiempos;
    double diferencia_desperdicio = 0.0;
};

RegretConstructor2 calcular_regret(
    const EvaluacionConstructor2& mejor,
    const EvaluacionConstructor2& segunda);

bool regret_mayor(const RegretConstructor2& izquierda,
                  const RegretConstructor2& derecha);

#endif // CONSTRUCTOR2_EVALUACION_HPP
