#include "constructor2.hpp"

#include "simulacion.hpp"

#include <cstddef>
#include <sstream>
#include <unordered_set>

namespace
{

void iniciar_diagnostico(DiagnosticoConstruccion* diagnostico,
                         int objetivo)
{
    if (diagnostico == nullptr)
    {
        return;
    }

    *diagnostico = DiagnosticoConstruccion();
    diagnostico->amarras_objetivo = objetivo;
    diagnostico->motivo = "La construccion no finalizo.";
}

void registrar_fallo(DiagnosticoConstruccion* diagnostico,
                     bool hay_solucion,
                     std::size_t amarras_obtenidas,
                     const std::string& motivo)
{
    if (diagnostico == nullptr)
    {
        return;
    }

    diagnostico->objetivo_alcanzado = false;
    diagnostico->hay_solucion = hay_solucion;
    diagnostico->amarras_obtenidas = amarras_obtenidas;
    diagnostico->motivo = motivo;
}

bool ids_unicos(const std::vector<std::pair<int, double>>& barcos)
{
    std::unordered_set<int> ids;

    for (const std::pair<int, double>& barco : barcos)
    {
        if (!ids.insert(barco.first).second)
        {
            return false;
        }
    }

    return true;
}

bool solucion_completa(const PuertoPtr& puerto, std::size_t objetivo)
{
    if (puerto == nullptr || puerto->amarras.size() != objetivo)
    {
        return false;
    }

    std::unordered_set<const Barco*> barcos_del_puerto;

    for (const BarcoPtr& barco : puerto->barcos)
    {
        barcos_del_puerto.insert(barco.get());
    }

    if (barcos_del_puerto.size() != puerto->barcos.size())
    {
        return false;
    }

    std::unordered_set<const Barco*> colocados;

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        if (amarra->barcos.size() != amarra->tiempo_barco.size())
        {
            return false;
        }

        for (const BarcoPtr& barco : amarra->barcos)
        {
            if (barcos_del_puerto.count(barco.get()) == 0
                || !colocados.insert(barco.get()).second)
            {
                return false;
            }
        }
    }

    return colocados.size() == puerto->barcos.size()
           && puerto->cantidad_barcos_colocados
                  == static_cast<int>(puerto->barcos.size())
           && puerto->cantidad_barcos_no_colocados == 0;
}

bool simulacion_mejor(
    const SimulacionEliminacionConstructor2& izquierda,
    const SimulacionEliminacionConstructor2& derecha)
{
    if (izquierda.evaluacion < derecha.evaluacion)
    {
        return true;
    }

    if (derecha.evaluacion < izquierda.evaluacion)
    {
        return false;
    }

    return izquierda.id_amarra_eliminada
           < derecha.id_amarra_eliminada;
}

} // namespace

PuertoPtr constructor2(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    DiagnosticoConstruccion* diagnostico)
{
    iniciar_diagnostico(diagnostico, amarras);

    if (amarras < 0
        || static_cast<std::size_t>(amarras) > barcos.size()
        || (!barcos.empty() && amarras == 0))
    {
        registrar_fallo(diagnostico,
                        false,
                        0,
                        "La cantidad objetivo debe estar entre 1 y la "
                        "cantidad de barcos.");
        return nullptr;
    }

    if (!ids_unicos(barcos))
    {
        registrar_fallo(diagnostico,
                        false,
                        0,
                        "Los identificadores de los barcos deben ser "
                        "unicos.");
        return nullptr;
    }

    PuertoPtr puerto = std::make_shared<Puerto>(
        static_cast<int>(barcos.size()),
        barcos,
        mareas);

    // Solucion trivial: barco i en amarra i.
    for (std::size_t i = 0; i < puerto->barcos.size(); ++i)
    {
        if (!puerto->agregar_barco(puerto->amarras[i],
                                   puerto->barcos[i]))
        {
            std::ostringstream motivo;
            motivo << "El barco " << puerto->barcos[i]->ID
                   << " no es factible ni siquiera solo en una amarra.";
            registrar_fallo(diagnostico,
                            false,
                            puerto->amarras.size(),
                            motivo.str());
            return nullptr;
        }
    }

    while (puerto->amarras.size() > static_cast<std::size_t>(amarras))
    {
        std::optional<SimulacionEliminacionConstructor2> mejor;

        for (std::size_t indice = 0;
             indice < puerto->amarras.size();
             ++indice)
        {
            std::optional<SimulacionEliminacionConstructor2> simulacion =
                simular_eliminacion(puerto, indice);

            if (!simulacion.has_value())
            {
                continue;
            }

            if (!mejor.has_value()
                || simulacion_mejor(simulacion.value(), mejor.value()))
            {
                mejor = std::move(simulacion);
            }
        }

        if (!mejor.has_value())
        {
            std::ostringstream motivo;
            motivo << "No se pudo reducir de " << puerto->amarras.size()
                   << " a " << amarras
                   << " amarras: ninguna eliminacion candidata permite "
                   << "reubicar todos sus barcos.";
            registrar_fallo(diagnostico,
                            true,
                            puerto->amarras.size(),
                            motivo.str());
            return nullptr;
        }

        // Aplicacion atomica: la solucion vigente no fue tocada durante las
        // simulaciones y se reemplaza una sola vez por la mejor copia.
        puerto = mejor->puerto;
    }

    if (!solucion_completa(puerto, static_cast<std::size_t>(amarras)))
    {
        registrar_fallo(diagnostico,
                        false,
                        puerto->amarras.size(),
                        "La construccion termino en un estado incompleto o "
                        "con barcos repetidos.");
        return nullptr;
    }

    if (diagnostico != nullptr)
    {
        diagnostico->objetivo_alcanzado = true;
        diagnostico->hay_solucion = true;
        diagnostico->amarras_obtenidas = puerto->amarras.size();
        diagnostico->motivo =
            "Se alcanzo exactamente la cantidad de amarras pedida.";
    }

    return puerto;
}
