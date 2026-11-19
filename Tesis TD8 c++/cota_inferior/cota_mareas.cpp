// Cota inferior por cantidad de mareas consumidas.
//
// Un barco solo puede salir durante una marea, y una amarra nunca queda vacia
// (cada barco entra justo cuando sale el anterior). De ahi sale que cada barco
// obliga a avanzar una cantidad minima de mareas que depende solo de su tiempo
// de servicio, y que se puede sumar.
//
// El razonamiento, en orden:
//
//  1. Un barco que entra en la marea k sale en la primera marea l >= k cuyo
//     final alcanza para su tiempo de servicio: l = min{ l >= k : e + p <= f_l }.
//
//  2. Entonces, entrando en la marea k, el avance l - k es minimo cuando entra
//     lo mas temprano posible, o sea en s_k. Minimizando tambien sobre k, el
//     avance minimo de un barco de tiempo p es la cantidad de umbrales
//     D[r] = (el tramo mas largo que cubren r mareas seguidas) que son
//     menores que p. En particular, si p es mayor que la marea mas larga, el
//     barco consume al menos una marea.
//
//  3. En una amarra, los indices de salida crecen al menos el avance de cada
//     barco. Asi que si los barcos de la amarra suman A avances, el ultimo
//     sale en la marea A o despues, y por lo tanto no antes de que empiece.
//
//  4. El primer barco de cada amarra entra en t = 0 y no en una marea, asi que
//     su indice de salida se calcula aparte (indice_primero). Como en cada
//     amarra hay exactamente uno, se puede sumar la correccion mas chica sin
//     perder validez.
//
//  5. Repartir los barcos entre las amarras para minimizar el maximo es el
//     mismo problema de packing de siempre, pero con pesos enteros.
//
// Traduccion: esta cota no existe en la version de Python, es nueva.

#include "cota_inferior.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>

#ifdef HAY_SCIP
#include <scip/scip.h>
#include <scip/scipdefplugins.h>
#endif

namespace cota_mareas
{

namespace
{

Tiempo convertir_horas(double horas, bool hacia_arriba)
{
    if (!std::isfinite(horas))
    {
        throw std::invalid_argument(
            "Los tiempos de la cota de mareas deben ser finitos.");
    }

    const long double escalado =
        static_cast<long double>(horas)
        * static_cast<long double>(UNIDADES_POR_HORA);
    const long double entero = hacia_arriba
        ? std::ceil(escalado)
        : std::floor(escalado);

    // Se deja margen para poder restar inicio a fin sin desbordar.
    const long double limite = static_cast<long double>(
        std::numeric_limits<Tiempo>::max() / 4);

    if (entero < -limite || entero > limite)
    {
        throw std::overflow_error(
            "Un tiempo queda fuera del rango entero de la cota de mareas.");
    }

    return static_cast<Tiempo>(entero);
}

} // namespace

Tiempo horas_a_tiempo_inferior(double horas)
{
    return convertir_horas(horas, false);
}

Tiempo horas_a_tiempo_superior(double horas)
{
    return convertir_horas(horas, true);
}

double tiempo_a_horas(Tiempo tiempo)
{
    return static_cast<double>(tiempo)
         / static_cast<double>(UNIDADES_POR_HORA);
}

// ---------------------------------------------------------------------------
// Preparacion de las mareas
// ---------------------------------------------------------------------------

std::vector<Ventana> fusionar_mareas(
    const std::vector<std::tuple<int, double, double>>& mareas)
{
    std::vector<Ventana> ventanas;
    ventanas.reserve(mareas.size());

    for (const std::tuple<int, double, double>& marea : mareas)
    {
        const double inicio_horas = std::get<1>(marea);
        const double fin_horas = std::get<2>(marea);

        if (fin_horas >= inicio_horas)
        {
            // Expandir la ventana es la direccion segura para una cota
            // inferior: nunca fuerza un avance de marea adicional.
            ventanas.push_back(std::make_pair(
                horas_a_tiempo_inferior(inicio_horas),
                horas_a_tiempo_superior(fin_horas)));
        }
    }

    std::sort(ventanas.begin(), ventanas.end());

    std::vector<Ventana> fusionadas;

    for (const Ventana& ventana : ventanas)
    {
        // Se tocan o se superponen: son una sola marea mas larga
        if (!fusionadas.empty() && ventana.first <= fusionadas.back().second)
        {
            fusionadas.back().second =
                std::max(fusionadas.back().second, ventana.second);
        }
        else
        {
            fusionadas.push_back(ventana);
        }
    }

    return fusionadas;
}

std::vector<Tiempo> umbrales(const std::vector<Ventana>& ventanas)
{
    const std::size_t cantidad = ventanas.size();

    std::vector<Tiempo> D;
    D.reserve(cantidad);

    // D[r - 1] = max sobre k de (fin de la marea k + r - 1) - (inicio de la k)
    for (std::size_t r = 1; r <= cantidad; ++r)
    {
        Tiempo mayor = 0;
        bool primero = true;

        for (std::size_t k = 0; k + r <= cantidad; ++k)
        {
            const Tiempo tramo =
                ventanas[k + r - 1].second - ventanas[k].first;

            if (primero || tramo > mayor)
            {
                mayor = tramo;
                primero = false;
            }
        }

        D.push_back(mayor);
    }

    return D;
}

int avance_minimo(Tiempo p, const std::vector<Tiempo>& D)
{
    // avance >= r  <=>  p > D[r - 1], y D es creciente, asi que alcanza con
    // contar cuantos umbrales quedaron por debajo de p
    const std::vector<Tiempo>::const_iterator corte =
        std::lower_bound(D.begin(), D.end(), p);

    return static_cast<int>(corte - D.begin());
}

std::optional<int> indice_primero(Tiempo p,
                                  const std::vector<Ventana>& ventanas)
{
    // Entra en t = 0, asi que sale en la primera marea cuyo final le alcanza
    for (std::size_t i = 0; i < ventanas.size(); ++i)
    {
        if (p <= ventanas[i].second)
        {
            return static_cast<int>(i) + 1;
        }
    }

    return std::nullopt;
}

// ---------------------------------------------------------------------------
// Armado de los avances
// ---------------------------------------------------------------------------

namespace
{

// Lo que necesitan las dos versiones de la cota
struct Avances
{
    std::vector<int> a;        // avance minimo de cada barco
    std::vector<int> b;        // indice de salida si fuera el primero
    int correccion = 0;        // min(b_i - a_i): el termino del primer barco
    long long suma = 0;        // suma de los avances
    int mayor = 0;             // el avance mas grande
    std::vector<Ventana> ventanas;
    bool hay_barco_sin_marea = false;
};

Avances preparar(const cota_inferior::EntradaCota& entrada)
{
    Avances avances;

    avances.ventanas = fusionar_mareas(entrada.mareas);

    const std::vector<Tiempo> D = umbrales(avances.ventanas);

    bool primero = true;

    for (const std::pair<int, double>& barco : entrada.barcos)
    {
        if (barco.second < 0.0)
        {
            throw std::invalid_argument(
                "Los tiempos de servicio no pueden ser negativos.");
        }

        // Achicar la duracion es la direccion conservadora: si se pierde una
        // fraccion menor que una microhora la cota puede bajar, nunca subir.
        const Tiempo p = horas_a_tiempo_inferior(barco.second);

        const int a = avance_minimo(p, D);
        const std::optional<int> b = indice_primero(p, avances.ventanas);

        if (!b.has_value())
        {
            // Este barco no entra en ninguna marea: la instancia no tiene
            // solucion factible, no hay optimo que acotar
            avances.hay_barco_sin_marea = true;
            return avances;
        }

        avances.a.push_back(a);
        avances.b.push_back(b.value());

        avances.suma += a;
        avances.mayor = std::max(avances.mayor, a);

        const int correccion = b.value() - a;

        if (primero || correccion < avances.correccion)
        {
            avances.correccion = correccion;
            primero = false;
        }
    }

    return avances;
}

// Pasa el indice de marea a horas: el inicio de esa marea.
std::optional<double> a_horas(int indice, const std::vector<Ventana>& ventanas)
{
    if (indice <= 0)
    {
        return 0.0;
    }

    // Hacen falta mas mareas de las que hay: no existe solucion factible
    if (static_cast<std::size_t>(indice) > ventanas.size())
    {
        return std::nullopt;
    }

    return tiempo_a_horas(
        ventanas[static_cast<std::size_t>(indice) - 1].first);
}

// El reparto mas parejo posible sin resolver nada: el promedio redondeado
// hacia arriba (los avances son enteros) y el avance mas grande. Si todos los
// barcos consumen lo mismo, el optimo del packing se conoce exacto.
int reparto_sin_mip(const Avances& avances, int amarras)
{
    const long long cantidad = static_cast<long long>(avances.a.size());

    if (cantidad == 0)
    {
        return 0;
    }

    const bool todos_iguales =
        std::adjacent_find(avances.a.begin(),
                           avances.a.end(),
                           std::not_equal_to<int>()) == avances.a.end();

    long long reparto;

    if (todos_iguales)
    {
        // n barcos de peso w en m amarras: el optimo es w * techo(n / m)
        const long long barcos_por_amarra =
            (cantidad + amarras - 1) / amarras;

        reparto = static_cast<long long>(avances.a.front()) * barcos_por_amarra;
    }
    else
    {
        reparto = (avances.suma + amarras - 1) / amarras;
    }

    return static_cast<int>(std::max<long long>(reparto, avances.mayor));
}

#ifdef HAY_SCIP

// El mismo packing de cota_paking pero con pesos y objetivo enteros. Se
// resuelve aparte porque la variable entera y los pesos chicos lo hacen mucho
// mas facil que la version con horas.
std::optional<int> reparto_con_mip(const std::vector<int>& pesos, int amarras)
{
    SCIP* scip = nullptr;

    if (SCIPcreate(&scip) != SCIP_OKAY)
    {
        return std::nullopt;
    }

    std::optional<int> resultado;

    if (SCIPincludeDefaultPlugins(scip) == SCIP_OKAY)
    {
        SCIPsetMessagehdlrQuiet(scip, TRUE);

        SCIPcreateProbBasic(scip, "reparto_de_mareas");
        SCIPsetObjsense(scip, SCIP_OBJSENSE_MINIMIZE);

        SCIP_VAR* z = nullptr;
        SCIPcreateVarBasic(scip, &z, "z", 0.0, SCIPinfinity(scip), 1.0,
                           SCIP_VARTYPE_INTEGER);
        SCIPaddVar(scip, z);

        std::vector<std::vector<SCIP_VAR*>> x(pesos.size());

        for (std::size_t i = 0; i < pesos.size(); ++i)
        {
            for (int j = 0; j < amarras; ++j)
            {
                SCIP_VAR* variable = nullptr;

                const std::string nombre = "x_" + std::to_string(i) + "_"
                                         + std::to_string(j);

                SCIPcreateVarBasic(scip, &variable, nombre.c_str(), 0.0, 1.0,
                                   0.0, SCIP_VARTYPE_BINARY);
                SCIPaddVar(scip, variable);

                x[i].push_back(variable);
            }
        }

        // Cada barco va a exactamente una amarra
        for (std::size_t i = 0; i < pesos.size(); ++i)
        {
            std::vector<SCIP_Real> unos(x[i].size(), 1.0);

            SCIP_CONS* restriccion = nullptr;

            SCIPcreateConsBasicLinear(scip, &restriccion, "asignado",
                                      static_cast<int>(x[i].size()),
                                      x[i].data(), unos.data(), 1.0, 1.0);
            SCIPaddCons(scip, restriccion);
            SCIPreleaseCons(scip, &restriccion);
        }

        // Los avances de cada amarra no pueden superar z
        for (int j = 0; j < amarras; ++j)
        {
            std::vector<SCIP_VAR*> variables;
            std::vector<SCIP_Real> coeficientes;

            for (std::size_t i = 0; i < pesos.size(); ++i)
            {
                variables.push_back(x[i][static_cast<std::size_t>(j)]);
                coeficientes.push_back(static_cast<SCIP_Real>(pesos[i]));
            }

            variables.push_back(z);
            coeficientes.push_back(-1.0);

            SCIP_CONS* restriccion = nullptr;

            SCIPcreateConsBasicLinear(scip, &restriccion, "carga",
                                      static_cast<int>(variables.size()),
                                      variables.data(), coeficientes.data(),
                                      -SCIPinfinity(scip), 0.0);
            SCIPaddCons(scip, restriccion);
            SCIPreleaseCons(scip, &restriccion);
        }

        if (SCIPsolve(scip) == SCIP_OKAY
            && SCIPgetStatus(scip) == SCIP_STATUS_OPTIMAL)
        {
            SCIP_SOL* solucion = SCIPgetBestSol(scip);

            if (solucion != nullptr)
            {
                // Es entero por construccion; el redondeo es contra el ruido
                resultado = static_cast<int>(
                    std::llround(SCIPgetSolOrigObj(scip, solucion)));
            }
        }

        SCIPreleaseVar(scip, &z);

        for (std::vector<SCIP_VAR*>& fila : x)
        {
            for (SCIP_VAR*& variable : fila)
            {
                SCIPreleaseVar(scip, &variable);
            }
        }
    }

    SCIPfree(&scip);

    return resultado;
}

#endif // HAY_SCIP

// El tronco comun de las dos versiones
std::optional<double> calcular(const cota_inferior::EntradaCota& entrada,
                               bool permitir_mip,
                               Detalle* detalle)
{
    if (entrada.cantidad_amarras <= 0)
    {
        throw std::invalid_argument(
            "La cantidad de amarras debe ser positiva.");
    }

    if (entrada.mareas.empty())
    {
        throw std::runtime_error(
            "La cota por cantidad de mareas necesita las mareas de la "
            "instancia y la entrada no las trae.");
    }

    // Sin barcos no hay nada que atender
    if (entrada.barcos.empty())
    {
        return 0.0;
    }

    const Avances avances = preparar(entrada);

    if (detalle != nullptr)
    {
        detalle->mareas_fusionadas = avances.ventanas.size();
        Tiempo marea_mas_larga = 0;

        for (const Ventana& ventana : avances.ventanas)
        {
            marea_mas_larga =
                std::max(marea_mas_larga,
                         ventana.second - ventana.first);
        }

        detalle->marea_mas_larga = tiempo_a_horas(marea_mas_larga);

        detalle->suma_avances = avances.suma;
        detalle->correccion_primero = avances.correccion;
        detalle->uso_mip = false;
    }

    // Hay un barco que no entra en ninguna marea: la instancia no tiene
    // solucion, no hay optimo que acotar
    if (avances.hay_barco_sin_marea)
    {
        return std::nullopt;
    }

    int indice = reparto_sin_mip(avances, entrada.cantidad_amarras);

#ifdef HAY_SCIP
    if (permitir_mip)
    {
        const std::optional<int> exacto =
            reparto_con_mip(avances.a, entrada.cantidad_amarras);

        if (exacto.has_value())
        {
            // El MIP reparte igual o mejor que la cuenta a ojo
            indice = std::max(indice, exacto.value());

            if (detalle != nullptr)
            {
                detalle->uso_mip = true;
            }
        }
    }
#else
    (void)permitir_mip;
#endif

    // En cada amarra hay exactamente un primer barco, que entra en t = 0
    indice += avances.correccion;

    // Una amarra con barcos termina en alguna marea, asi que el indice es
    // por lo menos 1
    indice = std::max(indice, 1);

    if (detalle != nullptr)
    {
        detalle->indice = indice;
    }

    return a_horas(indice, avances.ventanas);
}

} // namespace

std::optional<double> cota_nivel1(const cota_inferior::EntradaCota& entrada,
                                  Detalle* detalle)
{
    return calcular(entrada, false, detalle);
}

std::optional<double> calcular_cota(const cota_inferior::EntradaCota& entrada,
                                    Detalle* detalle)
{
    return calcular(entrada, true, detalle);
}

} // namespace cota_mareas
