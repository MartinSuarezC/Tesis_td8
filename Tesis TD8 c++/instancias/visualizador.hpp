#ifndef VISUALIZADOR_HPP
#define VISUALIZADOR_HPP

// Creacion del resumen grafico de una corrida analizada.
//
// Traduccion a C++ de instancias/visualizador.py
//
// Notas de la traduccion:
//  - El original usa matplotlib y guarda un PNG. C++ no tiene un equivalente,
//    asi que se escribe un SVG a mano, igual que hace solver/visualizacion.cpp
//    con el visualizador del solver. Se abre con cualquier navegador.
//    Por eso ruta_nueva genera .svg y no .png, y el dpi=180 del savefig ya no
//    hace falta (el SVG es vectorial).
//  - Todo va dentro del namespace visualizador, porque en C++ el ambito global
//    es uno solo y los nombres numero / formato_numero / ruta_nueva ya existen
//    en los otros modulos de instancias/.
//  - La lectura del .dat se reusa de analizador.hpp (leer_dat), que ya hace lo
//    mismo que el csv.DictReader del original.
//  - Los numeros de matplotlib se calculan igual que en Python: los bins con
//    min(20, max(1, ceil(sqrt(n)))), el promedio y el pstdev a mano. Lo unico
//    aproximado es la eleccion de las marcas de los ejes: matplotlib usa
//    MaxNLocator y aca se eligen pasos "redondos" (1, 2, 2.5, 5 por decada),
//    que da marcas iguales o muy parecidas.
//  - mostrar=True abria una ventana con plt.show(); aca se le pide al sistema
//    que abra el SVG (open en macOS, xdg-open en Linux).
//
// El grafico mantiene el mismo panel 2x2 del original:
//  - torta tipo dona con la calidad de la solucion y el total en el centro
//  - histograma de la diferencia horaria respecto de la cota, con el promedio
//  - barras con la diferencia en cantidad de mareas
//  - histograma de los tiempos de ejecucion, con minimo, promedio, maximo y
//    desvio estandar

#include "analizador.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace visualizador
{

// ---------------------------------------------------------------------------
// Constantes del modulo
// ---------------------------------------------------------------------------

// Carpeta instancias/visualizacion/, donde se guardan los graficos.
const std::filesystem::path& carpeta_salida();

// Los estados, en el orden en el que estaban declarados los COLORES de Python
// (de ese orden depende el orden de la torta).
extern const std::vector<std::string> ESTADOS;

const std::string& color_de(const std::string& estado);
const std::string& etiqueta_de(const std::string& estado);

// ---------------------------------------------------------------------------
// Tipos de datos
// ---------------------------------------------------------------------------

// Una brecha evaluable. mareas puede venir vacio (el None de Python).
struct Brecha
{
    int seed = 0;
    double diferencia = 0.0;
    std::optional<int> mareas;
};

// Lo que devuelve preparar_datos: (estados, brechas, tiempos)
struct Datos
{
    std::map<std::string, int> estados;  // el Counter de Python
    std::map<std::string, int> cotas_ganadoras;
    std::vector<Brecha> brechas;
    std::vector<double> tiempos;
};

// ---------------------------------------------------------------------------
// Funciones del modulo (mismos nombres que en Python)
// ---------------------------------------------------------------------------

// numero(valor): nullopt si el campo esta vacio o no es un numero.
std::optional<double> numero(const std::string& valor);

// numero(valor, int): como el int(float(valor)) de Python (trunca).
std::optional<int> numero_entero(const std::string& valor);

// El f"{valor:g}" de Python, o "N/D" si no hay numero.
std::string formato_numero(const std::string& valor);

// Primer valor no vacio de la columna.
std::optional<std::string> valor_metadato(
    const std::vector<analizador::FilaLeida>& filas,
    const std::string& campo);

// Construye el encabezado solo con datos conservados por el pipeline.
std::string titulo_desde_metadatos(
    const std::vector<analizador::FilaLeida>& filas);

std::filesystem::path ruta_nueva(const std::filesystem::path& analisis);

Datos preparar_datos(const std::vector<analizador::FilaLeida>& filas);

// min(20, max(1, ceil(sqrt(n))))
int cantidad_bins(std::size_t cantidad_valores);

// f"{segundos / 60:.2f} min" si llega al minuto, si no f"{segundos:.2f} s"
std::string formato_tiempo(double segundos);

// Crea el SVG de un analisis y devuelve su ruta.
// Lanza std::invalid_argument si el archivo analizado no tiene filas.
std::filesystem::path visualizar_archivo(
    const std::filesystem::path& analisis,
    bool mostrar = false);

} // namespace visualizador

#endif // VISUALIZADOR_HPP
