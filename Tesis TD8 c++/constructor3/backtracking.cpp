#include "backtracking.hpp"

#include "evaluacion.hpp"

#include <algorithm>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_set>

namespace
{

struct EstadoAmarraAnterior
{
    std::vector<BarcoPtr> barcos;
    std::vector<InfoBarco> tiempo_barco;
    double tiempo_total = 0.0;
    double tiempo_desperdiciado = 0.0;
};

struct CandidatoBarco
{
    std::size_t indice_pendiente = 0;
    BarcoPtr barco;
    std::vector<AlternativaInsercionConstructor3> alternativas;
    RegretConstructor3 regret;
};

bool candidato_mejor(const CandidatoBarco& izquierda,
                     const CandidatoBarco& derecha)
{
    if (izquierda.alternativas.size() != derecha.alternativas.size())
    {
        return izquierda.alternativas.size() < derecha.alternativas.size();
    }
    if (regret_mayor_constructor3(izquierda.regret, derecha.regret))
    {
        return true;
    }
    if (regret_mayor_constructor3(derecha.regret, izquierda.regret))
    {
        return false;
    }
    if (izquierda.barco->tiempo_servicio != derecha.barco->tiempo_servicio)
    {
        return izquierda.barco->tiempo_servicio
               > derecha.barco->tiempo_servicio;
    }
    return izquierda.barco->ID < derecha.barco->ID;
}

std::string clave_estado(const PuertoPtr& puerto)
{
    std::ostringstream clave;
    for (const AmarraPtr& amarra : puerto->amarras)
    {
        clave << amarra->ID << ':';
        for (const BarcoPtr& barco : amarra->barcos)
        {
            clave << barco->ID << ',';
        }
        clave << ';';
    }
    return clave.str();
}

EstadoAmarraAnterior guardar(const AmarraPtr& amarra)
{
    EstadoAmarraAnterior estado;
    estado.barcos = amarra->barcos;
    estado.tiempo_barco = amarra->tiempo_barco;
    estado.tiempo_total = amarra->tiempo_total;
    estado.tiempo_desperdiciado = amarra->tiempo_desperdiciado;
    return estado;
}

void restaurar(const PuertoPtr& puerto,
               const AmarraPtr& amarra,
               const EstadoAmarraAnterior& estado)
{
    amarra->barcos = estado.barcos;
    amarra->tiempo_barco = estado.tiempo_barco;
    amarra->tiempo_total = estado.tiempo_total;
    amarra->tiempo_desperdiciado = estado.tiempo_desperdiciado;
    --puerto->cantidad_barcos_colocados;
    ++puerto->cantidad_barcos_no_colocados;
    puerto->actualizar_costes_amarras();
}

class Busqueda
{
public:
    Busqueda(const PuertoPtr& puerto,
             const ConfiguracionConstructor3& configuracion,
             EstadisticasConstructor3* estadisticas)
        : puerto_(puerto), configuracion_(configuracion),
          estadisticas_(estadisticas)
    {
    }

    bool ejecutar()
    {
        std::vector<BarcoPtr> pendientes = puerto_->barcos;
        return buscar(pendientes);
    }

private:
    bool buscar(std::vector<BarcoPtr>& pendientes)
    {
        if (pendientes.empty()) return true;

        const std::string clave = clave_estado(puerto_);
        if (descartados_.count(clave) != 0) return false;

        std::optional<CandidatoBarco> elegido;
        for (std::size_t i = 0; i < pendientes.size(); ++i)
        {
            CandidatoBarco candidato;
            candidato.indice_pendiente = i;
            candidato.barco = pendientes[i];
            candidato.alternativas = alternativas_insercion_constructor3(
                puerto_, candidato.barco);
            estadisticas_->alternativas_evaluadas +=
                candidato.alternativas.size();

            if (candidato.alternativas.empty())
            {
                descartar(clave);
                return false;
            }
            if (candidato.alternativas.size() == 1)
            {
                candidato.regret.alternativa_unica = true;
            }
            else
            {
                candidato.regret = calcular_regret_constructor3(
                    candidato.alternativas[0].evaluacion,
                    candidato.alternativas[1].evaluacion);
            }
            if (!elegido.has_value()
                || candidato_mejor(candidato, elegido.value()))
            {
                elegido = std::move(candidato);
            }
        }

        ++estadisticas_->decisiones;
        const BarcoPtr barco = elegido->barco;
        const std::size_t indice_pendiente = elegido->indice_pendiente;
        pendientes.erase(pendientes.begin()
                          + static_cast<std::ptrdiff_t>(indice_pendiente));

        for (std::size_t i = 0; i < elegido->alternativas.size(); ++i)
        {
            const AlternativaInsercionConstructor3& alternativa =
                elegido->alternativas[i];
            const AmarraPtr& amarra =
                puerto_->amarras[alternativa.indice_amarra];
            const EstadoAmarraAnterior anterior = guardar(amarra);

            if (!puerto_->agregar_barco(amarra, barco,
                                        alternativa.posicion))
            {
                continue;
            }
            if (buscar(pendientes)) return true;

            restaurar(puerto_, amarra, anterior);
            if (estadisticas_->limite_agotado) break;

            if (i + 1 < elegido->alternativas.size())
            {
                if (estadisticas_->retrocesos
                    >= configuracion_.max_retrocesos)
                {
                    estadisticas_->limite_agotado = true;
                    break;
                }
                ++estadisticas_->retrocesos;
            }
        }

        pendientes.insert(pendientes.begin()
                               + static_cast<std::ptrdiff_t>(indice_pendiente),
                           barco);
        if (!estadisticas_->limite_agotado) descartar(clave);
        return false;
    }

    void descartar(const std::string& clave)
    {
        if (descartados_.insert(clave).second)
        {
            ++estadisticas_->estados_descartados;
        }
    }

    PuertoPtr puerto_;
    const ConfiguracionConstructor3& configuracion_;
    EstadisticasConstructor3* estadisticas_;
    std::unordered_set<std::string> descartados_;
};

} // namespace

bool construir_con_backtracking_constructor3(
    const PuertoPtr& puerto,
    const ConfiguracionConstructor3& configuracion,
    EstadisticasConstructor3* estadisticas)
{
    EstadisticasConstructor3 locales;
    EstadisticasConstructor3* salida = estadisticas == nullptr
                                            ? &locales : estadisticas;
    *salida = EstadisticasConstructor3();
    Busqueda busqueda(puerto, configuracion, salida);
    return busqueda.ejecutar();
}
