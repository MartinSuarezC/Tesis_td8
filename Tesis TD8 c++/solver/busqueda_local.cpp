#include "busqueda_local.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

// ---------------------------------------------------------------------------
// Helpers internos
// ---------------------------------------------------------------------------

namespace
{

// Equivalente exacto de sum(...) sobre floats en Python >= 3.12, que usa
// summation compensada de Neumaier. Un acumulador ingenuo da un resultado
// distinto en los ultimos bits y eso alcanza para cambiar un desempate.
//
// OJO: solo evaluar_solucion usa sum() en el Python original;
// evaluar_reemplazos acumula con += (ver mas abajo), asi que ahi se mantiene
// la suma ingenua a proposito.
double suma_python(const std::vector<double>& valores)
{
    double resultado = 0.0;
    double compensacion = 0.0;

    for (double x : valores)
    {
        double t = resultado + x;

        if (std::fabs(resultado) >= std::fabs(x))
        {
            compensacion += (resultado - t) + x;
        }
        else
        {
            compensacion += (x - t) + resultado;
        }

        resultado = t;
    }

    return resultado + compensacion;
}

bool contiene_amarra(const PuertoPtr& puerto, const AmarraPtr& amarra)
{
    return std::find(puerto->amarras.begin(),
                     puerto->amarras.end(),
                     amarra) != puerto->amarras.end();
}

bool contiene_barco(const std::vector<BarcoPtr>& barcos,
                    const BarcoPtr& barco)
{
    return std::find(barcos.begin(), barcos.end(), barco) != barcos.end();
}

std::vector<double> ordenar_descendente(const std::vector<double>& tiempos)
{
    std::vector<double> res = tiempos;
    std::sort(res.begin(), res.end(), std::greater<double>());
    return res;
}

} // namespace

// ---------------------------------------------------------------------------
// Comparacion de evaluaciones (igual que las tuplas de Python)
// ---------------------------------------------------------------------------

bool operator<(const Evaluacion& a, const Evaluacion& b)
{
    std::size_t n = std::min(a.tiempos.size(), b.tiempos.size());

    for (std::size_t i = 0; i < n; ++i)
    {
        if (a.tiempos[i] != b.tiempos[i])
        {
            return a.tiempos[i] < b.tiempos[i];
        }
    }

    if (a.tiempos.size() != b.tiempos.size())
    {
        return a.tiempos.size() < b.tiempos.size();
    }

    return a.desperdicio < b.desperdicio;
}

bool operator>=(const Evaluacion& a, const Evaluacion& b)
{
    return !(a < b);
}

// ---------------------------------------------------------------------------
// Declaraciones de las funciones privadas del modulo
// ---------------------------------------------------------------------------

static std::optional<EstadoAmarra> estado_sin_barco(const AmarraPtr& amarra,
                                                    const BarcoPtr& barco);

static std::optional<EstadoAmarra> insertar_en_estado(
    const AmarraPtr& amarra_original,
    const EstadoAmarra& estado,
    const BarcoPtr& barco,
    std::size_t posicion);

static Evaluacion evaluar_reemplazos(const PuertoPtr& puerto,
                                     const AmarraPtr& amarra_a,
                                     const EstadoAmarra& estado_a,
                                     const AmarraPtr& amarra_b,
                                     const EstadoAmarra& estado_b);

static void aplicar_movimiento(const PuertoPtr& puerto,
                               const Movimiento& movimiento);

static void aplicar_estado(const AmarraPtr& amarra,
                           const EstadoAmarra& estado);

struct PresupuestoEvaluaciones
{
    std::optional<long long> maximo;
    long long usadas = 0;

    bool consumir()
    {
        if (maximo.has_value() && usadas >= maximo.value())
        {
            return false;
        }

        ++usadas;
        return true;
    }

    bool agotado() const
    {
        return maximo.has_value() && usadas >= maximo.value();
    }
};

using ClaveSalida = std::pair<const Amarra*, const Barco*>;
using CacheSalidas =
    std::map<ClaveSalida, std::optional<EstadoAmarra>>;

static const std::optional<EstadoAmarra>& salida_cacheada(
    CacheSalidas& cache,
    const AmarraPtr& amarra,
    const BarcoPtr& barco)
{
    const ClaveSalida clave(amarra.get(), barco.get());
    const auto encontrada = cache.find(clave);

    if (encontrada != cache.end())
    {
        return encontrada->second;
    }

    return cache.emplace(clave, estado_sin_barco(amarra, barco))
        .first->second;
}

static std::string clave_estado(const PuertoPtr& puerto)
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

// ---------------------------------------------------------------------------
// evaluar_solucion
// ---------------------------------------------------------------------------

Evaluacion evaluar_solucion(const PuertoPtr& puerto)
{
    std::vector<double> tiempos;
    tiempos.reserve(puerto->amarras.size());

    std::vector<double> desperdicios;
    desperdicios.reserve(puerto->amarras.size());

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        tiempos.push_back(amarra->tiempo_total);
        desperdicios.push_back(amarra->tiempo_desperdiciado);
    }

    Evaluacion evaluacion;
    evaluacion.tiempos = ordenar_descendente(tiempos);
    evaluacion.desperdicio = suma_python(desperdicios);

    return evaluacion;
}

// ---------------------------------------------------------------------------
// consulta_relocate
// ---------------------------------------------------------------------------

std::optional<ResultadoConsulta> consulta_relocate(
    const PuertoPtr& puerto,
    const AmarraPtr& amarra_origen,
    const BarcoPtr& barco,
    const AmarraPtr& amarra_destino,
    std::size_t posicion_destino)
{
    // posicion_destino es sin signo, asi que el "< 0" de Python no hace falta
    if (!contiene_amarra(puerto, amarra_origen)
        || !contiene_amarra(puerto, amarra_destino)
        || amarra_origen == amarra_destino
        || !contiene_barco(amarra_origen->barcos, barco)
        || posicion_destino > amarra_destino->barcos.size())
    {
        return std::nullopt;
    }

    std::optional<ResultadoSalida> salida =
        amarra_origen->calcular_salida(barco);

    std::optional<ResultadoEntrada> entrada =
        amarra_destino->calcular_entrada(barco, posicion_destino);

    if (!salida.has_value() || !entrada.has_value())
    {
        return std::nullopt;
    }

    std::vector<BarcoPtr> barcos_destino = amarra_destino->barcos;
    barcos_destino.insert(
        barcos_destino.begin()
            + static_cast<std::ptrdiff_t>(posicion_destino),
        barco);

    EstadoAmarra estado_origen;
    estado_origen.barcos = salida->barcos;
    estado_origen.tiempo_total = salida->tiempo_total;
    estado_origen.tiempo_desperdiciado = salida->tiempo_desperdiciado;
    estado_origen.tiempo_barco = salida->tiempo_barco;

    EstadoAmarra estado_destino;
    estado_destino.barcos = barcos_destino;
    estado_destino.tiempo_total = entrada->tiempo_total;
    estado_destino.tiempo_desperdiciado = entrada->tiempo_desperdiciado;
    estado_destino.tiempo_barco = entrada->tiempo_barco;

    Evaluacion evaluacion = evaluar_reemplazos(
        puerto,
        amarra_origen,
        estado_origen,
        amarra_destino,
        estado_destino);

    ResultadoConsulta resultado;
    resultado.evaluacion = evaluacion;
    resultado.estado_1 = estado_origen;
    resultado.estado_2 = estado_destino;

    return resultado;
}

// ---------------------------------------------------------------------------
// buscar_mejor_relocate
// ---------------------------------------------------------------------------

static std::optional<ResultadoConsulta> consulta_relocate_cacheada(
    const PuertoPtr& puerto,
    const AmarraPtr& amarra_origen,
    const EstadoAmarra& estado_origen,
    const BarcoPtr& barco,
    const AmarraPtr& amarra_destino,
    std::size_t posicion_destino,
    PresupuestoEvaluaciones* presupuesto)
{
    if (presupuesto != nullptr && !presupuesto->consumir())
    {
        return std::nullopt;
    }

    std::optional<ResultadoEntrada> entrada =
        amarra_destino->calcular_entrada(barco, posicion_destino);

    if (!entrada.has_value())
    {
        return std::nullopt;
    }

    EstadoAmarra estado_destino;
    estado_destino.barcos = amarra_destino->barcos;
    estado_destino.barcos.insert(
        estado_destino.barcos.begin()
            + static_cast<std::ptrdiff_t>(posicion_destino),
        barco);
    estado_destino.tiempo_total = entrada->tiempo_total;
    estado_destino.tiempo_desperdiciado = entrada->tiempo_desperdiciado;
    estado_destino.tiempo_barco = entrada->tiempo_barco;

    ResultadoConsulta resultado;
    resultado.estado_1 = estado_origen;
    resultado.estado_2 = estado_destino;
    resultado.evaluacion = evaluar_reemplazos(
        puerto,
        amarra_origen,
        resultado.estado_1,
        amarra_destino,
        resultado.estado_2);

    return resultado;
}

static std::optional<Movimiento> buscar_mejor_relocate_con_presupuesto(
    const PuertoPtr& puerto,
    PresupuestoEvaluaciones* presupuesto)
{
    if (puerto->amarras.size() < 2)
    {
        return std::nullopt;
    }

    Evaluacion evaluacion_actual = evaluar_solucion(puerto);
    double tmax = evaluacion_actual.tiempos[0];

    std::optional<Movimiento> mejor_movimiento = std::nullopt;
    CacheSalidas cache_salidas;

    for (const AmarraPtr& amarra_origen : puerto->amarras)
    {
        if (amarra_origen->tiempo_total != tmax)
        {
            continue;
        }

        // Copia de la lista de barcos porque el cuerpo del bucle no la
        // modifica, pero asi queda explicito que se recorre el estado actual
        std::vector<BarcoPtr> barcos_origen = amarra_origen->barcos;

        for (const BarcoPtr& barco : barcos_origen)
        {
            const std::optional<EstadoAmarra>& estado_origen =
                salida_cacheada(cache_salidas, amarra_origen, barco);

            if (!estado_origen.has_value())
            {
                continue;
            }

            for (const AmarraPtr& amarra_destino : puerto->amarras)
            {
                if (amarra_destino == amarra_origen)
                {
                    continue;
                }

                for (std::size_t posicion = 0;
                     posicion <= amarra_destino->barcos.size();
                     ++posicion)
                {
                    std::optional<ResultadoConsulta> resultado =
                        consulta_relocate_cacheada(
                            puerto,
                            amarra_origen,
                            estado_origen.value(),
                            barco,
                            amarra_destino,
                            posicion,
                            presupuesto);

                    if (presupuesto != nullptr && presupuesto->agotado()
                        && !resultado.has_value())
                    {
                        return mejor_movimiento;
                    }

                    if (!resultado.has_value())
                    {
                        continue;
                    }

                    if (resultado->evaluacion >= evaluacion_actual)
                    {
                        continue;
                    }

                    if (!mejor_movimiento.has_value()
                        || resultado->evaluacion
                               < mejor_movimiento->evaluacion)
                    {
                        Movimiento movimiento;
                        movimiento.tipo = "relocate";
                        movimiento.amarra_1 = amarra_origen;
                        movimiento.amarra_2 = amarra_destino;
                        movimiento.estado_1 = resultado->estado_1;
                        movimiento.estado_2 = resultado->estado_2;
                        movimiento.evaluacion = resultado->evaluacion;

                        mejor_movimiento = movimiento;
                    }

                    if (presupuesto != nullptr && presupuesto->agotado())
                    {
                        return mejor_movimiento;
                    }
                }
            }
        }
    }

    return mejor_movimiento;
}

std::optional<Movimiento> buscar_mejor_relocate(const PuertoPtr& puerto)
{
    return buscar_mejor_relocate_con_presupuesto(puerto, nullptr);
}

// ---------------------------------------------------------------------------
// consulta_swap
// ---------------------------------------------------------------------------

std::optional<ResultadoConsulta> consulta_swap(const PuertoPtr& puerto,
                                               const AmarraPtr& amarra_1,
                                               const BarcoPtr& barco_1,
                                               const AmarraPtr& amarra_2,
                                               const BarcoPtr& barco_2)
{
    if (!contiene_amarra(puerto, amarra_1)
        || !contiene_amarra(puerto, amarra_2)
        || amarra_1 == amarra_2
        || !contiene_barco(amarra_1->barcos, barco_1)
        || !contiene_barco(amarra_2->barcos, barco_2))
    {
        return std::nullopt;
    }

    std::optional<EstadoAmarra> estado_1_sin_barco =
        estado_sin_barco(amarra_1, barco_1);

    std::optional<EstadoAmarra> estado_2_sin_barco =
        estado_sin_barco(amarra_2, barco_2);

    if (!estado_1_sin_barco.has_value() || !estado_2_sin_barco.has_value())
    {
        return std::nullopt;
    }

    std::optional<ResultadoConsulta> mejor_resultado = std::nullopt;

    for (std::size_t posicion_1 = 0;
         posicion_1 <= estado_1_sin_barco->barcos.size();
         ++posicion_1)
    {
        std::optional<EstadoAmarra> estado_1 = insertar_en_estado(
            amarra_1,
            estado_1_sin_barco.value(),
            barco_2,
            posicion_1);

        if (!estado_1.has_value())
        {
            continue;
        }

        for (std::size_t posicion_2 = 0;
             posicion_2 <= estado_2_sin_barco->barcos.size();
             ++posicion_2)
        {
            std::optional<EstadoAmarra> estado_2 = insertar_en_estado(
                amarra_2,
                estado_2_sin_barco.value(),
                barco_1,
                posicion_2);

            if (!estado_2.has_value())
            {
                continue;
            }

            Evaluacion evaluacion = evaluar_reemplazos(
                puerto,
                amarra_1,
                estado_1.value(),
                amarra_2,
                estado_2.value());

            if (!mejor_resultado.has_value()
                || evaluacion < mejor_resultado->evaluacion)
            {
                ResultadoConsulta resultado;
                resultado.evaluacion = evaluacion;
                resultado.estado_1 = estado_1.value();
                resultado.estado_2 = estado_2.value();

                mejor_resultado = resultado;
            }
        }
    }

    return mejor_resultado;
}

// ---------------------------------------------------------------------------
// buscar_mejor_swap
// ---------------------------------------------------------------------------

static std::optional<ResultadoConsulta> consulta_swap_cacheada(
    const PuertoPtr& puerto,
    const AmarraPtr& amarra_1,
    const EstadoAmarra& estado_1_sin_barco,
    const BarcoPtr& barco_1,
    const AmarraPtr& amarra_2,
    const EstadoAmarra& estado_2_sin_barco,
    const BarcoPtr& barco_2,
    PresupuestoEvaluaciones* presupuesto)
{
    std::vector<std::optional<EstadoAmarra>> inserciones_1;
    std::vector<std::optional<EstadoAmarra>> inserciones_2;

    inserciones_1.reserve(estado_1_sin_barco.barcos.size() + 1);
    inserciones_2.reserve(estado_2_sin_barco.barcos.size() + 1);

    for (std::size_t posicion = 0;
         posicion <= estado_1_sin_barco.barcos.size();
         ++posicion)
    {
        if (presupuesto != nullptr && !presupuesto->consumir())
        {
            return std::nullopt;
        }

        inserciones_1.push_back(insertar_en_estado(
            amarra_1, estado_1_sin_barco, barco_2, posicion));
    }

    for (std::size_t posicion = 0;
         posicion <= estado_2_sin_barco.barcos.size();
         ++posicion)
    {
        if (presupuesto != nullptr && !presupuesto->consumir())
        {
            return std::nullopt;
        }

        inserciones_2.push_back(insertar_en_estado(
            amarra_2, estado_2_sin_barco, barco_1, posicion));
    }

    std::optional<ResultadoConsulta> mejor_resultado = std::nullopt;

    for (const std::optional<EstadoAmarra>& estado_1 : inserciones_1)
    {
        if (!estado_1.has_value())
        {
            continue;
        }

        for (const std::optional<EstadoAmarra>& estado_2 : inserciones_2)
        {
            if (!estado_2.has_value())
            {
                continue;
            }

            if (presupuesto != nullptr && !presupuesto->consumir())
            {
                return mejor_resultado;
            }

            Evaluacion evaluacion = evaluar_reemplazos(
                puerto,
                amarra_1,
                estado_1.value(),
                amarra_2,
                estado_2.value());

            if (!mejor_resultado.has_value()
                || evaluacion < mejor_resultado->evaluacion)
            {
                ResultadoConsulta resultado;
                resultado.evaluacion = evaluacion;
                resultado.estado_1 = estado_1.value();
                resultado.estado_2 = estado_2.value();
                mejor_resultado = resultado;
            }
        }
    }

    return mejor_resultado;
}

static std::optional<Movimiento> buscar_mejor_swap_con_presupuesto(
    const PuertoPtr& puerto,
    PresupuestoEvaluaciones* presupuesto)
{
    if (puerto->amarras.size() < 2)
    {
        return std::nullopt;
    }

    Evaluacion evaluacion_actual = evaluar_solucion(puerto);
    double tmax = evaluacion_actual.tiempos[0];

    std::optional<Movimiento> mejor_movimiento = std::nullopt;
    CacheSalidas cache_salidas;
    std::set<std::pair<const Amarra*, const Amarra*>> pares_visitados;

    for (const AmarraPtr& amarra_1 : puerto->amarras)
    {
        if (amarra_1->tiempo_total != tmax)
        {
            continue;
        }

        for (const AmarraPtr& amarra_2 : puerto->amarras)
        {
            if (amarra_2 == amarra_1)
            {
                continue;
            }

            const Amarra* primera = amarra_1.get();
            const Amarra* segunda = amarra_2.get();

            if (std::less<const Amarra*>()(segunda, primera))
            {
                std::swap(primera, segunda);
            }

            if (!pares_visitados.emplace(primera, segunda).second)
            {
                continue;
            }

            std::vector<BarcoPtr> barcos_1 = amarra_1->barcos;
            std::vector<BarcoPtr> barcos_2 = amarra_2->barcos;

            for (const BarcoPtr& barco_1 : barcos_1)
            {
                const std::optional<EstadoAmarra>& estado_1_sin_barco =
                    salida_cacheada(cache_salidas, amarra_1, barco_1);

                if (!estado_1_sin_barco.has_value())
                {
                    continue;
                }

                for (const BarcoPtr& barco_2 : barcos_2)
                {
                    const std::optional<EstadoAmarra>& estado_2_sin_barco =
                        salida_cacheada(cache_salidas, amarra_2, barco_2);

                    if (!estado_2_sin_barco.has_value())
                    {
                        continue;
                    }

                    std::optional<ResultadoConsulta> resultado =
                        consulta_swap_cacheada(
                        puerto,
                        amarra_1,
                        estado_1_sin_barco.value(),
                        barco_1,
                        amarra_2,
                        estado_2_sin_barco.value(),
                        barco_2,
                        presupuesto);

                    if (presupuesto != nullptr && presupuesto->agotado()
                        && !resultado.has_value())
                    {
                        return mejor_movimiento;
                    }

                    if (!resultado.has_value())
                    {
                        continue;
                    }

                    if (resultado->evaluacion >= evaluacion_actual)
                    {
                        continue;
                    }

                    if (!mejor_movimiento.has_value()
                        || resultado->evaluacion
                               < mejor_movimiento->evaluacion)
                    {
                        Movimiento movimiento;
                        movimiento.tipo = "swap";
                        movimiento.amarra_1 = amarra_1;
                        movimiento.amarra_2 = amarra_2;
                        movimiento.estado_1 = resultado->estado_1;
                        movimiento.estado_2 = resultado->estado_2;
                        movimiento.evaluacion = resultado->evaluacion;

                        mejor_movimiento = movimiento;
                    }

                    if (presupuesto != nullptr && presupuesto->agotado())
                    {
                        return mejor_movimiento;
                    }
                }
            }
        }
    }

    return mejor_movimiento;
}

std::optional<Movimiento> buscar_mejor_swap(const PuertoPtr& puerto)
{
    return buscar_mejor_swap_con_presupuesto(puerto, nullptr);
}

// ---------------------------------------------------------------------------
// busqueda_local
// ---------------------------------------------------------------------------

PuertoPtr busqueda_local(const PuertoPtr& puerto,
                         bool usar_swap,
                         std::optional<long long> max_iteraciones,
                         std::optional<long long> max_evaluaciones)
{
    if (puerto == nullptr)
    {
        throw std::invalid_argument(
            "La busqueda local necesita un puerto valido.");
    }

    if (max_iteraciones.has_value() && max_iteraciones.value() < 0)
    {
        throw std::invalid_argument("max_iteraciones no puede ser negativo.");
    }

    if (max_evaluaciones.has_value() && max_evaluaciones.value() < 0)
    {
        throw std::invalid_argument("max_evaluaciones no puede ser negativo.");
    }

    long long iteraciones = 0;
    PresupuestoEvaluaciones presupuesto;
    presupuesto.maximo = max_evaluaciones;

    std::set<std::string> estados_visitados;
    estados_visitados.insert(clave_estado(puerto));

    while (!max_iteraciones.has_value()
           || iteraciones < max_iteraciones.value())
    {
        if (presupuesto.agotado())
        {
            break;
        }

        std::optional<Movimiento> movimiento =
            buscar_mejor_relocate_con_presupuesto(puerto, &presupuesto);

        if (!movimiento.has_value() && usar_swap && !presupuesto.agotado())
        {
            movimiento =
                buscar_mejor_swap_con_presupuesto(puerto, &presupuesto);
        }

        if (!movimiento.has_value())
        {
            break;
        }

        aplicar_movimiento(puerto, movimiento.value());
        iteraciones += 1;

        if (!estados_visitados.insert(clave_estado(puerto)).second)
        {
            break;
        }
    }

    return puerto;
}

// ---------------------------------------------------------------------------
// estado_sin_barco
// ---------------------------------------------------------------------------

static std::optional<EstadoAmarra> estado_sin_barco(const AmarraPtr& amarra,
                                                    const BarcoPtr& barco)
{
    std::optional<ResultadoSalida> resultado = amarra->calcular_salida(barco);

    if (!resultado.has_value())
    {
        return std::nullopt;
    }

    EstadoAmarra estado;
    estado.barcos = resultado->barcos;
    estado.tiempo_total = resultado->tiempo_total;
    estado.tiempo_desperdiciado = resultado->tiempo_desperdiciado;
    estado.tiempo_barco = resultado->tiempo_barco;

    return estado;
}

// ---------------------------------------------------------------------------
// insertar_en_estado: simula una insercion sobre un estado temporal
// ---------------------------------------------------------------------------

static std::optional<EstadoAmarra> insertar_en_estado(
    const AmarraPtr& amarra_original,
    const EstadoAmarra& estado,
    const BarcoPtr& barco,
    std::size_t posicion)
{
    // No se clona el puerto: los objetos Barco y las mareas son inmutables
    // para esta busqueda. Solo se copian las listas que el calculo puede
    // reemplazar.
    Amarra amarra_temporal(amarra_original->ID, std::vector<MareaPtr>());

    amarra_temporal.mareas = amarra_original->mareas;
    amarra_temporal.barcos = estado.barcos;
    amarra_temporal.tiempo_total = estado.tiempo_total;
    amarra_temporal.tiempo_desperdiciado = estado.tiempo_desperdiciado;
    amarra_temporal.tiempo_barco = estado.tiempo_barco;

    std::optional<ResultadoEntrada> resultado =
        amarra_temporal.calcular_entrada(barco, posicion);

    if (!resultado.has_value())
    {
        return std::nullopt;
    }

    std::vector<BarcoPtr> barcos = estado.barcos;
    barcos.insert(
        barcos.begin() + static_cast<std::ptrdiff_t>(posicion),
        barco);

    EstadoAmarra nuevo_estado;
    nuevo_estado.barcos = barcos;
    nuevo_estado.tiempo_total = resultado->tiempo_total;
    nuevo_estado.tiempo_desperdiciado = resultado->tiempo_desperdiciado;
    nuevo_estado.tiempo_barco = resultado->tiempo_barco;

    return nuevo_estado;
}

// ---------------------------------------------------------------------------
// evaluar_reemplazos
//
// OJO: el Python acumula el desperdicio con += arrancando en el int 0, NO con
// sum(), asi que aca la suma queda ingenua a proposito (evaluar_solucion si
// usa sum() y por eso usa suma_python).
// ---------------------------------------------------------------------------

static Evaluacion evaluar_reemplazos(const PuertoPtr& puerto,
                                     const AmarraPtr& amarra_a,
                                     const EstadoAmarra& estado_a,
                                     const AmarraPtr& amarra_b,
                                     const EstadoAmarra& estado_b)
{
    std::vector<double> tiempos;
    tiempos.reserve(puerto->amarras.size());

    double desperdicio = 0.0;

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        const EstadoAmarra* estado = nullptr;

        if (amarra == amarra_a)
        {
            estado = &estado_a;
        }
        else if (amarra == amarra_b)
        {
            estado = &estado_b;
        }

        if (estado == nullptr)
        {
            tiempos.push_back(amarra->tiempo_total);
            desperdicio += amarra->tiempo_desperdiciado;
        }
        else
        {
            tiempos.push_back(estado->tiempo_total);
            desperdicio += estado->tiempo_desperdiciado;
        }
    }

    Evaluacion evaluacion;
    evaluacion.tiempos = ordenar_descendente(tiempos);
    evaluacion.desperdicio = desperdicio;

    return evaluacion;
}

// ---------------------------------------------------------------------------
// aplicar_movimiento: aplica atomicamente los dos estados ya validados
// ---------------------------------------------------------------------------

static void aplicar_movimiento(const PuertoPtr& puerto,
                               const Movimiento& movimiento)
{
    aplicar_estado(movimiento.amarra_1, movimiento.estado_1);
    aplicar_estado(movimiento.amarra_2, movimiento.estado_2);
    puerto->actualizar_costes_amarras();
}

static void aplicar_estado(const AmarraPtr& amarra,
                           const EstadoAmarra& estado)
{
    amarra->barcos = estado.barcos;
    amarra->tiempo_total = estado.tiempo_total;
    amarra->tiempo_desperdiciado = estado.tiempo_desperdiciado;
    amarra->tiempo_barco = estado.tiempo_barco;
}
