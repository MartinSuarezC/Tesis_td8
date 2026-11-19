#ifndef COTA_INFERIOR_HPP
#define COTA_INFERIOR_HPP

// Interfaz comun de las cotas inferiores.
//
// Traduccion a C++ de cota_inferior/
//
// Notas de la traduccion:
//  - En Python la interfaz comun era un diccionario con "barcos" y
//    "cantidad_amarras", y cada modulo exponia su propia calcular_cota. Aca el
//    diccionario pasa a ser la struct EntradaCota, que vive en este header
//    compartido, y cada modulo conserva su nombre: cota_promedio::calcular_cota
//    y cota_paking::calcular_cota.
//  - El None de Python (la cota no quedo demostrada) pasa a std::nullopt.
//  - El ValueError pasa a std::invalid_argument.

#include <optional>
#include <cstdint>
#include <tuple>
#include <utility>
#include <vector>

namespace cota_inferior
{

// La entrada comun de todas las cotas: barcos (pares id, tiempo de servicio)
// y cantidad de amarras.
//
// mareas (ternas id, inicio, fin) es opcional: las cotas que solo miran la
// carga de trabajo (promedio, packing) la ignoran. La cota por cantidad de
// mareas la necesita y avisa si no esta.
struct EntradaCota
{
    std::vector<std::pair<int, double>> barcos;
    int cantidad_amarras = 0;
    std::vector<std::tuple<int, double, double>> mareas;
};

} // namespace cota_inferior

// ---------------------------------------------------------------------------
// cota_inferior/cota_promedio.cpp
// ---------------------------------------------------------------------------

namespace cota_promedio
{

// Devuelve la carga promedio por amarra de la entrada.
// Lanza std::invalid_argument si la cantidad de amarras no es positiva.
std::optional<double> calcular_cota(const cota_inferior::EntradaCota& entrada);

} // namespace cota_promedio

// ---------------------------------------------------------------------------
// cota_inferior/cota_paking.cpp
// ---------------------------------------------------------------------------

namespace cota_paking
{

// Devuelve el minimo tiempo maximo posible entre todas las amarras.
//
// barcos: pares (id, tiempo). Si hay ids repetidos vale el ultimo, igual que
// el diccionario de Python.
//
// Devuelve nullopt si SCIP no demuestra optimalidad. En particular, no se usa
// una solucion factible incumbente como si fuera una cota inferior.
std::optional<double> tiempo_maximo_minimo(
    const std::vector<std::pair<int, double>>& barcos,
    int cantidad_amarras);

// Devuelve la cota de packing para la estructura de entrada comun.
// Lanza std::invalid_argument si la cantidad de amarras no es positiva, y
// std::runtime_error si el programa se compilo sin SCIP.
std::optional<double> calcular_cota(const cota_inferior::EntradaCota& entrada);

// true si este binario se compilo con SCIP (la cota de packing lo necesita).
bool hay_solver();

} // namespace cota_paking

// ---------------------------------------------------------------------------
// cota_inferior/cota_mareas.cpp
// ---------------------------------------------------------------------------
//
// Cota por cantidad de mareas consumidas.
//
// La idea: un barco solo puede salir durante una marea y una amarra nunca
// queda vacia, asi que cada barco "consume" una cantidad minima de mareas que
// depende solo de su tiempo de servicio. Si en una amarra los barcos consumen
// A mareas en total, su ultimo barco sale en la marea numero A o despues, o
// sea no antes de que esa marea empiece.
//
// Es una cota distinta de las otras dos: mide en cantidad de mareas y no en
// horas, y por eso a veces es mejor y a veces peor. El maximo de las dos
// siempre es una cota valida.

namespace cota_mareas
{

// La cota de mareas hace toda su aritmetica en microhoras enteras. La
// conversion es deliberadamente conservadora: duraciones e inicios se
// redondean hacia abajo y finales hacia arriba. De esa manera cuantizar nunca
// puede sumar un avance de marea inexistente; a lo sumo debilita la cota en
// menos de una microhora.
using Tiempo = std::int64_t;
constexpr Tiempo UNIDADES_POR_HORA = 1000000;

Tiempo horas_a_tiempo_inferior(double horas);
Tiempo horas_a_tiempo_superior(double horas);
double tiempo_a_horas(Tiempo tiempo);

// Una marea ya fusionada: [inicio, fin], en microhoras.
using Ventana = std::pair<Tiempo, Tiempo>;

// Ordena las mareas por inicio y fusiona las que se tocan o se superponen.
// Hay que fusionarlas si o si: dos mareas pegadas se comportan como una sola
// mas larga, y tomarlas por separado subestimaria cuanto dura una marea, que
// es justo lo que haria que la cota se pase del optimo.
std::vector<Ventana> fusionar_mareas(
    const std::vector<std::tuple<int, double, double>>& mareas);

// D[r - 1] = el tramo mas largo que cubren r mareas consecutivas, medido desde
// el inicio de la primera hasta el final de la ultima. Es creciente en r.
// D[0] es, entonces, la marea mas larga.
std::vector<Tiempo> umbrales(const std::vector<Ventana>& ventanas);

// Cuantas mareas consume como minimo un barco de tiempo de servicio p, sobre
// todas las entradas posibles: la cantidad de umbrales D[r] menores que p.
// Devuelve 0 si el barco entra y sale dentro de una misma marea.
int avance_minimo(Tiempo p, const std::vector<Tiempo>& D);

// Indice (desde 1) de la marea en la que sale un barco que entra en t = 0, o
// sea el primero de su amarra. nullopt si no hay ninguna marea que le sirva.
std::optional<int> indice_primero(Tiempo p,
                                  const std::vector<Ventana>& ventanas);

// Para poder contar lo que pasa adentro, sin tener que recalcularlo.
struct Detalle
{
    std::size_t mareas_fusionadas = 0;
    double marea_mas_larga = 0.0;
    long long suma_avances = 0;       // la suma de los avances de los barcos
    int indice = 0;                   // A: la marea en la que termina, minimo
    bool uso_mip = false;             // true si el reparto lo resolvio SCIP
    int correccion_primero = 0;       // lo que sumo el termino del primer barco
};

// Cota sin MIP: usa el promedio redondeado hacia arriba (los avances son
// enteros) y el avance mas grande. Siempre valida.
std::optional<double> cota_nivel1(const cota_inferior::EntradaCota& entrada,
                                  Detalle* detalle = nullptr);

// Cota completa: igual que la anterior pero repartiendo los barcos con el MIP
// de packing cuando hay SCIP, que da un reparto igual o mejor. Sin SCIP cae
// sola al nivel 1.
//
// Devuelve nullopt si no se puede demostrar nada: si faltan las mareas en la
// entrada, si algun barco no entra en ninguna, o si hacen falta mas mareas de
// las que tiene la instancia (que en realidad quiere decir que no hay solucion
// factible, no que la cota sea mala).
std::optional<double> calcular_cota(const cota_inferior::EntradaCota& entrada,
                                    Detalle* detalle = nullptr);

} // namespace cota_mareas

#endif // COTA_INFERIOR_HPP
