#ifndef EXPERIMENTADOR_HPP
#define EXPERIMENTADOR_HPP

// Generacion y ejecucion de los experimentos.
//
// Traduccion a C++ de instancias/experimentador.py
//
// Notas de la traduccion:
//  - Las rutas de Python (pathlib.Path) pasan a std::filesystem::path. El
//    CARPETA_INSTANCIAS que Python sacaba de __file__ se busca en tiempo de
//    ejecucion: se sube desde el directorio actual hasta encontrar la raiz del
//    proyecto (la carpeta que tiene generator.cpp y solver/). Tambien se puede
//    forzar con la variable de entorno TESIS_RAIZ.
//  - La fila del CSV (un dict de Python) pasa a ser Fila, un vector de pares
//    clave/valor con los valores ya convertidos a texto. Asi se mantiene el
//    orden de COLUMNAS y el "" de los campos vacios.
//  - El dict que devuelve ejecutar_instancia pasa a ser la struct Resultado.
//  - Los numeros se imprimen con la misma representacion mas corta que
//    round-trip que usa repr() en Python, para que los .dat salgan iguales.
//  - Las excepciones de Python se traducen a std::runtime_error /
//    std::invalid_argument.

#include "../solver/objetos.hpp"
#include "../solver/registro_constructores.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// Constantes del modulo
// ---------------------------------------------------------------------------

extern const int DURACION_MINIMA_POR_DEFECTO;  // 5
extern const int DURACION_MAXIMA_POR_DEFECTO;  // 24

// Periodo entre mareas, en horas y de inicio a inicio. Es opcional: cuando no
// se pide, el generador separa las mareas como siempre (un hueco al azar de 0
// a 9.9 h) y la instancia sale igual que antes de que existiera esta opcion.
// Los dos valores van juntos: o los dos o ninguno.
struct PeriodoMareas
{
    double minimo = 0.0;
    double maximo = 0.0;
};

using PeriodoOpcional = std::optional<PeriodoMareas>;

// Columnas del archivo de resultados, en orden.
extern const std::vector<std::string> COLUMNAS;

// Raiz del proyecto (la carpeta que contiene generator.cpp y solver/).
const std::filesystem::path& raiz_proyecto();

// Carpeta instancias/ dentro de la raiz del proyecto.
const std::filesystem::path& carpeta_instancias();

// Carpeta solver/ dentro de la raiz del proyecto.
const std::filesystem::path& carpeta_solver();

// Carpeta instancias/experimento/, donde se guardan los .dat.
const std::filesystem::path& carpeta_salida();

// ---------------------------------------------------------------------------
// Tipos de datos de una instancia
// ---------------------------------------------------------------------------

// Un barco del generador: (ID, tiempo de servicio). Se guarda como int igual
// que el tuple(map(int, ...)) de Python.
using DatoBarco = std::pair<int, int>;

// Una marea del generador: (ID, inicio, fin)
using DatoMarea = std::tuple<int, double, double>;

// Lo que devuelve generar_instancia: (barcos, mareas, cantidad de amarras)
struct Instancia
{
    std::vector<DatoBarco> barcos;
    std::vector<DatoMarea> mareas;
    int cantidad_amarras = 0;
};

// Las metricas que devuelve medir()
struct Metricas
{
    double tmin = 0.0;
    double tmax = 0.0;
    int id_min = 0;
    int id_max = 0;
    double desperdicio = 0.0;
};

// Lo que devuelve ejecutar_instancia (el dict "resultado" de Python)
struct Resultado
{
    std::string nombre_constructor;
    int cantidad_barcos = 0;
    int cantidad_amarras = 0;

    double tiempo_constructor = 0.0;
    double tiempo_relocate = 0.0;
    double tiempo_swap = 0.0;
    double tiempo_completo = 0.0;
    double tiempo_resolucion = 0.0;

    double mejora_relocate = 0.0;
    double mejora_final = 0.0;

    std::string datos_barcos;
    std::string datos_mareas;

    std::string puerto_constructor_json;
    std::string puerto_relocate_json;
    std::string puerto_completo_json;

    Metricas constructor;
    Metricas relocate;
    Metricas completo;
};

// Una fila del CSV: pares (columna, valor ya convertido a texto).
using Fila = std::vector<std::pair<std::string, std::string>>;

// ---------------------------------------------------------------------------
// Funciones del modulo (mismos nombres que en Python)
// ---------------------------------------------------------------------------

// Obtiene las metricas utilizadas por el experimento.
Metricas medir(const PuertoPtr& puerto);

// Guarda el estado completo necesario para reconstruir el puerto.
std::string serializar_puerto(const PuertoPtr& puerto);

double mejora(double inicial, double final_);

// Ejecuta constructor, relocate y relocate + swap.
// Lanza std::runtime_error si el constructor no encuentra solucion factible.
Resultado ejecutar_instancia(const std::vector<DatoBarco>& barcos,
                             const std::vector<DatoMarea>& mareas,
                             int cantidad_amarras,
                             const ConfiguracionConstructor& configuracion =
                                 ConfiguracionConstructor(),
                             const RegistroConstructores& registro =
                                 crear_registro_constructores_estandar());

// Compila generator.cpp si hace falta y devuelve la ruta del ejecutable.
std::filesystem::path obtener_generador();

// Ejecuta el generador y devuelve sus datos en memoria.
Instancia generar_instancia(const std::filesystem::path& ejecutable,
                            int amarras,
                            int barcos,
                            int mareas,
                            double factor,
                            int seed,
                            int duracion_minima,
                            int duracion_maxima,
                            const PeriodoOpcional& periodo = std::nullopt);

std::filesystem::path ruta_nueva(int amarras, int barcos, int pruebas);

void guardar(const std::filesystem::path& ruta, const Fila& fila);

// Ejecuta todas las seeds y devuelve el archivo generado.
std::filesystem::path ejecutar_experimentos(
    int amarras,
    int barcos,
    int mareas,
    double factor,
    int pruebas,
    int duracion_minima = DURACION_MINIMA_POR_DEFECTO,
    int duracion_maxima = DURACION_MAXIMA_POR_DEFECTO,
    const PeriodoOpcional& periodo = std::nullopt,
    const ConfiguracionConstructor& configuracion =
        ConfiguracionConstructor());

// Equivalente al input() con reintento de Python. Si valor ya viene cargado se
// devuelve tal cual; si no, se le pide al usuario hasta que escriba algo
// valido. Con predeterminado != nullopt, el Enter vacio devuelve ese valor.
int pedir_entero(std::optional<int> valor,
                 const std::string& mensaje,
                 std::optional<int> predeterminado = std::nullopt);

double pedir_real(std::optional<double> valor,
                  const std::string& mensaje,
                  std::optional<double> predeterminado = std::nullopt);

// Lanza std::invalid_argument si el rango no tiene sentido.
void validar_rango_duraciones(int duracion_minima, int duracion_maxima);

// Idem para el periodo entre mareas. Sin periodo no valida nada.
void validar_rango_periodos(const PeriodoOpcional& periodo);

// ---------------------------------------------------------------------------
// Auxiliares de formato (usados tambien por el resto de instancias/)
// ---------------------------------------------------------------------------

// Representacion mas corta que vuelve a leerse igual, como el repr() de Python
std::string formato_numero(double valor);

// Escapa un campo como lo hace csv.writer con QUOTE_MINIMAL y delimitador \t
std::string escapar_csv(const std::string& campo, char delimitador = '\t');

#endif // EXPERIMENTADOR_HPP
