// Cota inferior por carga promedio, sin considerar las mareas.
//
// Traduccion a C++ de cota_inferior/cota_promedio.py (ver cota_inferior.hpp
// para las notas de la traduccion).

#include "cota_inferior.hpp"

#include <stdexcept>

namespace cota_promedio
{

std::optional<double> calcular_cota(const cota_inferior::EntradaCota& entrada)
{
    const int cantidad_amarras = entrada.cantidad_amarras;

    if (cantidad_amarras <= 0)
    {
        throw std::invalid_argument(
            "La cantidad de amarras debe ser positiva.");
    }

    double total = 0.0;

    for (const std::pair<int, double>& barco : entrada.barcos)
    {
        total += barco.second;
    }

    return total / cantidad_amarras;
}

} // namespace cota_promedio
