#include "objetos.hpp"

#include <algorithm>
#include <functional>
#include <ostream>
#include <sstream>

// ---------------------------------------------------------------------------
// Barco
// ---------------------------------------------------------------------------

Barco::Barco(int id, double tiempo_servicio)
    : ID(id), tiempo_servicio(tiempo_servicio)
{
}

// ---------------------------------------------------------------------------
// Marea
// ---------------------------------------------------------------------------

Marea::Marea(int id, double inicio, double fin)
    : ID(id), inicio(inicio), fin(fin)
{
}

// ---------------------------------------------------------------------------
// Amarra
// ---------------------------------------------------------------------------

Amarra::Amarra(int id, const std::vector<MareaPtr>& mareas)
    : ID(id),
      barcos(),
      tiempo_barco(),
      tiempo_total(0.0),
      tiempo_desperdiciado(0.0),
      mareas(setear_mareas(mareas))
{
}

std::vector<std::pair<double, double>> Amarra::setear_mareas(
    const std::vector<MareaPtr>& mareas)
{
    std::vector<std::pair<double, double>> res;
    res.reserve(mareas.size());

    for (const MareaPtr& marea : mareas)
    {
        res.emplace_back(marea->inicio, marea->fin);
    }

    return res;
}

bool Amarra::barco_entra(const BarcoPtr& barco) const
{
    std::optional<ResultadoEntrada> tiempos = calcular_entrada(barco);

    if (!tiempos.has_value())
    {
        return false;
    }

    return true;
}

bool Amarra::barco_sale(const BarcoPtr& barco) const
{
    for (const BarcoPtr& i : barcos)
    {
        if (i->ID == barco->ID)
        {
            return true;
        }
    }

    return false;
}

std::optional<ResultadoEntrada> Amarra::calcular_entrada(
    const BarcoPtr& barco,
    std::optional<std::size_t> pos_opt) const
{
    // Si no pasan posicion, agrego al final como hacia antes
    std::size_t pos = pos_opt.value_or(barcos.size());

    // Posicion invalida (pos es sin signo, asi que solo hay que mirar el limite
    // superior)
    if (pos > barcos.size())
    {
        return std::nullopt;
    }

    // Mantengo los tiempos de los barcos anteriores a pos
    std::vector<InfoBarco> tiempo_barco_nuevo(
        tiempo_barco.begin(),
        tiempo_barco.begin() + static_cast<std::ptrdiff_t>(pos));

    // Busco desde que tiempo tengo que empezar a recalcular
    double tiempo_total_nuevo = 0.0;
    double tiempo_desperdiciado_nuevo = 0.0;

    if (pos != 0)
    {
        const InfoBarco& anterior = tiempo_barco[pos - 1];

        tiempo_total_nuevo = anterior.hora_entrada + anterior.tiempo_en_amarra;

        tiempo_desperdiciado_nuevo = 0.0;

        for (const InfoBarco& info : tiempo_barco_nuevo)
        {
            tiempo_desperdiciado_nuevo += info.desperdicio;
        }
    }

    // El nuevo barco va primero y despues todos los que desplazo
    std::vector<BarcoPtr> barcos_a_calcular;
    barcos_a_calcular.reserve(barcos.size() - pos + 1);
    barcos_a_calcular.push_back(barco);
    barcos_a_calcular.insert(
        barcos_a_calcular.end(),
        barcos.begin() + static_cast<std::ptrdiff_t>(pos),
        barcos.end());

    for (const BarcoPtr& b : barcos_a_calcular)
    {
        double tiempo_min = b->tiempo_servicio + tiempo_total_nuevo;
        double tiempo_tardado = tiempo_min;

        bool encontro_marea = false;

        for (const std::pair<double, double>& marea : mareas)
        {
            double inicio = marea.first;
            double fin = marea.second;

            if (inicio <= tiempo_min && tiempo_min <= fin)
            {
                encontro_marea = true;
                break;
            }

            if (tiempo_min < inicio)
            {
                tiempo_tardado = inicio;
                encontro_marea = true;
                break;
            }
        }

        if (!encontro_marea)
        {
            return std::nullopt;
        }

        double desperdicio = tiempo_tardado - tiempo_min;

        InfoBarco info_barco;
        info_barco.id = b->ID;
        info_barco.tiempo_en_amarra = tiempo_tardado - tiempo_total_nuevo;
        info_barco.desperdicio = desperdicio;
        info_barco.hora_entrada = tiempo_total_nuevo;

        tiempo_barco_nuevo.push_back(info_barco);

        tiempo_total_nuevo = tiempo_tardado;
        tiempo_desperdiciado_nuevo += desperdicio;
    }

    ResultadoEntrada resultado;
    resultado.tiempo_total = tiempo_total_nuevo;
    resultado.tiempo_desperdiciado = tiempo_desperdiciado_nuevo;
    resultado.tiempo_barco = std::move(tiempo_barco_nuevo);

    return resultado;
}

std::optional<ResultadoSalida> Amarra::calcular_salida(
    const BarcoPtr& barco) const
{
    if (!barco_sale(barco))
    {
        return std::nullopt;
    }

    // Busco la posicion del barco que quiero sacar
    std::size_t pos = 0;

    while (barcos[pos]->ID != barco->ID)
    {
        pos += 1;
    }

    // Copio los barcos que van a quedar
    std::vector<BarcoPtr> barcos_nuevos;
    barcos_nuevos.reserve(barcos.size() - 1);
    barcos_nuevos.insert(
        barcos_nuevos.end(),
        barcos.begin(),
        barcos.begin() + static_cast<std::ptrdiff_t>(pos));
    barcos_nuevos.insert(
        barcos_nuevos.end(),
        barcos.begin() + static_cast<std::ptrdiff_t>(pos + 1),
        barcos.end());

    // Copio los tiempos de los barcos ANTERIORES
    std::vector<InfoBarco> tiempo_barco_nuevo(
        tiempo_barco.begin(),
        tiempo_barco.begin() + static_cast<std::ptrdiff_t>(pos));

    // -----------------------------------
    // Estado desde donde empiezo a recalcular
    // -----------------------------------

    double tiempo_total_nuevo = 0.0;
    double tiempo_desperdiciado_nuevo = 0.0;

    if (pos != 0)
    {
        // Barco anterior al que saco
        const InfoBarco& anterior = tiempo_barco[pos - 1];

        double tiempo_en_amarra = anterior.tiempo_en_amarra;
        double hora_entrada = anterior.hora_entrada;

        // Momento en que salio el barco anterior
        tiempo_total_nuevo = hora_entrada + tiempo_en_amarra;

        // Mantengo el desperdicio de los barcos anteriores
        tiempo_desperdiciado_nuevo = 0.0;

        for (const InfoBarco& info : tiempo_barco_nuevo)
        {
            tiempo_desperdiciado_nuevo += info.desperdicio;
        }
    }

    // -----------------------------------
    // Recalculo SOLO desde el barco siguiente
    // -----------------------------------

    for (std::size_t i = pos + 1; i < barcos.size(); ++i)
    {
        const BarcoPtr& b = barcos[i];

        double tiempo_min = tiempo_total_nuevo + b->tiempo_servicio;
        double tiempo_tardado = tiempo_min;

        bool encontro_marea = false;

        for (const std::pair<double, double>& marea : mareas)
        {
            double inicio = marea.first;
            double fin = marea.second;

            if (inicio <= tiempo_min && tiempo_min <= fin)
            {
                encontro_marea = true;
                break;
            }

            if (tiempo_min < inicio)
            {
                tiempo_tardado = inicio;
                encontro_marea = true;
                break;
            }
        }

        if (!encontro_marea)
        {
            return std::nullopt;
        }

        double desperdicio = tiempo_tardado - tiempo_min;

        InfoBarco info_barco;
        info_barco.id = b->ID;
        info_barco.tiempo_en_amarra = tiempo_tardado - tiempo_total_nuevo;
        info_barco.desperdicio = desperdicio;
        info_barco.hora_entrada = tiempo_total_nuevo;

        tiempo_barco_nuevo.push_back(info_barco);

        tiempo_total_nuevo = tiempo_tardado;
        tiempo_desperdiciado_nuevo += desperdicio;
    }

    // La respuesta que da es la siguiente: barcos (lista de objetos barco) y
    // tiempo_barco (lista de la info de cada barco, como el atributo del objeto
    // amarra)
    ResultadoSalida resultado;
    resultado.barcos = std::move(barcos_nuevos);
    resultado.tiempo_total = tiempo_total_nuevo;
    resultado.tiempo_desperdiciado = tiempo_desperdiciado_nuevo;
    resultado.tiempo_barco = std::move(tiempo_barco_nuevo);

    return resultado;
}

bool Amarra::borrar_barco(const BarcoPtr& barco)
{
    std::optional<ResultadoSalida> resultado = calcular_salida(barco);

    if (!resultado.has_value())
    {
        return false;
    }

    barcos = std::move(resultado->barcos);
    tiempo_total = resultado->tiempo_total;
    tiempo_desperdiciado = resultado->tiempo_desperdiciado;
    tiempo_barco = std::move(resultado->tiempo_barco);

    return true;
}

bool Amarra::agregar_barco(const BarcoPtr& barco,
                           std::optional<std::size_t> pos_opt)
{
    std::size_t pos = pos_opt.value_or(barcos.size());

    std::optional<ResultadoEntrada> tiempos = calcular_entrada(barco, pos);

    if (!tiempos.has_value())
    {
        return false;
    }

    barcos.insert(barcos.begin() + static_cast<std::ptrdiff_t>(pos), barco);

    tiempo_total = tiempos->tiempo_total;
    tiempo_desperdiciado = tiempos->tiempo_desperdiciado;
    tiempo_barco = std::move(tiempos->tiempo_barco);

    return true;
}

// ---------------------------------------------------------------------------
// Puerto
// ---------------------------------------------------------------------------

Puerto::Puerto(int cantidad_amarras,
               const std::vector<std::pair<int, double>>& barcos,
               const std::vector<std::tuple<int, double, double>>& mareas)
    : mareas(),
      amarras(),
      barcos(),
      amarra_de_menor_coste(nullptr, nullptr),
      amarra_de_mayor_coste(nullptr, nullptr),
      cantidad_barcos_colocados(0),
      cantidad_barcos_no_colocados(0)
{
    settear_mareas(mareas);
    settear_amarras(cantidad_amarras);
    settear_barcos(barcos);
}

bool Puerto::contiene_amarra(const AmarraPtr& amarra) const
{
    return std::find(amarras.begin(), amarras.end(), amarra) != amarras.end();
}

void Puerto::settear_mareas(
    const std::vector<std::tuple<int, double, double>>& mareas_entrada)
{
    mareas.clear();

    for (const std::tuple<int, double, double>& t : mareas_entrada)
    {
        int id_marea = std::get<0>(t);
        double inicio = std::get<1>(t);
        double fin = std::get<2>(t);

        mareas.push_back(std::make_shared<Marea>(id_marea, inicio, fin));
    }
}

void Puerto::settear_amarras(int cantidad_amarras)
{
    amarras.clear();

    for (int i = 0; i < cantidad_amarras; ++i)
    {
        amarras.push_back(std::make_shared<Amarra>(i + 1, mareas));
    }

    actualizar_costes_amarras();
}

void Puerto::settear_barcos(
    const std::vector<std::pair<int, double>>& barcos_entrada)
{
    barcos.clear();

    for (const std::pair<int, double>& p : barcos_entrada)
    {
        barcos.push_back(std::make_shared<Barco>(p.first, p.second));
    }

    cantidad_barcos_colocados = 0;
    cantidad_barcos_no_colocados = static_cast<int>(barcos.size());
}

void Puerto::actualizar_costes_amarras()
{
    if (amarras.empty())
    {
        amarra_de_menor_coste = std::make_pair(nullptr, nullptr);
        amarra_de_mayor_coste = std::make_pair(nullptr, nullptr);
        return;
    }

    AmarraPtr menor_tiempo_total = amarras[0];
    AmarraPtr menor_tiempo_desperdiciado = amarras[0];

    AmarraPtr mayor_tiempo_total = amarras[0];
    AmarraPtr mayor_tiempo_desperdiciado = amarras[0];

    for (const AmarraPtr& amarra : amarras)
    {
        if (amarra->tiempo_total < menor_tiempo_total->tiempo_total)
        {
            menor_tiempo_total = amarra;
        }

        if (amarra->tiempo_desperdiciado <
            menor_tiempo_desperdiciado->tiempo_desperdiciado)
        {
            menor_tiempo_desperdiciado = amarra;
        }

        if (amarra->tiempo_total > mayor_tiempo_total->tiempo_total)
        {
            mayor_tiempo_total = amarra;
        }

        if (amarra->tiempo_desperdiciado >
            mayor_tiempo_desperdiciado->tiempo_desperdiciado)
        {
            mayor_tiempo_desperdiciado = amarra;
        }
    }

    amarra_de_menor_coste = std::make_pair(
        menor_tiempo_total,
        menor_tiempo_desperdiciado);

    amarra_de_mayor_coste = std::make_pair(
        mayor_tiempo_total,
        mayor_tiempo_desperdiciado);
}

void Puerto::agregar_amarra()
{
    int id = static_cast<int>(amarras.size()) + 1;

    AmarraPtr nueva_amarra = std::make_shared<Amarra>(id, mareas);

    amarras.push_back(nueva_amarra);

    actualizar_costes_amarras();
}

std::optional<std::vector<BarcoPtr>> Puerto::borrar_amarra(
    const AmarraPtr& amarra)
{
    if (!contiene_amarra(amarra))
    {
        return std::nullopt;
    }

    std::vector<BarcoPtr> barcos_de_la_amarra = amarra->barcos;

    amarras.erase(std::find(amarras.begin(), amarras.end(), amarra));

    // Actualizo los IDs para que vayan de 1 a cantidad de amarras
    for (std::size_t i = 0; i < amarras.size(); ++i)
    {
        amarras[i]->ID = static_cast<int>(i) + 1;
    }

    // Actualizo cantidad de barcos colocados
    cantidad_barcos_colocados = 0;

    for (const AmarraPtr& a : amarras)
    {
        cantidad_barcos_colocados += static_cast<int>(a->barcos.size());
    }

    // Los que no estan en ninguna amarra son los no colocados
    cantidad_barcos_no_colocados =
        static_cast<int>(barcos.size()) - cantidad_barcos_colocados;

    actualizar_costes_amarras();

    return barcos_de_la_amarra;
}

std::optional<CosteAmarra> Puerto::consulta_agregar_barco(
    const AmarraPtr& amarra,
    const BarcoPtr& barco,
    std::optional<std::size_t> pos) const
{
    if (!contiene_amarra(amarra))
    {
        return std::nullopt;
    }

    std::optional<ResultadoEntrada> resultado =
        amarra->calcular_entrada(barco, pos);

    if (!resultado.has_value())
    {
        return std::nullopt;
    }

    CosteAmarra coste;
    coste.tiempo_total = resultado->tiempo_total;
    coste.tiempo_desperdiciado = resultado->tiempo_desperdiciado;

    return coste;
}

std::optional<CosteAmarra> Puerto::consulta_borrar_barco(
    const AmarraPtr& amarra,
    const BarcoPtr& barco) const
{
    if (!contiene_amarra(amarra))
    {
        return std::nullopt;
    }

    std::optional<ResultadoSalida> resultado = amarra->calcular_salida(barco);

    if (!resultado.has_value())
    {
        return std::nullopt;
    }

    CosteAmarra coste;
    coste.tiempo_total = resultado->tiempo_total;
    coste.tiempo_desperdiciado = resultado->tiempo_desperdiciado;

    return coste;
}

bool Puerto::agregar_barco(const AmarraPtr& amarra,
                           const BarcoPtr& barco,
                           std::optional<std::size_t> pos)
{
    if (!contiene_amarra(amarra))
    {
        return false;
    }

    if (!amarra->agregar_barco(barco, pos))
    {
        return false;
    }

    cantidad_barcos_colocados += 1;
    cantidad_barcos_no_colocados -= 1;

    actualizar_costes_amarras();

    return true;
}

bool Puerto::borrar_barco(const AmarraPtr& amarra, const BarcoPtr& barco)
{
    if (!contiene_amarra(amarra))
    {
        return false;
    }

    if (!amarra->borrar_barco(barco))
    {
        return false;
    }

    cantidad_barcos_colocados -= 1;
    cantidad_barcos_no_colocados += 1;

    actualizar_costes_amarras();

    return true;
}

std::optional<ResultadoRelocate> Puerto::consulta_relocate(
    const AmarraPtr& amarra_origen,
    const BarcoPtr& barco,
    const AmarraPtr& amarra_destino,
    std::optional<std::size_t> pos) const
{
    // Las amarras tienen que pertenecer al puerto
    if (!contiene_amarra(amarra_origen) || !contiene_amarra(amarra_destino))
    {
        return std::nullopt;
    }

    // Relocate significa mover entre amarras distintas
    if (amarra_origen == amarra_destino)
    {
        return std::nullopt;
    }

    // Simulo sacar el barco de la amarra origen
    std::optional<CosteAmarra> resultado_origen =
        consulta_borrar_barco(amarra_origen, barco);

    if (!resultado_origen.has_value())
    {
        return std::nullopt;
    }

    double tiempo_origen = resultado_origen->tiempo_total;
    double desperdicio_origen = resultado_origen->tiempo_desperdiciado;

    // Simulo insertarlo en la amarra destino
    std::optional<CosteAmarra> resultado_destino =
        consulta_agregar_barco(amarra_destino, barco, pos);

    if (!resultado_destino.has_value())
    {
        return std::nullopt;
    }

    double tiempo_destino = resultado_destino->tiempo_total;
    double desperdicio_destino = resultado_destino->tiempo_desperdiciado;

    // Calculo como quedaria el puerto
    std::vector<double> tiempos;
    tiempos.reserve(amarras.size());

    double desperdicio_total = 0.0;

    for (const AmarraPtr& amarra : amarras)
    {
        if (amarra == amarra_origen)
        {
            tiempos.push_back(tiempo_origen);
            desperdicio_total += desperdicio_origen;
        }
        else if (amarra == amarra_destino)
        {
            tiempos.push_back(tiempo_destino);
            desperdicio_total += desperdicio_destino;
        }
        else
        {
            tiempos.push_back(amarra->tiempo_total);
            desperdicio_total += amarra->tiempo_desperdiciado;
        }
    }

    // Vector ordenado de mayor a menor
    std::vector<double> vector_tiempos = tiempos;
    std::sort(vector_tiempos.begin(), vector_tiempos.end(),
              std::greater<double>());

    double tmax = vector_tiempos[0];

    ResultadoRelocate resultado;
    resultado.tmax = tmax;
    resultado.vector_tiempos = std::move(vector_tiempos);
    resultado.desperdicio_total = desperdicio_total;

    return resultado;
}

std::string Puerto::to_string() const
{
    std::ostringstream res;

    res << "========== PUERTO ==========\n";
    res << "Cantidad de amarras: " << amarras.size() << "\n";
    res << "Barcos colocados: " << cantidad_barcos_colocados << "\n";
    res << "Barcos no colocados: " << cantidad_barcos_no_colocados << "\n";
    res << "\n";

    for (const AmarraPtr& amarra : amarras)
    {
        res << "--- Amarra " << amarra->ID << " ---\n";
        res << "Tiempo total: " << amarra->tiempo_total << "\n";
        res << "Tiempo desperdiciado: " << amarra->tiempo_desperdiciado << "\n";

        if (amarra->barcos.empty())
        {
            res << "Barcos: vacia\n";
        }
        else
        {
            res << "Barcos:\n";

            for (const InfoBarco& info : amarra->tiempo_barco)
            {
                int id_barco = info.id;
                double tiempo_en_amarra = info.tiempo_en_amarra;
                double tiempo_desperdiciado = info.desperdicio;
                double hora_entrada = info.hora_entrada;
                double hora_salida = hora_entrada + tiempo_en_amarra;

                res << "  Barco " << id_barco << " | "
                    << "Entrada: " << hora_entrada << " | "
                    << "Salida: " << hora_salida << " | "
                    << "Tiempo en amarra: " << tiempo_en_amarra << " | "
                    << "Desperdicio: " << tiempo_desperdiciado << "\n";
            }
        }

        res << "\n";
    }

    return res.str();
}

std::ostream& operator<<(std::ostream& os, const Puerto& puerto)
{
    os << puerto.to_string();
    return os;
}
