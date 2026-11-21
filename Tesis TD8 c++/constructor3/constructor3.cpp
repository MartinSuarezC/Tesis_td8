#include "constructor3.hpp"

#include "backtracking.hpp"

#include <sstream>
#include <unordered_set>

namespace
{

void iniciar_diagnostico(DiagnosticoConstruccion* diagnostico, int objetivo)
{
    if (diagnostico == nullptr) return;
    *diagnostico = DiagnosticoConstruccion();
    diagnostico->amarras_objetivo = objetivo;
    diagnostico->motivo = "La construccion no finalizo.";
}

void fallo(DiagnosticoConstruccion* diagnostico,
           std::size_t obtenidas,
           const std::string& motivo)
{
    if (diagnostico == nullptr) return;
    diagnostico->objetivo_alcanzado = false;
    diagnostico->hay_solucion = false;
    diagnostico->amarras_obtenidas = obtenidas;
    diagnostico->motivo = motivo;
}

bool ids_unicos(const std::vector<std::pair<int, double>>& barcos)
{
    std::unordered_set<int> ids;
    for (const std::pair<int, double>& barco : barcos)
    {
        if (!ids.insert(barco.first).second) return false;
    }
    return true;
}

bool solucion_completa(const PuertoPtr& puerto,
                       std::size_t cantidad_barcos,
                       std::size_t cantidad_amarras)
{
    if (puerto == nullptr || puerto->amarras.size() != cantidad_amarras
        || puerto->cantidad_barcos_colocados
               != static_cast<int>(cantidad_barcos)
        || puerto->cantidad_barcos_no_colocados != 0)
    {
        return false;
    }
    std::unordered_set<const Barco*> universo;
    std::unordered_set<const Barco*> asignados;
    for (const BarcoPtr& barco : puerto->barcos) universo.insert(barco.get());
    for (const AmarraPtr& amarra : puerto->amarras)
    {
        if (amarra->barcos.size() != amarra->tiempo_barco.size()) return false;
        for (const BarcoPtr& barco : amarra->barcos)
        {
            if (universo.count(barco.get()) == 0
                || !asignados.insert(barco.get()).second) return false;
        }
    }
    return asignados.size() == cantidad_barcos;
}

} // namespace

PuertoPtr constructor3(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    DiagnosticoConstruccion* diagnostico)
{
    return constructor3(barcos, mareas, amarras,
                        ConfiguracionConstructor3(), diagnostico, nullptr);
}

PuertoPtr constructor3(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    const ConfiguracionConstructor3& configuracion,
    DiagnosticoConstruccion* diagnostico,
    EstadisticasConstructor3* estadisticas)
{
    iniciar_diagnostico(diagnostico, amarras);
    if (estadisticas != nullptr) *estadisticas = EstadisticasConstructor3();

    if (amarras < 0
        || static_cast<std::size_t>(amarras) > barcos.size()
        || (!barcos.empty() && amarras == 0))
    {
        fallo(diagnostico, 0,
              "La cantidad objetivo debe estar entre 1 y la cantidad de "
              "barcos (o ser 0 para una instancia vacia).");
        return nullptr;
    }
    if (!ids_unicos(barcos))
    {
        fallo(diagnostico, 0,
              "Los identificadores de los barcos deben ser unicos.");
        return nullptr;
    }

    PuertoPtr puerto = std::make_shared<Puerto>(amarras, barcos, mareas);
    EstadisticasConstructor3 locales;
    EstadisticasConstructor3* salida = estadisticas == nullptr
                                            ? &locales : estadisticas;
    if (!construir_con_backtracking_constructor3(puerto, configuracion,
                                                  salida))
    {
        std::ostringstream motivo;
        if (salida->limite_agotado)
        {
            motivo << "Se alcanzo el limite de "
                   << configuracion.max_retrocesos
                   << " retrocesos sin encontrar una solucion completa.";
        }
        else
        {
            motivo << "No existe una asignacion factible encontrada por la "
                   << "busqueda exhaustiva para " << amarras
                   << " amarras y las mareas dadas.";
        }
        fallo(diagnostico, puerto->amarras.size(), motivo.str());
        return nullptr;
    }

    if (!solucion_completa(puerto, barcos.size(),
                           static_cast<std::size_t>(amarras)))
    {
        fallo(diagnostico, puerto->amarras.size(),
              "La construccion termino en un estado incompleto o con barcos "
              "repetidos.");
        return nullptr;
    }

    if (diagnostico != nullptr)
    {
        diagnostico->objetivo_alcanzado = true;
        diagnostico->hay_solucion = true;
        diagnostico->amarras_obtenidas = puerto->amarras.size();
        diagnostico->motivo =
            "Se construyo una solucion completa con exactamente la cantidad "
            "de amarras pedida.";
    }
    return puerto;
}
