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
#include <utility>
#include <vector>

namespace cota_inferior
{

// La entrada comun de todas las cotas: barcos (pares id, tiempo de servicio)
// y cantidad de amarras.
struct EntradaCota
{
    std::vector<std::pair<int, double>> barcos;
    int cantidad_amarras = 0;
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

#endif // COTA_INFERIOR_HPP
