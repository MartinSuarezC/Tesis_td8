// Creacion del resumen grafico de una corrida analizada.
//
// Traduccion a C++ de instancias/visualizador.py (ver visualizador.hpp para
// las notas de la traduccion).

#include "visualizador.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

namespace visualizador
{

// ---------------------------------------------------------------------------
// Constantes del modulo
// ---------------------------------------------------------------------------

const std::vector<std::string> ESTADOS = {
    "OPTIMO_GARANTIZADO",
    "NO_GARANTIZADO",
    "NO_EVALUABLE",
};

namespace
{

// Los COLORES y ETIQUETAS de Python. Se guardan como vectores paralelos a
// ESTADOS para no perder el orden de declaracion, del que depende el orden de
// la torta.
const std::vector<std::string> COLORES = {
    "#2e9d57",
    "#e28b2d",
    "#8c96a3",
};

const std::vector<std::string> ETIQUETAS = {
    "Óptimo garantizado",
    "No garantizado",
    "No evaluable",
};

const std::string VACIO = "";

// Colores del resto del grafico, tal cual el original
const std::string COLOR_FONDO_FIGURA = "#f8fafc";
const std::string COLOR_FONDO_EJES = "white";
const std::string COLOR_SIN_DATOS = "#667085";
const std::string COLOR_HISTOGRAMA = "#3867d6";
const std::string COLOR_PROMEDIO = "#e28b2d";
const std::string COLOR_TEXTO_PROMEDIO = "#9a5d1e";
const std::string COLOR_TIEMPOS = "#7a5af8";
const std::string COLOR_TEXTO_TIEMPOS = "#344054";
const std::string COLOR_GRILLA = "#d0d5dd";  // el grid de seaborn-whitegrid

// Los cuatro paneles conservan los 1000 px originales y se agrega un pie para
// resumir cuantas instancias gano cada cota.
const double ANCHO = 1500.0;
const double ALTO_GRAFICOS = 1000.0;
const double ALTO = 1080.0;

} // namespace

const fs::path& carpeta_salida()
{
    static const fs::path carpeta = carpeta_instancias() / "visualizacion";
    return carpeta;
}

const std::string& color_de(const std::string& estado)
{
    for (std::size_t i = 0; i < ESTADOS.size(); ++i)
    {
        if (ESTADOS[i] == estado)
        {
            return COLORES[i];
        }
    }

    return VACIO;
}

const std::string& etiqueta_de(const std::string& estado)
{
    for (std::size_t i = 0; i < ESTADOS.size(); ++i)
    {
        if (ESTADOS[i] == estado)
        {
            return ETIQUETAS[i];
        }
    }

    return estado;
}

// ---------------------------------------------------------------------------
// Helpers de formato
// ---------------------------------------------------------------------------

namespace
{

// Numero con hasta 3 decimales y sin ceros al final, para no llenar el SVG de
// digitos inutiles (igual que el num() de solver/visualizacion.cpp)
std::string num(double valor)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.3f", valor);

    std::string texto(buffer);

    if (texto.find('.') != std::string::npos)
    {
        while (!texto.empty() && texto.back() == '0')
        {
            texto.pop_back();
        }

        if (!texto.empty() && texto.back() == '.')
        {
            texto.pop_back();
        }
    }

    if (texto == "-0")
    {
        texto = "0";
    }

    return texto;
}

// El f"{valor:g}" de Python
std::string formato_g(double valor)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%g", valor);

    return std::string(buffer);
}

// El f"{valor:.Nf}" de Python
std::string formato_fijo(double valor, int decimales)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f", decimales, valor);

    return std::string(buffer);
}

// Escapa los caracteres que no pueden ir sueltos en un SVG
std::string escapar(const std::string& texto)
{
    std::string resultado;
    resultado.reserve(texto.size());

    for (char caracter : texto)
    {
        switch (caracter)
        {
            case '&': resultado += "&amp;"; break;
            case '<': resultado += "&lt;"; break;
            case '>': resultado += "&gt;"; break;
            case '"': resultado += "&quot;"; break;
            case '\'': resultado += "&apos;"; break;
            default: resultado += caracter; break;
        }
    }

    return resultado;
}

// mean() de statistics
double promedio(const std::vector<double>& valores)
{
    if (valores.empty())
    {
        throw std::invalid_argument("no hay valores para promediar");
    }

    const double total =
        std::accumulate(valores.begin(), valores.end(), 0.0);

    return total / static_cast<double>(valores.size());
}

// pstdev() de statistics: desvio estandar poblacional
double desvio_poblacional(const std::vector<double>& valores)
{
    const double media = promedio(valores);

    double suma = 0.0;

    for (double valor : valores)
    {
        suma += (valor - media) * (valor - media);
    }

    return std::sqrt(suma / static_cast<double>(valores.size()));
}

} // namespace

// ---------------------------------------------------------------------------
// numero / formato_numero / valor_metadato / titulo_desde_metadatos
// ---------------------------------------------------------------------------

std::optional<double> numero(const std::string& valor)
{
    if (valor.empty())
    {
        return std::nullopt;
    }

    try
    {
        std::size_t leidos = 0;
        const double convertido = std::stod(valor, &leidos);

        while (leidos < valor.size()
               && (valor[leidos] == ' ' || valor[leidos] == '\t'))
        {
            ++leidos;
        }

        if (leidos != valor.size())
        {
            return std::nullopt;
        }

        return convertido;
    }
    catch (const std::exception&)
    {
        return std::nullopt;
    }
}

std::optional<int> numero_entero(const std::string& valor)
{
    const std::optional<double> real = numero(valor);

    if (!real.has_value())
    {
        return std::nullopt;
    }

    // El int(float(valor)) de Python trunca hacia cero
    return static_cast<int>(real.value());
}

std::string formato_numero(const std::string& valor)
{
    const std::optional<double> real = numero(valor);

    return real.has_value() ? formato_g(real.value()) : "N/D";
}

namespace
{

// fila.get(clave) de Python, con "" si no esta
std::string obtener(const analizador::FilaLeida& fila, const std::string& clave)
{
    const analizador::FilaLeida::const_iterator encontrado = fila.find(clave);

    return encontrado == fila.end() ? "" : encontrado->second;
}

// str(valor).capitalize(): primera letra en mayuscula, el resto en minuscula.
// Trabaja byte a byte, que alcanza porque los nombres de cota son ASCII
// (PROMEDIO, PACKING).
std::string capitalizar(const std::string& texto)
{
    if (texto.empty())
    {
        return texto;
    }

    std::string resultado = texto;

    resultado[0] = static_cast<char>(
        std::toupper(static_cast<unsigned char>(resultado[0])));

    for (std::size_t i = 1; i < resultado.size(); ++i)
    {
        resultado[i] = static_cast<char>(
            std::tolower(static_cast<unsigned char>(resultado[i])));
    }

    return resultado;
}

} // namespace

std::optional<std::string> valor_metadato(
    const std::vector<analizador::FilaLeida>& filas,
    const std::string& campo)
{
    for (const analizador::FilaLeida& fila : filas)
    {
        const std::string valor = obtener(fila, campo);

        if (!valor.empty())
        {
            return valor;
        }
    }

    return std::nullopt;
}

std::string titulo_desde_metadatos(
    const std::vector<analizador::FilaLeida>& filas)
{
    const std::optional<std::string> cota_leida = valor_metadato(filas, "cota");

    const std::string cota = cota_leida.has_value()
                           ? capitalizar(cota_leida.value())
                           : "N/D";

    const std::string cantidad_barcos = formato_numero(
        valor_metadato(filas, "cantidad_barcos").value_or(""));
    const std::string cantidad_amarras = formato_numero(
        valor_metadato(filas, "cantidad_amarras").value_or(""));
    const std::string factor = formato_numero(
        valor_metadato(filas, "factor").value_or(""));
    const std::string minimo = formato_numero(
        valor_metadato(filas, "duracion_barco_min").value_or(""));
    const std::string maximo = formato_numero(
        valor_metadato(filas, "duracion_barco_max").value_or(""));

    std::string titulo = "Cota: " + cota + " | " + cantidad_barcos
                       + " barcos | " + cantidad_amarras + " amarras | Factor: "
                       + factor + " | Barcos: " + minimo + "–" + maximo
                       + " h";

    // El periodo entre mareas solo aparece si la corrida lo uso; sin el, el
    // titulo queda exactamente como antes.
    const std::optional<std::string> periodo_minimo =
        valor_metadato(filas, "periodo_marea_min");
    const std::optional<std::string> periodo_maximo =
        valor_metadato(filas, "periodo_marea_max");

    if (periodo_minimo.has_value() && periodo_maximo.has_value())
    {
        titulo += " | Mareas: cada "
                + formato_numero(periodo_minimo.value()) + "–"
                + formato_numero(periodo_maximo.value()) + " h";
    }

    return titulo;
}

// ---------------------------------------------------------------------------
// ruta_nueva
// ---------------------------------------------------------------------------

fs::path ruta_nueva(const fs::path& analisis)
{
    std::error_code ec;
    fs::create_directories(carpeta_salida(), ec);

    // re.sub(r"^analizado_", "grafico_", analisis.stem)
    std::string nombre = analisis.stem().string();

    const std::string prefijo = "analizado_";

    if (nombre.compare(0, prefijo.size(), prefijo) == 0)
    {
        nombre = "grafico_" + nombre.substr(prefijo.size());
    }

    // El original guardaba .png con matplotlib; aca se escribe un SVG
    fs::path ruta = carpeta_salida() / (nombre + ".svg");

    int contador = 2;

    while (fs::exists(ruta, ec))
    {
        ruta = carpeta_salida() / (nombre + "_" + std::to_string(contador)
                                   + ".svg");
        ++contador;
    }

    return ruta;
}

// ---------------------------------------------------------------------------
// preparar_datos / cantidad_bins / formato_tiempo
// ---------------------------------------------------------------------------

Datos preparar_datos(const std::vector<analizador::FilaLeida>& filas)
{
    Datos datos;

    for (const analizador::FilaLeida& fila : filas)
    {
        // fila.get("resultado", "NO_EVALUABLE"): el default solo aplica si la
        // columna no esta
        const analizador::FilaLeida::const_iterator encontrado =
            fila.find("resultado");

        const std::string resultado = encontrado == fila.end()
                                    ? "NO_EVALUABLE"
                                    : encontrado->second;

        ++datos.estados[resultado];

        const std::string cota_ganadora = obtener(fila, "cota_ganadora");

        if (cota_ganadora == "PROMEDIO"
            || cota_ganadora == "PACKING"
            || cota_ganadora == "MAREAS")
        {
            ++datos.cotas_ganadoras[cota_ganadora];
        }

        const std::optional<int> seed = numero_entero(obtener(fila, "seed"));
        const std::optional<double> diferencia =
            numero(obtener(fila, "brecha_horas"));
        const std::optional<int> mareas =
            numero_entero(obtener(fila, "brecha_mareas"));

        if (resultado != "NO_EVALUABLE"
            && seed.has_value()
            && diferencia.has_value())
        {
            Brecha brecha;
            brecha.seed = seed.value();
            brecha.diferencia = diferencia.value();
            brecha.mareas = mareas;

            datos.brechas.push_back(brecha);
        }

        const std::optional<double> tiempo =
            numero(obtener(fila, "tiempo_resolucion"));

        if (tiempo.has_value() && tiempo.value() >= 0.0)
        {
            datos.tiempos.push_back(tiempo.value());
        }
    }

    return datos;
}

int cantidad_bins(std::size_t cantidad_valores)
{
    const int raiz = static_cast<int>(
        std::ceil(std::sqrt(static_cast<double>(cantidad_valores))));

    return std::min(20, std::max(1, raiz));
}

std::string formato_tiempo(double segundos)
{
    if (segundos >= 60.0)
    {
        return formato_fijo(segundos / 60.0, 2) + " min";
    }

    return formato_fijo(segundos, 2) + " s";
}

// ---------------------------------------------------------------------------
// Capa de dibujo
//
// Lo que en Python hacia matplotlib. Se trabaja en pixeles con la misma
// equivalencia que usa solver/visualizacion.cpp (figsize en pulgadas por
// 100 dpi), y cada panel es un Ejes que sabe pasar de coordenadas de datos a
// pixeles.
// ---------------------------------------------------------------------------

namespace
{

// Un panel del 2x2: la celda completa y, adentro, el area de dibujo
struct Ejes
{
    // Celda (para el titulo del panel)
    double celda_x = 0.0;
    double celda_y = 0.0;
    double celda_ancho = 0.0;
    double celda_alto = 0.0;

    // Area de dibujo, en pixeles
    double x0 = 0.0;
    double y0 = 0.0;  // arriba
    double x1 = 0.0;
    double y1 = 0.0;  // abajo

    // Limites de los datos
    double xmin = 0.0;
    double xmax = 1.0;
    double ymin = 0.0;
    double ymax = 1.0;

    double px(double valor) const
    {
        if (xmax == xmin)
        {
            return (x0 + x1) / 2.0;
        }

        return x0 + (valor - xmin) / (xmax - xmin) * (x1 - x0);
    }

    double py(double valor) const
    {
        if (ymax == ymin)
        {
            return (y0 + y1) / 2.0;
        }

        // El eje Y del SVG crece hacia abajo
        return y1 - (valor - ymin) / (ymax - ymin) * (y1 - y0);
    }

    // El transform=ax.transAxes de matplotlib: (0,0) abajo a la izquierda
    double px_relativo(double fraccion) const
    {
        return x0 + fraccion * (x1 - x0);
    }

    double py_relativo(double fraccion) const
    {
        return y1 - fraccion * (y1 - y0);
    }
};

// Tamanos de letra del original, en puntos (1 punto = 100/72 pixeles)
const double PUNTO_A_PIXEL = 100.0 / 72.0;

double letra(double puntos)
{
    return puntos * PUNTO_A_PIXEL;
}

// -----------------------------------------------------------------------
// Primitivas del SVG
// -----------------------------------------------------------------------

void rectangulo(std::ostringstream& svg,
                double x,
                double y,
                double ancho,
                double alto,
                const std::string& relleno,
                const std::string& borde = "none",
                double grosor = 1.0,
                double opacidad = 1.0)
{
    svg << "  <rect x=\"" << num(x) << "\" y=\"" << num(y) << "\" width=\""
        << num(ancho) << "\" height=\"" << num(alto) << "\" fill=\"" << relleno
        << "\"";

    if (opacidad != 1.0)
    {
        svg << " fill-opacity=\"" << num(opacidad) << "\"";
    }

    if (borde != "none")
    {
        svg << " stroke=\"" << borde << "\" stroke-width=\"" << num(grosor)
            << "\"";
    }

    svg << "/>\n";
}

void linea(std::ostringstream& svg,
           double x1,
           double y1,
           double x2,
           double y2,
           const std::string& color,
           double grosor = 1.0,
           const std::string& guiones = "")
{
    svg << "  <line x1=\"" << num(x1) << "\" y1=\"" << num(y1) << "\" x2=\""
        << num(x2) << "\" y2=\"" << num(y2) << "\" stroke=\"" << color
        << "\" stroke-width=\"" << num(grosor) << "\"";

    if (!guiones.empty())
    {
        svg << " stroke-dasharray=\"" << guiones << "\"";
    }

    svg << "/>\n";
}

// Parte un texto por los saltos de linea, como hacen las etiquetas de
// matplotlib con "\n"
std::vector<std::string> renglones(const std::string& texto)
{
    std::vector<std::string> partes;
    std::string actual;

    for (char caracter : texto)
    {
        if (caracter == '\n')
        {
            partes.push_back(actual);
            actual.clear();
        }
        else
        {
            actual += caracter;
        }
    }

    partes.push_back(actual);

    return partes;
}

// ha: "start" | "middle" | "end"   va: "top" | "center" | "bottom"
void texto(std::ostringstream& svg,
           double x,
           double y,
           const std::string& contenido,
           double tamanio,
           const std::string& color,
           const std::string& ha = "middle",
           const std::string& va = "center",
           bool negrita = false)
{
    const std::vector<std::string> partes = renglones(contenido);

    const double alto_renglon = tamanio * 1.2;

    // Se calcula la linea de base del primer renglon
    double base = y;

    if (va == "center")
    {
        base = y - (static_cast<double>(partes.size()) - 1.0) * alto_renglon
                   / 2.0
             + tamanio * 0.36;
    }
    else if (va == "top")
    {
        base = y + tamanio * 0.9;
    }
    else if (va == "bottom")
    {
        base = y - (static_cast<double>(partes.size()) - 1.0) * alto_renglon;
    }

    for (std::size_t i = 0; i < partes.size(); ++i)
    {
        svg << "  <text x=\"" << num(x) << "\" y=\""
            << num(base + static_cast<double>(i) * alto_renglon)
            << "\" font-family=\"DejaVu Sans, Helvetica, Arial, sans-serif\""
            << " font-size=\"" << num(tamanio) << "\" fill=\"" << color
            << "\" text-anchor=\"" << ha << "\"";

        if (negrita)
        {
            svg << " font-weight=\"bold\"";
        }

        svg << ">" << escapar(partes[i]) << "</text>\n";
    }
}

// -----------------------------------------------------------------------
// Marcas de los ejes
//
// matplotlib usa MaxNLocator; aca se eligen pasos "redondos" (1, 2, 2.5, 5
// por decada), que da marcas iguales o muy parecidas.
// -----------------------------------------------------------------------

std::vector<double> marcas(double minimo, double maximo, int objetivo)
{
    std::vector<double> valores;

    if (!(maximo > minimo))
    {
        valores.push_back(minimo);
        return valores;
    }

    const double crudo = (maximo - minimo) / std::max(1, objetivo);
    const double magnitud = std::pow(10.0, std::floor(std::log10(crudo)));

    const double candidatos[] = {1.0, 2.0, 2.5, 5.0, 10.0};

    double paso = 10.0 * magnitud;

    for (double candidato : candidatos)
    {
        if (candidato * magnitud >= crudo)
        {
            paso = candidato * magnitud;
            break;
        }
    }

    const double primera = std::ceil(minimo / paso) * paso;

    for (double valor = primera; valor <= maximo + paso * 1e-9; valor += paso)
    {
        // El -0 que puede dejar la cuenta no se muestra
        valores.push_back(valor == 0.0 ? 0.0 : valor);
    }

    return valores;
}

// Las etiquetas de las marcas, con los decimales que haga falta
std::string etiqueta_marca(double valor, double paso)
{
    // Los decimales que necesita el paso: con 0.25 hacen falta dos, no uno
    int decimales = 0;

    for (double resto = paso;
         std::fabs(resto - std::round(resto)) > 1e-9 && decimales < 6;
         resto *= 10.0)
    {
        ++decimales;
    }

    return formato_fijo(valor, decimales);
}

// El set_facecolor + grilla + marcas + nombres de ejes de matplotlib, con el
// estilo seaborn-v0_8-whitegrid (fondo blanco, grilla gris, sin bordes)
void dibujar_ejes(std::ostringstream& svg,
                  const Ejes& ejes,
                  const std::vector<double>& marcas_x,
                  const std::vector<double>& marcas_y,
                  double paso_x,
                  double paso_y,
                  const std::string& titulo,
                  const std::string& nombre_x,
                  const std::string& nombre_y,
                  const std::vector<std::string>& etiquetas_x = {})
{
    rectangulo(svg,
               ejes.x0,
               ejes.y0,
               ejes.x1 - ejes.x0,
               ejes.y1 - ejes.y0,
               COLOR_FONDO_EJES);

    for (double valor : marcas_y)
    {
        const double y = ejes.py(valor);

        linea(svg, ejes.x0, y, ejes.x1, y, COLOR_GRILLA, 0.8);

        texto(svg,
              ejes.x0 - 8.0,
              y,
              etiqueta_marca(valor, paso_y),
              letra(9.0),
              COLOR_TEXTO_TIEMPOS,
              "end",
              "center");
    }

    for (std::size_t i = 0; i < marcas_x.size(); ++i)
    {
        const double x = ejes.px(marcas_x[i]);

        linea(svg, x, ejes.y0, x, ejes.y1, COLOR_GRILLA, 0.8);

        const std::string etiqueta = i < etiquetas_x.size()
                                   ? etiquetas_x[i]
                                   : etiqueta_marca(marcas_x[i], paso_x);

        texto(svg,
              x,
              ejes.y1 + 6.0,
              etiqueta,
              letra(9.0),
              COLOR_TEXTO_TIEMPOS,
              "middle",
              "top");
    }

    if (!titulo.empty())
    {
        texto(svg,
              (ejes.x0 + ejes.x1) / 2.0,
              ejes.y0 - 14.0,
              titulo,
              letra(12.0),
              "black",
              "middle",
              "center",
              true);
    }

    if (!nombre_x.empty())
    {
        texto(svg,
              (ejes.x0 + ejes.x1) / 2.0,
              ejes.y1 + 38.0,
              nombre_x,
              letra(10.0),
              "black",
              "middle",
              "center");
    }

    if (!nombre_y.empty())
    {
        const double x = ejes.x0 - 46.0;
        const double y = (ejes.y0 + ejes.y1) / 2.0;

        svg << "  <g transform=\"rotate(-90 " << num(x) << " " << num(y)
            << ")\">\n";

        texto(svg, x, y, nombre_y, letra(10.0), "black", "middle", "center");

        svg << "  </g>\n";
    }
}

// El sin_datos(ax, mensaje) de Python
void sin_datos(std::ostringstream& svg,
               const Ejes& ejes,
               const std::string& titulo,
               const std::string& mensaje)
{
    rectangulo(svg,
               ejes.x0,
               ejes.y0,
               ejes.x1 - ejes.x0,
               ejes.y1 - ejes.y0,
               COLOR_FONDO_EJES);

    texto(svg,
          (ejes.x0 + ejes.x1) / 2.0,
          (ejes.y0 + ejes.y1) / 2.0,
          mensaje,
          letra(10.0),
          COLOR_SIN_DATOS,
          "middle",
          "center");

    if (!titulo.empty())
    {
        texto(svg,
              (ejes.x0 + ejes.x1) / 2.0,
              ejes.y0 - 14.0,
              titulo,
              letra(12.0),
              "black",
              "middle",
              "center",
              true);
    }
}

// -----------------------------------------------------------------------
// Histograma
// -----------------------------------------------------------------------

struct Histograma
{
    std::vector<double> bordes;
    std::vector<int> cantidades;
};

// Equivalente a numpy.histogram: bins iguales entre el minimo y el maximo, y
// el ultimo bin incluye el borde derecho
Histograma histograma(const std::vector<double>& valores, int bins)
{
    Histograma resultado;

    double minimo = *std::min_element(valores.begin(), valores.end());
    double maximo = *std::max_element(valores.begin(), valores.end());

    // Lo mismo que hace matplotlib cuando todos los valores son iguales
    if (minimo == maximo)
    {
        minimo -= 0.5;
        maximo += 0.5;
    }

    const double ancho = (maximo - minimo) / bins;

    resultado.bordes.reserve(static_cast<std::size_t>(bins) + 1);

    for (int i = 0; i <= bins; ++i)
    {
        resultado.bordes.push_back(minimo + ancho * i);
    }

    resultado.cantidades.assign(static_cast<std::size_t>(bins), 0);

    for (double valor : valores)
    {
        int indice = static_cast<int>((valor - minimo) / ancho);

        if (indice >= bins)
        {
            indice = bins - 1;  // el borde derecho entra en el ultimo bin
        }

        if (indice < 0)
        {
            indice = 0;
        }

        ++resultado.cantidades[static_cast<std::size_t>(indice)];
    }

    return resultado;
}

void dibujar_histograma(std::ostringstream& svg,
                        const Ejes& ejes,
                        const Histograma& datos,
                        const std::string& color)
{
    for (std::size_t i = 0; i < datos.cantidades.size(); ++i)
    {
        if (datos.cantidades[i] == 0)
        {
            continue;
        }

        const double x = ejes.px(datos.bordes[i]);
        const double ancho = ejes.px(datos.bordes[i + 1]) - x;
        const double y = ejes.py(datos.cantidades[i]);

        rectangulo(svg,
                   x,
                   y,
                   ancho,
                   ejes.py(0.0) - y,
                   color,
                   "white",
                   1.0,
                   0.88);  // el alpha=0.88 del original
    }
}

} // namespace

// ---------------------------------------------------------------------------
// grafico_estados: la torta tipo dona
// ---------------------------------------------------------------------------

namespace
{

// Un punto del borde de la dona. Los angulos van en grados, antihorarios, con
// el 0 en el eje x positivo, igual que matplotlib.
void punto_circulo(std::ostringstream& svg,
                   double cx,
                   double cy,
                   double radio,
                   double grados)
{
    const double radianes = grados * M_PI / 180.0;

    svg << num(cx + radio * std::cos(radianes)) << " "
        << num(cy - radio * std::sin(radianes));
}

void porcion(std::ostringstream& svg,
             double cx,
             double cy,
             double radio_externo,
             double radio_interno,
             double desde,
             double hasta,
             const std::string& color)
{
    // Un arco de 360 grados exactos empieza y termina en el mismo punto, y
    // asi el SVG no dibuja nada. Cuando hay un solo estado (la porcion es
    // toda la torta) se parte en dos mitades.
    if (hasta - desde >= 360.0 - 1e-9)
    {
        const double mitad = desde + 180.0;

        porcion(svg, cx, cy, radio_externo, radio_interno, desde, mitad,
                color);
        porcion(svg, cx, cy, radio_externo, radio_interno, mitad, hasta,
                color);

        return;
    }

    const double arco_grande = (hasta - desde) > 180.0 ? 1.0 : 0.0;

    svg << "  <path d=\"M ";
    punto_circulo(svg, cx, cy, radio_interno, desde);
    svg << " L ";
    punto_circulo(svg, cx, cy, radio_externo, desde);
    svg << " A " << num(radio_externo) << " " << num(radio_externo)
        << " 0 " << num(arco_grande) << " 0 ";
    punto_circulo(svg, cx, cy, radio_externo, hasta);
    svg << " L ";
    punto_circulo(svg, cx, cy, radio_interno, hasta);
    svg << " A " << num(radio_interno) << " " << num(radio_interno)
        << " 0 " << num(arco_grande) << " 1 ";
    punto_circulo(svg, cx, cy, radio_interno, desde);
    svg << " Z\" fill=\"" << color
        << "\" stroke=\"white\" stroke-width=\"1.5\"/>\n";
}

void grafico_estados(std::ostringstream& svg,
                     const Ejes& ejes,
                     const std::map<std::string, int>& estados)
{
    // [estado for estado in COLORES if estados.get(estado, 0)]
    std::vector<std::string> orden;

    for (const std::string& estado : ESTADOS)
    {
        const std::map<std::string, int>::const_iterator encontrado =
            estados.find(estado);

        if (encontrado != estados.end() && encontrado->second != 0)
        {
            orden.push_back(estado);
        }
    }

    if (orden.empty())
    {
        sin_datos(svg,
                  ejes,
                  "Calidad de la solución",
                  "Sin resultados para mostrar");
        return;
    }

    rectangulo(svg,
               ejes.x0,
               ejes.y0,
               ejes.x1 - ejes.x0,
               ejes.y1 - ejes.y0,
               COLOR_FONDO_EJES);

    int total = 0;

    for (const std::string& estado : orden)
    {
        total += estados.at(estado);
    }

    // La torta no tiene ejes, asi que matplotlib la centra en la celda entera
    // y no en el area de dibujo que usan los otros paneles.
    const double cx = ejes.celda_x + ejes.celda_ancho / 2.0;
    const double cy = ejes.y0 + (ejes.celda_y + ejes.celda_alto - ejes.y0)
                               / 2.0;

    // Se deja lugar para las etiquetas de afuera (labeldistance=1.1)
    const double radio = std::min(ejes.celda_ancho,
                                  ejes.celda_y + ejes.celda_alto - ejes.y0)
                       / 2.0 * 0.80;

    // wedgeprops={"width": 0.48}
    const double radio_interno = radio * (1.0 - 0.48);

    // startangle=90 y sentido antihorario, como matplotlib
    double angulo = 90.0;

    for (const std::string& estado : orden)
    {
        const int cantidad = estados.at(estado);

        const double fraccion =
            static_cast<double>(cantidad) / static_cast<double>(total);
        const double abarca = fraccion * 360.0;

        porcion(svg,
                cx,
                cy,
                radio,
                radio_interno,
                angulo,
                angulo + abarca,
                color_de(estado));

        const double medio = angulo + abarca / 2.0;
        const double radianes = medio * M_PI / 180.0;

        // labeldistance=1.1
        const double x_etiqueta = cx + radio * 1.1 * std::cos(radianes);
        const double y_etiqueta = cy - radio * 1.1 * std::sin(radianes);

        texto(svg,
              x_etiqueta,
              y_etiqueta,
              etiqueta_de(estado),
              letra(10.0),
              "black",
              std::cos(radianes) >= 0.0 ? "start" : "end",
              "center");

        // autopct con pctdistance=0.6: "{porcentaje:.1f}%\n({cantidad})"
        const double porcentaje = fraccion * 100.0;

        const double x_porcentaje = cx + radio * 0.6 * std::cos(radianes);
        const double y_porcentaje = cy - radio * 0.6 * std::sin(radianes);

        texto(svg,
              x_porcentaje,
              y_porcentaje,
              formato_fijo(porcentaje, 1) + "%\n(" + std::to_string(cantidad)
                  + ")",
              letra(10.0),
              "black",
              "middle",
              "center");

        angulo += abarca;
    }

    texto(svg,
          cx,
          cy,
          std::to_string(total) + "\ninstancias",
          letra(15.0),
          "black",
          "middle",
          "center",
          true);

    texto(svg,
          cx,
          ejes.y0 - 14.0,
          "Calidad de la solución",
          letra(12.0),
          "black",
          "middle",
          "center",
          true);
}

// -----------------------------------------------------------------------
// grafico_horas
// -----------------------------------------------------------------------

void grafico_horas(std::ostringstream& svg,
                   Ejes ejes,
                   const std::vector<Brecha>& brechas)
{
    const std::string titulo = "Diferencia horaria respecto de la cota";

    std::vector<double> diferencias;

    for (const Brecha& brecha : brechas)
    {
        diferencias.push_back(brecha.diferencia);
    }

    if (diferencias.empty())
    {
        sin_datos(svg, ejes, titulo, "Sin brechas horarias evaluables");
        return;
    }

    const Histograma datos =
        histograma(diferencias, cantidad_bins(diferencias.size()));

    const int maximo =
        *std::max_element(datos.cantidades.begin(), datos.cantidades.end());

    // El margen del 5% que matplotlib agrega a los limites de los datos
    const double ancho_datos = datos.bordes.back() - datos.bordes.front();

    ejes.xmin = datos.bordes.front() - ancho_datos * 0.05;
    ejes.xmax = datos.bordes.back() + ancho_datos * 0.05;
    ejes.ymin = 0.0;
    ejes.ymax = maximo * 1.05;

    const std::vector<double> marcas_x = marcas(ejes.xmin, ejes.xmax, 6);
    const std::vector<double> marcas_y = marcas(0.0, ejes.ymax, 5);

    dibujar_ejes(svg,
                 ejes,
                 marcas_x,
                 marcas_y,
                 marcas_x.size() > 1 ? marcas_x[1] - marcas_x[0] : 1.0,
                 marcas_y.size() > 1 ? marcas_y[1] - marcas_y[0] : 1.0,
                 titulo,
                 "Tmax − cota ajustada (horas)",
                 "Cantidad de instancias");

    dibujar_histograma(svg, ejes, datos, COLOR_HISTOGRAMA);

    // ax.axvline(promedio, linestyle="--", linewidth=2)
    const double media = promedio(diferencias);

    linea(svg,
          ejes.px(media),
          ejes.y0,
          ejes.px(media),
          ejes.y1,
          COLOR_PROMEDIO,
          2.0,
          "7,4");

    texto(svg,
          ejes.px_relativo(0.98),
          ejes.py_relativo(0.95),
          "Promedio: " + formato_fijo(media, 2) + " h",
          letra(10.0),
          COLOR_TEXTO_PROMEDIO,
          "end",
          "top");
}

// -----------------------------------------------------------------------
// grafico_mareas
// -----------------------------------------------------------------------

void grafico_mareas(std::ostringstream& svg,
                    Ejes ejes,
                    const std::vector<Brecha>& brechas)
{
    const std::string titulo = "Diferencia en cantidad de mareas";

    // El Counter de Python; el std::map ya queda ordenado, que es el
    // sorted(conteos) del original
    std::map<int, int> conteos;

    for (const Brecha& brecha : brechas)
    {
        if (brecha.mareas.has_value())
        {
            ++conteos[brecha.mareas.value()];
        }
    }

    if (conteos.empty())
    {
        sin_datos(svg, ejes, titulo, "Sin brechas entre mareas evaluables");
        return;
    }

    std::vector<int> distancias;
    std::vector<int> cantidades;

    for (const std::pair<const int, int>& par : conteos)
    {
        distancias.push_back(par.first);
        cantidades.push_back(par.second);
    }

    std::vector<std::string> etiquetas;

    for (int distancia : distancias)
    {
        if (distancia == 0)
        {
            etiquetas.push_back("Misma\nmarea");
        }
        else if (distancia == 1)
        {
            etiquetas.push_back("1 marea\ndespués");
        }
        else
        {
            etiquetas.push_back(std::to_string(distancia)
                                + " mareas\ndespués");
        }
    }

    const int maximo =
        *std::max_element(cantidades.begin(), cantidades.end());

    const double ancho_barra = 0.65;

    // Limites de un bar(): de -width/2 a n-1+width/2, mas el margen del 5%
    const double desde = -ancho_barra / 2.0;
    const double hasta = static_cast<double>(distancias.size()) - 1.0
                       + ancho_barra / 2.0;
    const double margen = (hasta - desde) * 0.05;

    ejes.xmin = desde - margen;
    ejes.xmax = hasta + margen;
    ejes.ymin = 0.0;

    // Se deja aire arriba para las etiquetas de bar_label
    ejes.ymax = maximo * 1.22;

    std::vector<double> marcas_x;

    for (std::size_t i = 0; i < distancias.size(); ++i)
    {
        marcas_x.push_back(static_cast<double>(i));
    }

    const std::vector<double> marcas_y = marcas(0.0, ejes.ymax, 5);

    dibujar_ejes(svg,
                 ejes,
                 marcas_x,
                 marcas_y,
                 1.0,
                 marcas_y.size() > 1 ? marcas_y[1] - marcas_y[0] : 1.0,
                 titulo,
                 "",
                 "Cantidad de instancias",
                 etiquetas);

    int total = 0;

    for (int cantidad : cantidades)
    {
        total += cantidad;
    }

    for (std::size_t i = 0; i < distancias.size(); ++i)
    {
        const double centro = static_cast<double>(i);

        const double x = ejes.px(centro - ancho_barra / 2.0);
        const double ancho = ejes.px(centro + ancho_barra / 2.0) - x;
        const double y = ejes.py(cantidades[i]);

        rectangulo(svg,
                   x,
                   y,
                   ancho,
                   ejes.py(0.0) - y,
                   distancias[i] == 0 ? COLORES[0] : COLORES[1]);

        // ax.bar_label(..., padding=4)
        const double porcentaje = static_cast<double>(cantidades[i])
                                / static_cast<double>(total) * 100.0;

        texto(svg,
              x + ancho / 2.0,
              y - 4.0,
              std::to_string(cantidades[i]) + "\n("
                  + formato_fijo(porcentaje, 1) + "%)",
              letra(9.0),
              "black",
              "middle",
              "bottom");
    }
}

// -----------------------------------------------------------------------
// grafico_tiempos
// -----------------------------------------------------------------------

void grafico_tiempos(std::ostringstream& svg,
                     Ejes ejes,
                     const std::vector<double>& tiempos)
{
    const std::string titulo = "Tiempo de ejecución por instancia";

    if (tiempos.empty())
    {
        sin_datos(svg, ejes, titulo, "Sin tiempos de resolución disponibles");
        return;
    }

    const double mayor = *std::max_element(tiempos.begin(), tiempos.end());

    const double divisor = mayor >= 60.0 ? 60.0 : 1.0;
    const std::string unidad = divisor == 60.0 ? "minutos" : "segundos";

    std::vector<double> valores;

    for (double tiempo : tiempos)
    {
        valores.push_back(tiempo / divisor);
    }

    const double minimo = *std::min_element(tiempos.begin(), tiempos.end());
    const double media = promedio(tiempos);
    const double maximo = mayor;
    const double dispersion = desvio_poblacional(tiempos);

    const Histograma datos = histograma(valores, cantidad_bins(valores.size()));

    const int mas_alto =
        *std::max_element(datos.cantidades.begin(), datos.cantidades.end());

    const double ancho_datos = datos.bordes.back() - datos.bordes.front();

    ejes.xmin = datos.bordes.front() - ancho_datos * 0.05;
    ejes.xmax = datos.bordes.back() + ancho_datos * 0.05;
    ejes.ymin = 0.0;
    ejes.ymax = mas_alto * 1.05;

    const std::vector<double> marcas_x = marcas(ejes.xmin, ejes.xmax, 6);
    const std::vector<double> marcas_y = marcas(0.0, ejes.ymax, 5);

    dibujar_ejes(svg,
                 ejes,
                 marcas_x,
                 marcas_y,
                 marcas_x.size() > 1 ? marcas_x[1] - marcas_x[0] : 1.0,
                 marcas_y.size() > 1 ? marcas_y[1] - marcas_y[0] : 1.0,
                 titulo,
                 "Tiempo de resolución (" + unidad + ")",
                 "Cantidad de instancias");

    dibujar_histograma(svg, ejes, datos, COLOR_TIEMPOS);

    linea(svg,
          ejes.px(media / divisor),
          ejes.y0,
          ejes.px(media / divisor),
          ejes.y1,
          COLOR_TEXTO_TIEMPOS,
          2.0,
          "7,4");

    texto(svg,
          ejes.px_relativo(0.98),
          ejes.py_relativo(0.95),
          "Mín.: " + formato_tiempo(minimo) + "\n"
              + "Prom.: " + formato_tiempo(media) + "\n"
              + "Máx.: " + formato_tiempo(maximo) + "\n"
              + "Desv. estándar: " + formato_tiempo(dispersion),
          letra(9.0),
          COLOR_TEXTO_TIEMPOS,
          "end",
          "top");
}

// -----------------------------------------------------------------------
// Armado de la figura
// -----------------------------------------------------------------------

// El plt.subplots(2, 2) + tight_layout del original
Ejes panel(int fila, int columna)
{
    // Lugar reservado arriba para el suptitle (y=0.98 del original)
    const double alto_titulo = 58.0;

    const double ancho_celda = ANCHO / 2.0;
    const double alto_celda = (ALTO_GRAFICOS - alto_titulo) / 2.0;

    Ejes ejes;

    ejes.celda_x = columna * ancho_celda;
    ejes.celda_y = alto_titulo + fila * alto_celda;
    ejes.celda_ancho = ancho_celda;
    ejes.celda_alto = alto_celda;

    // Margenes de cada panel (el h_pad / w_pad del tight_layout)
    ejes.x0 = ejes.celda_x + 82.0;
    ejes.x1 = ejes.celda_x + ancho_celda - 40.0;
    ejes.y0 = ejes.celda_y + 44.0;
    ejes.y1 = ejes.celda_y + alto_celda - 64.0;

    return ejes;
}

// Le pide al sistema que abra el archivo (el plt.show() del original)
void mostrar_archivo(const fs::path& ruta)
{
    std::string comando;

#if defined(__APPLE__)
    comando = "open ";
#else
    comando = "xdg-open ";
#endif

    // Se cita la ruta por si tiene espacios
    comando += "'";

    for (char caracter : ruta.string())
    {
        if (caracter == '\'')
        {
            comando += "'\\''";
        }
        else
        {
            comando += caracter;
        }
    }

    comando += "' > /dev/null 2>&1";

    if (std::system(comando.c_str()) != 0)
    {
        std::cout << "No se pudo abrir el grafico automaticamente."
                  << std::endl;
    }
}

} // namespace

fs::path visualizar_archivo(const fs::path& analisis, bool mostrar)
{
    const std::vector<analizador::FilaLeida> filas =
        analizador::leer_dat(analisis);

    if (filas.empty())
    {
        throw std::invalid_argument(
            "El archivo analizado no contiene filas.");
    }

    const Datos datos = preparar_datos(filas);

    std::ostringstream svg;

    svg << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << num(ANCHO)
        << "\" height=\"" << num(ALTO) << "\" viewBox=\"0 0 " << num(ANCHO)
        << " " << num(ALTO) << "\">\n";

    // figura.patch.set_facecolor("#f8fafc")
    rectangulo(svg, 0.0, 0.0, ANCHO, ALTO, COLOR_FONDO_FIGURA);

    grafico_estados(svg, panel(0, 0), datos.estados);
    grafico_horas(svg, panel(0, 1), datos.brechas);
    grafico_mareas(svg, panel(1, 0), datos.brechas);
    grafico_tiempos(svg, panel(1, 1), datos.tiempos);

    const auto cantidad_cota = [&](const std::string& nombre)
    {
        const std::map<std::string, int>::const_iterator encontrada =
            datos.cotas_ganadoras.find(nombre);

        return encontrada == datos.cotas_ganadoras.end()
             ? 0
             : encontrada->second;
    };

    const int ganadoras_mareas = cantidad_cota("MAREAS");
    const int ganadoras_packing = cantidad_cota("PACKING");
    const int ganadoras_promedio = cantidad_cota("PROMEDIO");
    const int total_ganadoras = ganadoras_mareas
                              + ganadoras_packing
                              + ganadoras_promedio;

    linea(svg, 70.0, 1012.0, ANCHO - 70.0, 1012.0, COLOR_GRILLA, 1.0);

    texto(svg,
          ANCHO / 2.0,
          1024.0,
          "Mejor cota por instancia (en empates se elige Mareas)",
          letra(11.0),
          COLOR_TEXTO_TIEMPOS,
          "middle",
          "top",
          true);

    const std::string resumen_cotas = total_ganadoras == 0
        ? "Sin datos de cotas ganadoras en este archivo"
        : "Mareas: " + std::to_string(ganadoras_mareas)
            + "  |  Packing: " + std::to_string(ganadoras_packing)
            + "  |  Promedio: " + std::to_string(ganadoras_promedio)
            + "  |  Total evaluado: " + std::to_string(total_ganadoras);

    texto(svg,
          ANCHO / 2.0,
          1050.0,
          resumen_cotas,
          letra(10.0),
          COLOR_TEXTO_TIEMPOS,
          "middle",
          "top");

    // figura.suptitle(..., fontsize=16, fontweight="bold", y=0.98)
    texto(svg,
          ANCHO / 2.0,
          20.0,
          titulo_desde_metadatos(filas),
          letra(16.0),
          "black",
          "middle",
          "top",
          true);

    svg << "</svg>\n";

    const fs::path salida = ruta_nueva(analisis);

    std::ofstream archivo(salida);

    if (!archivo.is_open())
    {
        throw std::runtime_error(
            "No se pudo abrir para escribir " + salida.string());
    }

    archivo << svg.str();
    archivo.close();

    if (mostrar)
    {
        mostrar_archivo(salida);
    }

    std::cout << "Gráfico guardado en: " << salida.string() << std::endl;

    return salida;
}

} // namespace visualizador
