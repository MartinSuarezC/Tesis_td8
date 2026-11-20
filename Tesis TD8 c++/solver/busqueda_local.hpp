#ifndef BUSQUEDA_LOCAL_HPP
#define BUSQUEDA_LOCAL_HPP

// Busqueda local para reducir el tiempo maximo de las amarras.
//
// La funcion publica busqueda_local parte de un Puerto factible, mantiene el
// orden relativo construido por el algoritmo goloso y aplica dos vecindarios:
//
// 1. relocate: mueve un barco de una amarra critica a otra amarra.
// 2. swap: intercambia un barco de una amarra critica con uno de otra.
//
// Las soluciones se comparan por el vector de tiempos de las amarras ordenado
// de mayor a menor. De esta forma primero se minimiza Tmax y, en caso de
// empate, se intenta bajar la segunda amarra mas cargada, luego la tercera,
// etc. El desperdicio total se usa como ultimo criterio de desempate.
//
// Traduccion a C++ de solver/busqueda_local.py
//
// Notas de la traduccion:
//  - Los "None" de Python se representan con std::optional o punteros nulos.
//  - Las funciones privadas de Python (_estado_sin_barco, etc.) pierden el
//    guion bajo inicial porque en C++ esos nombres estan reservados en el
//    ambito global.
//  - La tupla de evaluacion (vector de tiempos, desperdicio) pasa a ser la
//    struct Evaluacion, que se compara lexicograficamente igual que la tupla.

#include "objetos.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// Estado completo de una amarra despues de simular un movimiento.
struct EstadoAmarra
{
    std::vector<BarcoPtr> barcos;
    double tiempo_total;
    double tiempo_desperdiciado;
    std::vector<InfoBarco> tiempo_barco;
};

// Criterio lexicografico de la busqueda: primero el vector de tiempos ordenado
// de mayor a menor, despues el desperdicio total. Una Evaluacion menor
// representa una mejor solucion.
struct Evaluacion
{
    std::vector<double> tiempos;
    double desperdicio;
};

// Comparacion lexicografica, equivalente a la de las tuplas de Python
bool operator<(const Evaluacion& a, const Evaluacion& b);
bool operator>=(const Evaluacion& a, const Evaluacion& b);

// Movimiento factible junto con los dos estados que produce.
struct Movimiento
{
    std::string tipo;
    AmarraPtr amarra_1;
    AmarraPtr amarra_2;
    EstadoAmarra estado_1;
    EstadoAmarra estado_2;
    Evaluacion evaluacion;
};

// Resultado de una consulta: (evaluacion, estado_1, estado_2)
struct ResultadoConsulta
{
    Evaluacion evaluacion;
    EstadoAmarra estado_1;
    EstadoAmarra estado_2;
};

// Devuelve el criterio lexicografico usado por la busqueda.
Evaluacion evaluar_solucion(const PuertoPtr& puerto);

// Simula un relocate sin modificar el puerto. Devuelve nullopt si los
// argumentos no describen un movimiento valido. El orden relativo de los
// barcos que permanecen en el origen no se modifica.
std::optional<ResultadoConsulta> consulta_relocate(
    const PuertoPtr& puerto,
    const AmarraPtr& amarra_origen,
    const BarcoPtr& barco,
    const AmarraPtr& amarra_destino,
    std::size_t posicion_destino);

// Busca la mejor reubicacion estrictamente mejor desde una amarra critica.
std::optional<Movimiento> buscar_mejor_relocate(const PuertoPtr& puerto);

// Busca las mejores posiciones para intercambiar dos barcos. La consulta no
// modifica el puerto. Devuelve nullopt si el intercambio no es factible en
// ninguna combinacion de posiciones.
std::optional<ResultadoConsulta> consulta_swap(const PuertoPtr& puerto,
                                               const AmarraPtr& amarra_1,
                                               const BarcoPtr& barco_1,
                                               const AmarraPtr& amarra_2,
                                               const BarcoPtr& barco_2);

// Busca el mejor intercambio estrictamente mejor desde una amarra critica.
std::optional<Movimiento> buscar_mejor_swap(const PuertoPtr& puerto);

// Mejora en el lugar una solucion factible y devuelve el mismo puerto.
//
// En cada iteracion se aplica el mejor relocate disponible. Cuando ese
// vecindario se estanca se prueba swap; si un intercambio mejora la solucion,
// la busqueda vuelve a intentar relocate.
//
// Ambos limites forman un presupuesto de seguridad. max_iteraciones limita
// los movimientos aceptados y max_evaluaciones limita las simulaciones de
// relocate/swap. Esto evita que una instancia patologica quede ejecutandose
// indefinidamente por acumulacion de mejoras numericas diminutas.
//
// Ademas, la implementacion recuerda los estados visitados: si por redondeo
// de punto flotante reaparece una asignacion ya vista, la busqueda termina.
constexpr long long MAX_ITERACIONES_BUSQUEDA_LOCAL = 1000;
constexpr long long MAX_EVALUACIONES_BUSQUEDA_LOCAL = 100000;

PuertoPtr busqueda_local(const PuertoPtr& puerto,
                         bool usar_swap = true,
                         std::optional<long long> max_iteraciones =
                             MAX_ITERACIONES_BUSQUEDA_LOCAL,
                         std::optional<long long> max_evaluaciones =
                             MAX_EVALUACIONES_BUSQUEDA_LOCAL);

#endif // BUSQUEDA_LOCAL_HPP
