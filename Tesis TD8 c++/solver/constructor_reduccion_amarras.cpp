#include "constructor_reduccion_amarras.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <unordered_map>

// ---------------------------------------------------------------------------
// suma_python: equivalente exacto de sum(...) sobre floats en Python >= 3.12
//
// CPython usa summation compensada de Neumaier en sum() cuando los valores son
// floats, asi que un acumulador ingenuo (res += x) da un resultado distinto en
// los ultimos bits. Esa diferencia alcanza para cambiar el desempate entre dos
// amarras candidatas con el mismo coste, asi que hay que replicar el algoritmo
// tal cual para obtener los mismos resultados que la version de Python.
// ---------------------------------------------------------------------------

static double suma_python(const std::vector<double>& valores)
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

// ---------------------------------------------------------------------------
// clonar_puerto: equivalente a copy.deepcopy(puerto)
//
// Python mantiene un memo durante el deepcopy, asi que el mismo objeto Barco
// referenciado desde puerto.barcos y desde amarra.barcos se copia UNA sola vez
// y las dos listas apuntan a la misma copia. Aca se replica eso con mapas de
// original -> copia.
// ---------------------------------------------------------------------------

PuertoPtr clonar_puerto(const PuertoPtr& puerto)
{
    if (puerto == nullptr)
    {
        return nullptr;
    }

    std::unordered_map<Barco*, BarcoPtr> memo_barcos;
    std::unordered_map<Marea*, MareaPtr> memo_mareas;

    PuertoPtr copia = std::make_shared<Puerto>(
        0,
        std::vector<std::pair<int, double>>(),
        std::vector<std::tuple<int, double, double>>());

    // Mareas
    copia->mareas.clear();
    copia->mareas.reserve(puerto->mareas.size());

    for (const MareaPtr& marea : puerto->mareas)
    {
        MareaPtr nueva = std::make_shared<Marea>(
            marea->ID,
            marea->inicio,
            marea->fin);

        memo_mareas[marea.get()] = nueva;
        copia->mareas.push_back(nueva);
    }

    // Barcos del puerto
    copia->barcos.clear();
    copia->barcos.reserve(puerto->barcos.size());

    for (const BarcoPtr& barco : puerto->barcos)
    {
        BarcoPtr nuevo = std::make_shared<Barco>(
            barco->ID,
            barco->tiempo_servicio);

        memo_barcos[barco.get()] = nuevo;
        copia->barcos.push_back(nuevo);
    }

    // Amarras
    std::unordered_map<Amarra*, AmarraPtr> memo_amarras;

    copia->amarras.clear();
    copia->amarras.reserve(puerto->amarras.size());

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        AmarraPtr nueva = std::make_shared<Amarra>(
            amarra->ID,
            copia->mareas);

        nueva->tiempo_total = amarra->tiempo_total;
        nueva->tiempo_desperdiciado = amarra->tiempo_desperdiciado;
        nueva->tiempo_barco = amarra->tiempo_barco;
        nueva->mareas = amarra->mareas;

        nueva->barcos.reserve(amarra->barcos.size());

        for (const BarcoPtr& barco : amarra->barcos)
        {
            std::unordered_map<Barco*, BarcoPtr>::iterator it =
                memo_barcos.find(barco.get());

            if (it != memo_barcos.end())
            {
                nueva->barcos.push_back(it->second);
            }
            else
            {
                // Un barco que no esta en puerto.barcos: lo copio igual
                BarcoPtr nuevo_barco = std::make_shared<Barco>(
                    barco->ID,
                    barco->tiempo_servicio);

                memo_barcos[barco.get()] = nuevo_barco;
                nueva->barcos.push_back(nuevo_barco);
            }
        }

        memo_amarras[amarra.get()] = nueva;
        copia->amarras.push_back(nueva);
    }

    // Estado global
    copia->cantidad_barcos_colocados = puerto->cantidad_barcos_colocados;
    copia->cantidad_barcos_no_colocados = puerto->cantidad_barcos_no_colocados;

    // Las amarras de menor / mayor coste apuntan a las copias
    AmarraPtr menor_total = nullptr;
    AmarraPtr menor_desperdicio = nullptr;
    AmarraPtr mayor_total = nullptr;
    AmarraPtr mayor_desperdicio = nullptr;

    if (puerto->amarra_de_menor_coste.first != nullptr)
    {
        menor_total = memo_amarras[puerto->amarra_de_menor_coste.first.get()];
    }

    if (puerto->amarra_de_menor_coste.second != nullptr)
    {
        menor_desperdicio =
            memo_amarras[puerto->amarra_de_menor_coste.second.get()];
    }

    if (puerto->amarra_de_mayor_coste.first != nullptr)
    {
        mayor_total = memo_amarras[puerto->amarra_de_mayor_coste.first.get()];
    }

    if (puerto->amarra_de_mayor_coste.second != nullptr)
    {
        mayor_desperdicio =
            memo_amarras[puerto->amarra_de_mayor_coste.second.get()];
    }

    copia->amarra_de_menor_coste = std::make_pair(menor_total,
                                                  menor_desperdicio);
    copia->amarra_de_mayor_coste = std::make_pair(mayor_total,
                                                  mayor_desperdicio);

    return copia;
}

// ---------------------------------------------------------------------------
// constructor_reduccion_amarras
// ---------------------------------------------------------------------------

PuertoPtr constructor_reduccion_amarras(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    DiagnosticoConstruccion* diagnostico)
{
    int cantidad_amarras_objetivo = amarras;

    // Dejo el diagnostico en "fracaso" y lo voy corrigiendo: si salgo por
    // cualquier return intermedio, el llamador igual recibe algo coherente.
    if (diagnostico != nullptr)
    {
        *diagnostico = DiagnosticoConstruccion();
        diagnostico->amarras_objetivo = cantidad_amarras_objetivo;
        diagnostico->motivo = "No se pudo bajar a la cantidad de amarras "
                              "pedida por falta de mareas: al liberar una "
                              "amarra, sus barcos no entran en ninguna de las "
                              "otras.";
    }

    /*
    mareas_2 = mareas.copy()

    desplazamiento = mareas[-1][2]

    for id_marea, inicio, fin in mareas:

        mareas_2.append(
            (
                id_marea + len(mareas),
                inicio + desplazamiento,
                fin + desplazamiento
            )
        )
    */

    // Creo inicialmente una amarra por cada barco
    PuertoPtr puerto = std::make_shared<Puerto>(
        static_cast<int>(barcos.size()),
        barcos,
        mareas);

    // Como hay una amarra por barco, asigno directamente
    // barco i -> amarra i
    for (std::size_t i = 0; i < puerto->barcos.size(); ++i)
    {
        BarcoPtr barco = puerto->barcos[i];
        AmarraPtr amarra = puerto->amarras[i];

        if (!amarra->agregar_barco(barco))
        {
            if (diagnostico != nullptr)
            {
                std::ostringstream motivo;
                motivo << "El barco " << barco->ID << " (tiempo de servicio "
                       << barco->tiempo_servicio << ") no entra en ninguna "
                       << "marea, ni siquiera solo en una amarra vacia. "
                       << "La instancia no tiene solucion.";
                diagnostico->motivo = motivo.str();
            }

            return nullptr;
        }
    }

    // Actualizo el estado global una sola vez
    puerto->cantidad_barcos_colocados =
        static_cast<int>(puerto->barcos.size());
    puerto->cantidad_barcos_no_colocados = 0;

    puerto->actualizar_costes_amarras();

    // Voy reduciendo la cantidad de amarras
    while (static_cast<int>(puerto->amarras.size()) >
           cantidad_amarras_objetivo)
    {
        // Selecciono que amarra borrar
        AmarraPtr amarra_a_borrar = seleccionar_amarra_a_borrar(puerto);

        if (amarra_a_borrar == nullptr)
        {
            break;
        }

        // La borro y recupero sus barcos
        std::optional<std::vector<BarcoPtr>> barcos_a_reubicar =
            puerto->borrar_amarra(amarra_a_borrar);

        // Reubico los barcos
        if (!asignacion_de_barcos(puerto, barcos_a_reubicar.value()))
        {
            return nullptr;
        }
    }

    if (diagnostico != nullptr)
    {
        diagnostico->hay_solucion = true;
        diagnostico->amarras_obtenidas = puerto->amarras.size();
        diagnostico->objetivo_alcanzado =
            static_cast<int>(puerto->amarras.size())
                <= cantidad_amarras_objetivo;

        if (diagnostico->objetivo_alcanzado)
        {
            diagnostico->motivo = "Se alcanzo la cantidad de amarras pedida.";
        }
        else
        {
            std::ostringstream motivo;
            motivo << "No se pudo bajar de " << puerto->amarras.size()
                   << " a " << cantidad_amarras_objetivo << " amarras por "
                   << "falta de mareas: para borrar una amarra mas hay que "
                   << "mover todos sus barcos a las otras, y esos barcos no "
                   << "entran porque cada uno solo puede salir durante una "
                   << "marea.";
            diagnostico->motivo = motivo.str();
        }
    }

    return puerto;
}

// ---------------------------------------------------------------------------
// seleccionar_amarra_a_borrar
// ---------------------------------------------------------------------------

AmarraPtr seleccionar_amarra_a_borrar(const PuertoPtr& puerto)
{
    std::optional<std::size_t> indice_mejor_amarra = std::nullopt;
    std::optional<double> mejor_coste = std::nullopt;

    for (std::size_t indice_amarra = 0;
         indice_amarra < puerto->amarras.size();
         ++indice_amarra)
    {
        // Cada candidata se evalua sobre una copia independiente del puerto.
        PuertoPtr puerto_simulado = clonar_puerto(puerto);
        AmarraPtr amarra_simulada = puerto_simulado->amarras[indice_amarra];

        std::optional<std::vector<BarcoPtr>> barcos_a_reubicar =
            puerto_simulado->borrar_amarra(amarra_simulada);

        if (!asignacion_de_barcos(puerto_simulado, barcos_a_reubicar.value()))
        {
            continue;
        }

        std::vector<double> desperdicios;
        desperdicios.reserve(puerto_simulado->amarras.size());

        for (const AmarraPtr& amarra : puerto_simulado->amarras)
        {
            desperdicios.push_back(amarra->tiempo_desperdiciado);
        }

        double coste_amarra = suma_python(desperdicios);

        if (!mejor_coste.has_value() || coste_amarra < mejor_coste.value())
        {
            mejor_coste = coste_amarra;
            indice_mejor_amarra = indice_amarra;
        }
    }

    if (!indice_mejor_amarra.has_value())
    {
        return nullptr;
    }

    return puerto->amarras[indice_mejor_amarra.value()];
}

// ---------------------------------------------------------------------------
// asignacion_de_barcos
// ---------------------------------------------------------------------------

bool asignacion_de_barcos(const PuertoPtr& puerto,
                          const std::vector<BarcoPtr>& barcos_a_reubicar)
{
    std::vector<BarcoPtr> barcos_pendientes = barcos_a_reubicar;

    while (!barcos_pendientes.empty())
    {
        BarcoPtr mejor_barco = nullptr;
        AmarraPtr mejor_amarra = nullptr;
        std::optional<std::size_t> mejor_posicion = std::nullopt;
        std::optional<double> mayor_regret = std::nullopt;

        for (const BarcoPtr& barco : barcos_pendientes)
        {
            std::vector<Alternativa> alternativas =
                alternativas_para_barco(puerto, barco);

            // Agregar barcos no puede recuperar una alternativa inexistente.
            if (alternativas.empty())
            {
                return false;
            }

            const Alternativa& mejor_alternativa = alternativas[0];

            double regret;

            if (alternativas.size() == 1)
            {
                regret = std::numeric_limits<double>::infinity();
            }
            else
            {
                regret = alternativas[1].desperdicio_barco
                         - mejor_alternativa.desperdicio_barco;
            }

            if (!mayor_regret.has_value() || regret > mayor_regret.value())
            {
                mejor_barco = barco;
                mejor_amarra = mejor_alternativa.amarra;
                mejor_posicion = mejor_alternativa.posicion;
                mayor_regret = regret;
            }
        }

        // Ningun barco pendiente puede ser colocado
        if (mejor_barco == nullptr)
        {
            return false;
        }

        // Coloco realmente el barco elegido
        if (!puerto->agregar_barco(mejor_amarra, mejor_barco, mejor_posicion))
        {
            return false;
        }

        std::vector<BarcoPtr>::iterator it = std::find(
            barcos_pendientes.begin(),
            barcos_pendientes.end(),
            mejor_barco);

        if (it != barcos_pendientes.end())
        {
            barcos_pendientes.erase(it);
        }
    }

    return true;
}

// ---------------------------------------------------------------------------
// mejor_amarra_para_barco
// ---------------------------------------------------------------------------

std::optional<MejorAmarra> mejor_amarra_para_barco(const PuertoPtr& puerto,
                                                   const BarcoPtr& barco)
{
    std::vector<Alternativa> alternativas =
        alternativas_para_barco(puerto, barco);

    if (alternativas.empty())
    {
        return std::nullopt;
    }

    const Alternativa& primera = alternativas[0];

    MejorAmarra resultado;
    resultado.amarra = primera.amarra;
    resultado.tiempo_total = primera.tiempo_total;
    resultado.desperdicio = primera.desperdicio_barco;
    resultado.posicion = primera.posicion;

    return resultado;
}

// ---------------------------------------------------------------------------
// alternativas_para_barco
// ---------------------------------------------------------------------------

std::vector<Alternativa> alternativas_para_barco(const PuertoPtr& puerto,
                                                 const BarcoPtr& barco)
{
    std::vector<Alternativa> alternativas;

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        for (std::size_t posicion = 0;
             posicion <= amarra->barcos.size();
             ++posicion)
        {
            std::optional<CosteAmarra> resultado =
                puerto->consulta_agregar_barco(amarra, barco, posicion);

            // El barco no puede entrar en esta posicion.
            if (!resultado.has_value())
            {
                continue;
            }

            double tiempo_total = resultado->tiempo_total;
            double tiempo_desperdiciado_total = resultado->tiempo_desperdiciado;

            // La insercion puede incluso reducir el desperdicio existente.
            double desperdicio_barco = tiempo_desperdiciado_total
                                       - amarra->tiempo_desperdiciado;

            Alternativa alternativa;
            alternativa.amarra = amarra;
            alternativa.posicion = posicion;
            alternativa.tiempo_total = tiempo_total;
            alternativa.desperdicio_barco = desperdicio_barco;

            alternativas.push_back(alternativa);
        }
    }

    // stable_sort es estable: los empates conservan el orden de amarras y
    // posiciones (igual que el sort de Python).
    std::stable_sort(
        alternativas.begin(),
        alternativas.end(),
        [](const Alternativa& a, const Alternativa& b)
        {
            return a.desperdicio_barco < b.desperdicio_barco;
        });

    return alternativas;
}

// ---------------------------------------------------------------------------
// diagnostico_mareas
// ---------------------------------------------------------------------------

std::string diagnostico_mareas(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas)
{
    std::ostringstream texto;

    if (barcos.empty() || mareas.empty())
    {
        texto << "  La instancia no tiene barcos o no tiene mareas.";
        return texto.str();
    }

    // Rango de tiempos de servicio
    double barco_min = barcos[0].second;
    double barco_max = barcos[0].second;

    for (const std::pair<int, double>& barco : barcos)
    {
        barco_min = std::min(barco_min, barco.second);
        barco_max = std::max(barco_max, barco.second);
    }

    // Hueco mas grande entre el fin de una marea y el inicio de la siguiente.
    // Un barco que arranca justo cuando termina una marea tiene que terminar
    // dentro de la siguiente, asi que ese hueco es el margen real que tiene.
    double hueco_max = 0.0;
    double fin_anterior = 0.0;

    for (const std::tuple<int, double, double>& marea : mareas)
    {
        double inicio = std::get<1>(marea);

        hueco_max = std::max(hueco_max, inicio - fin_anterior);
        fin_anterior = std::get<2>(marea);
    }

    texto << "  Mareas: " << mareas.size()
          << " (la ultima termina en t=" << fin_anterior << ")\n";
    texto << "  Hueco mas grande entre mareas: " << hueco_max << "\n";
    texto << "  Tiempo de servicio de los barcos: entre " << barco_min
          << " y " << barco_max << "\n";

    if (hueco_max < barco_min)
    {
        texto << "  --> Ningun barco entra en un hueco entre mareas (el mas "
              << "corto tarda " << barco_min << " y el hueco mas grande es "
              << hueco_max << "). Cada barco tiene que esperar a una marea "
              << "para poder salir, asi que cada amarra atiende muy pocos "
              << "barcos y hacen falta mas amarras.\n";
    }

    texto << "  Probá con mas mareas, con un factor mas chico, o con barcos "
          << "mas cortos.";

    return texto.str();
}
