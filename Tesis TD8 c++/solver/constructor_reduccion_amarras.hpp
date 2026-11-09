#ifndef CONSTRUCTOR_REDUCCION_AMARRAS_HPP
#define CONSTRUCTOR_REDUCCION_AMARRAS_HPP

#include "objetos.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Traduccion a C++ de solver/constructor_reduccion_amarras.py
//
// Notas de la traduccion:
//  - Los "None" de Python se representan con punteros nulos o std::optional.
//  - El Puerto se devuelve como shared_ptr para replicar la semantica de
//    referencias de Python (nullptr == None).
//  - Las tuplas de alternativas pasan a ser structs con campos nombrados.

// (amarra, posicion, tiempo_total, desperdicio_barco)
struct Alternativa
{
    AmarraPtr amarra;
    std::size_t posicion;
    double tiempo_total;
    double desperdicio_barco;
};

// (amarra, tiempo_total, desperdicio, posicion)
struct MejorAmarra
{
    AmarraPtr amarra;
    double tiempo_total;
    double desperdicio;
    std::size_t posicion;
};

// Equivalente a deepcopy(puerto): copia mareas, amarras y barcos preservando
// las referencias compartidas dentro del grafo de objetos (igual que el memo
// de copy.deepcopy en Python).
PuertoPtr clonar_puerto(const PuertoPtr& puerto);

// Explica como termino la construccion. Sirve para distinguir "no hay
// solucion" de "hay solucion pero no con tan pocas amarras", que son casos
// muy distintos y antes se confundian en un mismo nullptr (o, peor, pasaban
// desapercibidos).
struct DiagnosticoConstruccion
{
    bool objetivo_alcanzado = false;   // se llego a la cantidad pedida
    bool hay_solucion = false;         // se pudo colocar todos los barcos
    int amarras_objetivo = 0;
    std::size_t amarras_obtenidas = 0;
    std::string motivo;                // explicacion en castellano
};

// Revisa la instancia antes de resolverla y describe los numeros que importan
// para entender si las mareas alcanzan: cuantas hay, cual es el hueco mas
// grande entre dos mareas consecutivas y el rango de tiempos de servicio.
// Un barco solo puede salir durante una marea, asi que si el hueco mas grande
// es menor que el barco mas corto, cada barco tiene que esperar a una marea
// posterior y las amarras se saturan.
std::string diagnostico_mareas(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas);

// barcos: pares (id, tiempo_servicio)
// mareas: ternas (id, inicio, fin)
// amarras: cantidad de amarras objetivo
// Devuelve nullptr si no se pudo construir una solucion (el None de Python)
//
// Si se pasa diagnostico, queda explicado ahi como termino: si se alcanzo la
// cantidad de amarras pedida y, si no, por que. Ojo que el valor de retorno
// puede ser un puerto valido con MAS amarras que las pedidas: eso tambien es
// un fracaso del objetivo y hay que avisarlo.
PuertoPtr constructor_reduccion_amarras(
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int amarras,
    DiagnosticoConstruccion* diagnostico = nullptr);

AmarraPtr seleccionar_amarra_a_borrar(const PuertoPtr& puerto);

bool asignacion_de_barcos(const PuertoPtr& puerto,
                          const std::vector<BarcoPtr>& barcos_a_reubicar);

std::optional<MejorAmarra> mejor_amarra_para_barco(const PuertoPtr& puerto,
                                                   const BarcoPtr& barco);

std::vector<Alternativa> alternativas_para_barco(const PuertoPtr& puerto,
                                                 const BarcoPtr& barco);

#endif // CONSTRUCTOR_REDUCCION_AMARRAS_HPP
