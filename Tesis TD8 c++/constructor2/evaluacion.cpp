#include "evaluacion.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace
{

double suma_compensada(const std::vector<double>& valores)
{
    double suma = 0.0;
    double compensacion = 0.0;

    for (double valor : valores)
    {
        const double siguiente = suma + valor;

        if (std::fabs(suma) >= std::fabs(valor))
        {
            compensacion += (suma - siguiente) + valor;
        }
        else
        {
            compensacion += (valor - siguiente) + suma;
        }

        suma = siguiente;
    }

    return suma + compensacion;
}

int comparar_vectores(const std::vector<double>& izquierda,
                      const std::vector<double>& derecha)
{
    const std::size_t cantidad = std::min(izquierda.size(), derecha.size());

    for (std::size_t i = 0; i < cantidad; ++i)
    {
        if (izquierda[i] < derecha[i])
        {
            return -1;
        }

        if (izquierda[i] > derecha[i])
        {
            return 1;
        }
    }

    if (izquierda.size() < derecha.size())
    {
        return -1;
    }

    if (izquierda.size() > derecha.size())
    {
        return 1;
    }

    return 0;
}

EvaluacionConstructor2 evaluar_costes(
    const std::vector<double>& tiempos,
    const std::vector<double>& desperdicios)
{
    EvaluacionConstructor2 evaluacion;
    evaluacion.tiempos = tiempos;
    std::sort(evaluacion.tiempos.begin(),
              evaluacion.tiempos.end(),
              std::greater<double>());
    evaluacion.desperdicio = suma_compensada(desperdicios);
    return evaluacion;
}

} // namespace

bool operator<(const EvaluacionConstructor2& izquierda,
               const EvaluacionConstructor2& derecha)
{
    const int comparacion = comparar_vectores(izquierda.tiempos,
                                              derecha.tiempos);

    if (comparacion != 0)
    {
        return comparacion < 0;
    }

    return izquierda.desperdicio < derecha.desperdicio;
}

bool operator==(const EvaluacionConstructor2& izquierda,
                const EvaluacionConstructor2& derecha)
{
    return izquierda.tiempos == derecha.tiempos
           && izquierda.desperdicio == derecha.desperdicio;
}

EvaluacionConstructor2 evaluar_balance(const PuertoPtr& puerto)
{
    std::vector<double> tiempos;
    std::vector<double> desperdicios;
    tiempos.reserve(puerto->amarras.size());
    desperdicios.reserve(puerto->amarras.size());

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        tiempos.push_back(amarra->tiempo_total);
        desperdicios.push_back(amarra->tiempo_desperdiciado);
    }

    return evaluar_costes(tiempos, desperdicios);
}

EvaluacionConstructor2 evaluar_insercion(
    const PuertoPtr& puerto,
    const AmarraPtr& amarra_reemplazada,
    const ResultadoEntrada& resultado)
{
    std::vector<double> tiempos;
    std::vector<double> desperdicios;
    tiempos.reserve(puerto->amarras.size());
    desperdicios.reserve(puerto->amarras.size());

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        if (amarra == amarra_reemplazada)
        {
            tiempos.push_back(resultado.tiempo_total);
            desperdicios.push_back(resultado.tiempo_desperdiciado);
        }
        else
        {
            tiempos.push_back(amarra->tiempo_total);
            desperdicios.push_back(amarra->tiempo_desperdiciado);
        }
    }

    return evaluar_costes(tiempos, desperdicios);
}

RegretConstructor2 calcular_regret(
    const EvaluacionConstructor2& mejor,
    const EvaluacionConstructor2& segunda)
{
    RegretConstructor2 regret;
    const std::size_t cantidad = std::min(mejor.tiempos.size(),
                                          segunda.tiempos.size());
    regret.diferencias_tiempos.reserve(cantidad);

    for (std::size_t i = 0; i < cantidad; ++i)
    {
        regret.diferencias_tiempos.push_back(segunda.tiempos[i]
                                             - mejor.tiempos[i]);
    }

    regret.diferencia_desperdicio = segunda.desperdicio
                                    - mejor.desperdicio;
    return regret;
}

bool regret_mayor(const RegretConstructor2& izquierda,
                  const RegretConstructor2& derecha)
{
    if (izquierda.alternativa_unica != derecha.alternativa_unica)
    {
        return izquierda.alternativa_unica;
    }

    const int comparacion = comparar_vectores(
        izquierda.diferencias_tiempos,
        derecha.diferencias_tiempos);

    if (comparacion != 0)
    {
        return comparacion > 0;
    }

    return izquierda.diferencia_desperdicio
           > derecha.diferencia_desperdicio;
}
