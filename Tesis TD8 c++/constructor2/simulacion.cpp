#include "simulacion.hpp"

#include <algorithm>
#include <cstddef>

namespace
{

bool alternativa_mejor(const AlternativaInsercionConstructor2& izquierda,
                       const AlternativaInsercionConstructor2& derecha)
{
    if (izquierda.evaluacion < derecha.evaluacion)
    {
        return true;
    }

    if (derecha.evaluacion < izquierda.evaluacion)
    {
        return false;
    }

    if (izquierda.amarra->ID != derecha.amarra->ID)
    {
        return izquierda.amarra->ID < derecha.amarra->ID;
    }

    return izquierda.posicion < derecha.posicion;
}

struct CandidatoBarco
{
    BarcoPtr barco;
    std::vector<AlternativaInsercionConstructor2> alternativas;
    RegretConstructor2 regret;
};

bool candidato_mejor(const CandidatoBarco& izquierda,
                     const CandidatoBarco& derecha)
{
    if (izquierda.alternativas.size() != derecha.alternativas.size())
    {
        return izquierda.alternativas.size() < derecha.alternativas.size();
    }

    if (regret_mayor(izquierda.regret, derecha.regret))
    {
        return true;
    }

    if (regret_mayor(derecha.regret, izquierda.regret))
    {
        return false;
    }

    if (izquierda.barco->tiempo_servicio !=
        derecha.barco->tiempo_servicio)
    {
        return izquierda.barco->tiempo_servicio
               > derecha.barco->tiempo_servicio;
    }

    return izquierda.barco->ID < derecha.barco->ID;
}

bool aplicar_alternativa(
    const PuertoPtr& puerto,
    const BarcoPtr& barco,
    const AlternativaInsercionConstructor2& alternativa)
{
    // La alternativa ganadora se calcula una segunda vez para no conservar
    // una copia completa de tiempo_barco por cada posicion evaluada.
    return puerto->agregar_barco(alternativa.amarra,
                                 barco,
                                 alternativa.posicion);
}

} // namespace

PuertoPtr clonar_estado_constructor2(const PuertoPtr& puerto)
{
    if (puerto == nullptr)
    {
        return nullptr;
    }

    PuertoPtr copia = std::make_shared<Puerto>(
        0,
        std::vector<std::pair<int, double>>(),
        std::vector<std::tuple<int, double, double>>());

    copia->mareas = puerto->mareas;
    copia->barcos = puerto->barcos;
    copia->amarras.reserve(puerto->amarras.size());

    for (const AmarraPtr& original : puerto->amarras)
    {
        AmarraPtr amarra = std::make_shared<Amarra>(original->ID,
                                                    copia->mareas);
        amarra->barcos = original->barcos;
        amarra->tiempo_barco = original->tiempo_barco;
        amarra->tiempo_total = original->tiempo_total;
        amarra->tiempo_desperdiciado = original->tiempo_desperdiciado;
        amarra->mareas = original->mareas;
        copia->amarras.push_back(std::move(amarra));
    }

    copia->cantidad_barcos_colocados = puerto->cantidad_barcos_colocados;
    copia->cantidad_barcos_no_colocados =
        puerto->cantidad_barcos_no_colocados;
    copia->actualizar_costes_amarras();
    return copia;
}

std::vector<AlternativaInsercionConstructor2> alternativas_insercion(
    const PuertoPtr& puerto,
    const BarcoPtr& barco)
{
    std::vector<AlternativaInsercionConstructor2> alternativas;

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        for (std::size_t posicion = 0;
             posicion <= amarra->barcos.size();
             ++posicion)
        {
            std::optional<ResultadoEntrada> resultado =
                amarra->calcular_entrada(barco, posicion);

            if (!resultado.has_value())
            {
                continue;
            }

            AlternativaInsercionConstructor2 alternativa;
            alternativa.amarra = amarra;
            alternativa.posicion = posicion;
            alternativa.evaluacion = evaluar_insercion(
                puerto,
                amarra,
                resultado.value());
            alternativas.push_back(std::move(alternativa));
        }
    }

    std::sort(alternativas.begin(), alternativas.end(), alternativa_mejor);
    return alternativas;
}

bool reubicar_barcos_balanceado(
    const PuertoPtr& puerto,
    const std::vector<BarcoPtr>& barcos_a_reubicar)
{
    std::vector<BarcoPtr> pendientes = barcos_a_reubicar;

    while (!pendientes.empty())
    {
        std::optional<CandidatoBarco> elegido;

        for (const BarcoPtr& barco : pendientes)
        {
            CandidatoBarco candidato;
            candidato.barco = barco;
            candidato.alternativas = alternativas_insercion(puerto, barco);

            if (candidato.alternativas.empty())
            {
                return false;
            }

            if (candidato.alternativas.size() == 1)
            {
                candidato.regret.alternativa_unica = true;
            }
            else
            {
                candidato.regret = calcular_regret(
                    candidato.alternativas[0].evaluacion,
                    candidato.alternativas[1].evaluacion);
            }

            if (!elegido.has_value()
                || candidato_mejor(candidato, elegido.value()))
            {
                elegido = std::move(candidato);
            }
        }

        const BarcoPtr barco_elegido = elegido->barco;
        if (!aplicar_alternativa(puerto,
                                 barco_elegido,
                                 elegido->alternativas[0]))
        {
            return false;
        }

        const auto posicion = std::find(pendientes.begin(),
                                        pendientes.end(),
                                        barco_elegido);
        pendientes.erase(posicion);
    }

    return true;
}

std::optional<SimulacionEliminacionConstructor2> simular_eliminacion(
    const PuertoPtr& puerto,
    std::size_t indice_amarra)
{
    if (puerto == nullptr || indice_amarra >= puerto->amarras.size())
    {
        return std::nullopt;
    }

    PuertoPtr copia = clonar_estado_constructor2(puerto);
    AmarraPtr amarra = copia->amarras[indice_amarra];
    const int id_eliminada = amarra->ID;
    const std::optional<std::vector<BarcoPtr>> barcos =
        copia->borrar_amarra(amarra);

    if (!barcos.has_value()
        || !reubicar_barcos_balanceado(copia, barcos.value()))
    {
        return std::nullopt;
    }

    SimulacionEliminacionConstructor2 simulacion;
    simulacion.puerto = copia;
    simulacion.evaluacion = evaluar_balance(copia);
    simulacion.id_amarra_eliminada = id_eliminada;
    return simulacion;
}
