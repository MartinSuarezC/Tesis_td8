#ifndef ANALIZADOR_HPP
#define ANALIZADOR_HPP

// Analisis de optimalidad de cada seed experimental.
//
// Traduccion a C++ de instancias/analizador.py
//
// Notas de la traduccion:
//  - Todo va dentro del namespace analizador. En Python cada archivo es un
//    modulo propio, asi que analizador.py y experimentador.py podian tener
//    los dos un COLUMNAS y un ruta_nueva sin pisarse. En C++ el ambito global
//    es uno solo, asi que el namespace hace de modulo y los nombres quedan
//    iguales a los de Python (analizador::COLUMNAS, analizador::ruta_nueva).
//  - Los dict de Python (la fila del CSV, la marea elegida, la entrada de la
//    cota) pasan a ser Fila (de experimentador.hpp), Marea y EntradaCota.
//  - El "None" de ajustar_cota_a_mareas / marea_del_tmax pasa a std::optional.
//  - El import_module dinamico de las cotas pasa a una tabla de funciones:
//    ver calcular_cota_seleccionada en el .cpp. Las cotas en si viven en
//    cota_inferior/, igual que en Python.
//  - Se reusan formato_numero y escapar_csv de experimentador.hpp para que los
//    numeros y el CSV salgan con el mismo formato que en Python.

#include "../cota_inferior/cota_inferior.hpp"
#include "experimentador.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace analizador
{

// ---------------------------------------------------------------------------
// Constantes del modulo
// ---------------------------------------------------------------------------

extern const double TOLERANCIA;  // 1e-9

// Carpeta instancias/analisis/, donde se guardan los .dat analizados.
const std::filesystem::path& carpeta_salida();

extern const std::vector<std::string> METADATOS;

// Cambiar solo esta constante para elegir la cota usada en el analisis
// (se define en analizador.cpp).
extern const std::string COTA_SELECCIONADA;

extern const std::vector<std::string> COLUMNAS;

// ---------------------------------------------------------------------------
// Tipos de datos
// ---------------------------------------------------------------------------

// Una fila leida del .dat de resultados: columna -> valor como texto, igual
// que lo que entrega csv.DictReader.
using FilaLeida = std::map<std::string, std::string>;

// La marea que devuelven ajustar_cota_a_mareas y marea_del_tmax. El campo
// tiempo solo lo usa la primera (en marea_del_tmax queda sin cargar, como la
// clave que no estaba en el dict de Python).
struct Marea
{
    std::size_t posicion = 0;
    int id = 0;
    double inicio = 0.0;
    double fin = 0.0;
    double tiempo = 0.0;
};

// La entrada comun de todas las cotas, definida por cota_inferior/
using EntradaCota = cota_inferior::EntradaCota;

// ---------------------------------------------------------------------------
// Funciones del modulo (mismos nombres que en Python)
// ---------------------------------------------------------------------------

// Calcula la cota configurada usando la interfaz comun de cotas.
// Devuelve nullopt si la cota no quedo demostrada (el None de Python) y lanza
// std::runtime_error si la cota no se puede calcular.
std::optional<double> calcular_cota_seleccionada(const EntradaCota& entrada);

// Primera marea en la que podria finalizar un valor no menor a la cota.
std::optional<Marea> ajustar_cota_a_mareas(
    double valor_cota,
    const std::vector<DatoMarea>& mareas);

// Marea dentro de la cual termina la amarra mas tardia.
std::optional<Marea> marea_del_tmax(double tmax,
                                    const std::vector<DatoMarea>& mareas);

std::string intervalo(const std::optional<Marea>& marea);

// Conserva los parametros y la metrica de tiempo del experimento.
Fila metadatos_fila(const FilaLeida& fila);

Fila no_evaluable(const std::string& seed,
                  const std::string& motivo,
                  const Fila& valores);

Fila analizar_fila(const FilaLeida& fila);

// Conserva el nombre de la corrida y cambia resultado por analizado.
std::filesystem::path ruta_nueva(const std::filesystem::path& resultado);

// Analiza todas las seeds y devuelve el archivo generado.
std::filesystem::path analizar_archivo(const std::filesystem::path& resultado);

// ---------------------------------------------------------------------------
// Auxiliares de lectura (el csv.DictReader y el json.loads de Python)
// ---------------------------------------------------------------------------

// Lee un .dat separado por tabulaciones con la primera linea de encabezados.
std::vector<FilaLeida> leer_dat(const std::filesystem::path& ruta);

// Parsea una lista JSON de listas de numeros, como "[[1,5],[2,7]]".
// Lanza std::runtime_error si el texto no tiene esa forma.
std::vector<std::vector<double>> parsear_lista_de_listas(
    const std::string& texto);

} // namespace analizador

#endif // ANALIZADOR_HPP
