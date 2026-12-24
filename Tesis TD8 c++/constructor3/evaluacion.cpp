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
        if (izquierda[i] < derecha[i]) return -1;
        if (izquierda[i] > derecha[i]) return 1;
    }
    if (izquierda.size() < derecha.size()) return -1;
    if (izquierda.size() > derecha.size()) return 1;
    return 0;
}

bool alternativa_mejor(const AlternativaInsercionConstructor3& izquierda,
                       const AlternativaInsercionConstructor3& derecha)
{
    if (izquierda.evaluacion < derecha.evaluacion) return true;
    if (derecha.evaluacion < izquierda.evaluacion) return false;
    if (izquierda.indice_amarra != derecha.indice_amarra)
    {
        return izquierda.indice_amarra < derecha.indice_amarra;
    }
    return izquierda.posicion < derecha.posicion;
}

} // namespace

bool operator<(const EvaluacionConstructor3& izquierda,
               const EvaluacionConstructor3& derecha)
{
    const int comparacion = comparar_vectores(izquierda.tiempos,
                                              derecha.tiempos);
    return comparacion != 0 ? comparacion < 0
                            : izquierda.desperdicio < derecha.desperdicio;
}

bool operator==(const EvaluacionConstructor3& izquierda,
                const EvaluacionConstructor3& derecha)
{
    return izquierda.tiempos == derecha.tiempos
           && izquierda.desperdicio == derecha.desperdicio;
}

EvaluacionConstructor3 evaluar_solucion_constructor3(const PuertoPtr& puerto)
{
    std::vector<double> desperdicios;
    EvaluacionConstructor3 evaluacion;
    evaluacion.tiempos.reserve(puerto->amarras.size());
    desperdicios.reserve(puerto->amarras.size());

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        evaluacion.tiempos.push_back(amarra->tiempo_total);
        desperdicios.push_back(amarra->tiempo_desperdiciado);
    }
    std::sort(evaluacion.tiempos.begin(), evaluacion.tiempos.end(),
              std::greater<double>());
    evaluacion.desperdicio = suma_compensada(desperdicios);
    return evaluacion;
}

EvaluacionConstructor3 evaluar_insercion_constructor3(
    const PuertoPtr& puerto,
    std::size_t indice_amarra,
    const ResultadoEntrada& resultado)
{
    std::vector<double> desperdicios;
    EvaluacionConstructor3 evaluacion;
    evaluacion.tiempos.reserve(puerto->amarras.size());
    desperdicios.reserve(puerto->amarras.size());

    for (std::size_t i = 0; i < puerto->amarras.size(); ++i)
    {
        if (i == indice_amarra)
        {
            evaluacion.tiempos.push_back(resultado.tiempo_total);
            desperdicios.push_back(resultado.tiempo_desperdiciado);
        }
        else
        {
            evaluacion.tiempos.push_back(puerto->amarras[i]->tiempo_total);
            desperdicios.push_back(
                puerto->amarras[i]->tiempo_desperdiciado);
        }
    }
    std::sort(evaluacion.tiempos.begin(), evaluacion.tiempos.end(),
              std::greater<double>());
    evaluacion.desperdicio = suma_compensada(desperdicios);
    return evaluacion;
}

std::vector<AlternativaInsercionConstructor3>
alternativas_insercion_constructor3(const PuertoPtr& puerto,
                                    const BarcoPtr& barco)
{
    std::vector<AlternativaInsercionConstructor3> alternativas;
    for (std::size_t i = 0; i < puerto->amarras.size(); ++i)
    {
        const AmarraPtr& amarra = puerto->amarras[i];
        for (std::size_t posicion = 0;
             posicion <= amarra->barcos.size(); ++posicion)
        {
            const std::optional<ResultadoEntrada> resultado =
                amarra->calcular_entrada(barco, posicion);
            if (!resultado.has_value()) continue;

            AlternativaInsercionConstructor3 alternativa;
            alternativa.indice_amarra = i;
            alternativa.posicion = posicion;
            alternativa.evaluacion = evaluar_insercion_constructor3(
                puerto, i, resultado.value());
            alternativas.push_back(std::move(alternativa));
        }
    }
    std::sort(alternativas.begin(), alternativas.end(), alternativa_mejor);
    return alternativas;
}

RegretConstructor3 calcular_regret_constructor3(
    const EvaluacionConstructor3& mejor,
    const EvaluacionConstructor3& segunda)
{
    RegretConstructor3 regret;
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

bool regret_mayor_constructor3(const RegretConstructor3& izquierda,
                               const RegretConstructor3& derecha)
{
    if (izquierda.alternativa_unica != derecha.alternativa_unica)
    {
        return izquierda.alternativa_unica;
    }
    const int comparacion = comparar_vectores(izquierda.diferencias_tiempos,
                                              derecha.diferencias_tiempos);
    return comparacion != 0
               ? comparacion > 0
               : izquierda.diferencia_desperdicio
                     > derecha.diferencia_desperdicio;
}
