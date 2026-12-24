#ifndef CONSTRUCTOR3_BACKTRACKING_HPP
#define CONSTRUCTOR3_BACKTRACKING_HPP

#include "constructor3.hpp"

#include <vector>

// Completa en el lugar un puerto que ya contiene exactamente K amarras
// vacias. Al fallar, el llamador descarta el puerto; nunca se expone el estado
// parcial como una solucion valida.
bool construir_con_backtracking_constructor3(
    const PuertoPtr& puerto,
    const ConfiguracionConstructor3& configuracion,
    EstadisticasConstructor3* estadisticas);

#endif // CONSTRUCTOR3_BACKTRACKING_HPP
