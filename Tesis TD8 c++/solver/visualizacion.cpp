#include "visualizacion.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Constantes de dibujo
//
// matplotlib usa pulgadas y puntos; aca se trabaja en pixeles con la misma
// equivalencia que usa matplotlib por defecto (100 dpi, 1 punto = 1/72").
// ---------------------------------------------------------------------------

namespace
{

const double DPI = 100.0;
const double PUNTO_A_PIXEL = DPI / 72.0;

// figsize=(14, max(5, cantidad_amarras * 0.8)) del original
const double ANCHO_PULGADAS = 14.0;
const double ALTO_MINIMO_PULGADAS = 5.0;
const double ALTO_POR_AMARRA_PULGADAS = 0.8;

// Margenes del area de dibujo (equivalente al tight_layout de matplotlib)
const double MARGEN_IZQUIERDA = 90.0;
const double MARGEN_DERECHA = 20.0;
// Espacio fijo de arriba (titulo); al valor real se le suma el largo de las
// etiquetas rotadas "Marea N", como hace el tight_layout de matplotlib
const double MARGEN_ARRIBA_BASE = 38.0;
const double MARGEN_ABAJO = 55.0;

// El margen del 5% que matplotlib agrega a los limites de los datos
const double MARGEN_DATOS = 0.05;

// Altura de las barras en unidades de datos (height=0.5 del original)
const double ALTURA_BARRA = 0.5;

// Tamanos de letra del original, en puntos
const double LETRA_MAREA = 8.0;
const double LETRA_BARCO = 9.0;
const double LETRA_EJES = 10.0;
const double LETRA_TITULO = 12.0;

// -----------------------------------------------------------------------
// Helpers de formato
// -----------------------------------------------------------------------

// Numero con hasta 3 decimales y sin ceros al final, para no llenar el SVG
// de digitos inutiles
std::string num(double valor)
{
    std::ostringstream salida;
    salida.precision(3);
    salida << std::fixed << valor;

    std::string texto = salida.str();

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

// Escapa los caracteres que no pueden ir sueltos en un SVG
std::string escapar(const std::string& texto)
{
    std::string res;
    res.reserve(texto.size());

    for (char c : texto)
    {
        if (c == '&')
        {
            res += "&amp;";
        }
        else if (c == '<')
        {
            res += "&lt;";
        }
        else if (c == '>')
        {
            res += "&gt;";
        }
        else if (c == '"')
        {
            res += "&quot;";
        }
        else
        {
            res += c;
        }
    }

    return res;
}

// -----------------------------------------------------------------------
// Marcas del eje X
//
// Equivalente simplificado del MaxNLocator de matplotlib: elige un paso
// "redondo" (1, 2 o 5 por una potencia de 10) para tener del orden de 10
// marcas en el rango visible.
// -----------------------------------------------------------------------

std::vector<double> marcas_eje(double minimo, double maximo)
{
    std::vector<double> marcas;

    double rango = maximo - minimo;

    if (rango <= 0.0)
    {
        marcas.push_back(minimo);
        return marcas;
    }

    double paso_crudo = rango / 10.0;
    double magnitud = std::pow(10.0, std::floor(std::log10(paso_crudo)));
    double normalizado = paso_crudo / magnitud;

    double paso;

    if (normalizado <= 1.0)
    {
        paso = magnitud;
    }
    else if (normalizado <= 2.0)
    {
        paso = 2.0 * magnitud;
    }
    else if (normalizado <= 5.0)
    {
        paso = 5.0 * magnitud;
    }
    else
    {
        paso = 10.0 * magnitud;
    }

    double primera = std::ceil(minimo / paso) * paso;

    for (double valor = primera; valor <= maximo + paso * 1e-9; valor += paso)
    {
        marcas.push_back(valor);
    }

    return marcas;
}

// -----------------------------------------------------------------------
// Color del barco segun su tiempo de servicio (igual que el original)
// -----------------------------------------------------------------------

std::string color_del_barco(double tiempo_servicio)
{
    if (tiempo_servicio <= 5.0)
    {
        return "gold";
    }

    if (tiempo_servicio <= 10.0)
    {
        return "orange";
    }

    return "red";
}

// Los nombres de color de matplotlib que usa el original
std::string color_hex(const std::string& nombre)
{
    if (nombre == "gold")
    {
        return "#ffd700";
    }

    if (nombre == "orange")
    {
        return "#ffa500";
    }

    if (nombre == "red")
    {
        return "#ff0000";
    }

    if (nombre == "gray")
    {
        return "#808080";
    }

    if (nombre == "lightblue")
    {
        return "#add8e6";
    }

    return nombre;
}

} // namespace

// ---------------------------------------------------------------------------
// visualizacion
// ---------------------------------------------------------------------------

void visualizacion(const PuertoPtr& puerto, const std::string& archivo)
{
    if (puerto == nullptr)
    {
        throw std::invalid_argument(
            "La visualizacion necesita un puerto valido.");
    }

    std::size_t cantidad_amarras = puerto->amarras.size();

    // ------------------------------------------------------------------
    // TAMANO DE LA FIGURA
    // ------------------------------------------------------------------

    double alto_pulgadas = std::max(
        ALTO_MINIMO_PULGADAS,
        static_cast<double>(cantidad_amarras) * ALTO_POR_AMARRA_PULGADAS);

    double ancho_total = ANCHO_PULGADAS * DPI;
    double alto_total = alto_pulgadas * DPI;

    // Las etiquetas "Marea N" van rotadas 90 grados arriba del area de dibujo,
    // asi que el margen superior tiene que dejarles lugar para no pisar el
    // titulo. Se estima el largo con el ancho tipico de la tipografia.
    std::size_t largo_etiqueta_marea = 0;

    for (const MareaPtr& marea : puerto->mareas)
    {
        std::string etiqueta = "Marea " + std::to_string(marea->ID);

        largo_etiqueta_marea = std::max(largo_etiqueta_marea,
                                        etiqueta.size());
    }

    double alto_etiquetas = static_cast<double>(largo_etiqueta_marea)
                            * LETRA_MAREA * PUNTO_A_PIXEL * 0.6
                            + 10.0;

    double margen_arriba = MARGEN_ARRIBA_BASE + alto_etiquetas;

    double ancho_area = ancho_total - MARGEN_IZQUIERDA - MARGEN_DERECHA;
    double alto_area = alto_total - margen_arriba - MARGEN_ABAJO;

    // ------------------------------------------------------------------
    // LIMITES DE LOS DATOS
    //
    // Como en matplotlib, al rango de los datos (barras y bandas de marea)
    // se le agrega un margen del 5% en cada lado.
    // ------------------------------------------------------------------

    double x_minimo = 0.0;
    double x_maximo = 0.0;
    bool hay_datos = false;

    // Los "sticky edges" de matplotlib: barh marca como pegado el borde donde
    // arranca la barra (el left), y en ese extremo NO agrega el margen del 5%.
    // axvspan solo pega los bordes en Y, asi que las mareas no cuentan aca.
    std::vector<double> bordes_pegados;

    auto considerar = [&](double valor)
    {
        if (!hay_datos)
        {
            x_minimo = valor;
            x_maximo = valor;
            hay_datos = true;
            return;
        }

        x_minimo = std::min(x_minimo, valor);
        x_maximo = std::max(x_maximo, valor);
    };

    for (const MareaPtr& marea : puerto->mareas)
    {
        considerar(marea->inicio);
        considerar(marea->fin);
    }

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        std::size_t cantidad = std::min(amarra->barcos.size(),
                                        amarra->tiempo_barco.size());

        for (std::size_t i = 0; i < cantidad; ++i)
        {
            const InfoBarco& info = amarra->tiempo_barco[i];

            double tiempo_servicio = amarra->barcos[i]->tiempo_servicio;

            // Barra del tiempo de servicio
            considerar(info.hora_entrada);
            considerar(info.hora_entrada + tiempo_servicio);
            bordes_pegados.push_back(info.hora_entrada);

            // Barra del tiempo desperdiciado
            if (info.desperdicio > 0.0)
            {
                double inicio_desperdicio = info.hora_entrada
                                            + tiempo_servicio;

                considerar(inicio_desperdicio);
                considerar(inicio_desperdicio + info.desperdicio);
                bordes_pegados.push_back(inicio_desperdicio);
            }
        }
    }

    if (!hay_datos)
    {
        x_minimo = 0.0;
        x_maximo = 1.0;
    }

    if (x_maximo <= x_minimo)
    {
        x_maximo = x_minimo + 1.0;
    }

    auto esta_pegado = [&](double valor)
    {
        return std::find(bordes_pegados.begin(),
                         bordes_pegados.end(),
                         valor) != bordes_pegados.end();
    };

    double margen_x = (x_maximo - x_minimo) * MARGEN_DATOS;

    double x_vista_minimo = esta_pegado(x_minimo)
                                ? x_minimo
                                : x_minimo - margen_x;

    double x_vista_maximo = esta_pegado(x_maximo)
                                ? x_maximo
                                : x_maximo + margen_x;

    // El eje Y va de 0.75 a cantidad_amarras + 0.25 (barras de alto 0.5
    // centradas en 1..cantidad_amarras), mas el margen del 5%
    double y_datos_minimo = 1.0 - ALTURA_BARRA / 2.0;
    double y_datos_maximo = static_cast<double>(cantidad_amarras)
                            + ALTURA_BARRA / 2.0;

    if (cantidad_amarras == 0)
    {
        y_datos_minimo = 0.0;
        y_datos_maximo = 1.0;
    }

    double margen_y = (y_datos_maximo - y_datos_minimo) * MARGEN_DATOS;
    double y_vista_minimo = y_datos_minimo - margen_y;
    double y_vista_maximo = y_datos_maximo + margen_y;

    // ------------------------------------------------------------------
    // CONVERSION DE COORDENADAS DE DATOS A PIXELES
    //
    // En el SVG la Y crece hacia abajo, asi que se invierte para que la
    // amarra 1 quede abajo, igual que en matplotlib.
    // ------------------------------------------------------------------

    double escala_x = ancho_area / (x_vista_maximo - x_vista_minimo);
    double escala_y = alto_area / (y_vista_maximo - y_vista_minimo);

    std::vector<std::string> lineas;

    // ------------------------------------------------------------------
    // ENCABEZADO
    // ------------------------------------------------------------------

    lineas.push_back("<?xml version=\"1.0\" encoding=\"UTF-8\"?>");
    lineas.push_back(
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""
        + num(ancho_total) + "\" height=\"" + num(alto_total)
        + "\" viewBox=\"0 0 " + num(ancho_total) + " "
        + num(alto_total) + "\">");

    // El rayado "//" del tiempo desperdiciado
    lineas.push_back("  <defs>");
    lineas.push_back(
        "    <pattern id=\"rayado\" width=\"6\" height=\"6\" "
        "patternUnits=\"userSpaceOnUse\" patternTransform=\"rotate(45)\">");
    lineas.push_back(
        "      <rect width=\"6\" height=\"6\" fill=\""
        + color_hex("gray") + "\"/>");
    lineas.push_back(
        "      <line x1=\"0\" y1=\"0\" x2=\"0\" y2=\"6\" "
        "stroke=\"black\" stroke-width=\"1.2\"/>");
    lineas.push_back("    </pattern>");
    lineas.push_back("  </defs>");

    lineas.push_back(
        "  <rect width=\"100%\" height=\"100%\" fill=\"white\"/>");

    // ------------------------------------------------------------------
    // MAREAS
    // ------------------------------------------------------------------

    lineas.push_back("  <!-- MAREAS -->");

    for (const MareaPtr& marea : puerto->mareas)
    {
        double x1 = MARGEN_IZQUIERDA
                    + (marea->inicio - x_vista_minimo) * escala_x;
        double x2 = MARGEN_IZQUIERDA
                    + (marea->fin - x_vista_minimo) * escala_x;

        lineas.push_back(
            "  <rect x=\"" + num(x1) + "\" y=\"" + num(margen_arriba)
            + "\" width=\"" + num(x2 - x1) + "\" height=\"" + num(alto_area)
            + "\" fill=\"" + color_hex("lightblue")
            + "\" fill-opacity=\"0.2\"/>");

        // Etiqueta "Marea N" centrada sobre la banda y rotada 90 grados,
        // apenas por encima del area de dibujo
        double x_centro = (x1 + x2) / 2.0;
        double y_etiqueta = margen_arriba - 4.0;

        std::string texto = escapar("Marea " + std::to_string(marea->ID));

        lineas.push_back(
            "  <text x=\"" + num(x_centro) + "\" y=\"" + num(y_etiqueta)
            + "\" transform=\"rotate(-90 " + num(x_centro) + " "
            + num(y_etiqueta) + ")\" text-anchor=\"start\" "
            "dominant-baseline=\"middle\" font-family=\"sans-serif\" "
            "font-size=\"" + num(LETRA_MAREA * PUNTO_A_PIXEL) + "\">"
            + texto + "</text>");
    }

    // ------------------------------------------------------------------
    // GRILLA DEL EJE X
    // ------------------------------------------------------------------

    lineas.push_back("  <!-- GRILLA -->");

    std::vector<double> marcas = marcas_eje(x_vista_minimo, x_vista_maximo);

    for (double marca : marcas)
    {
        double x = MARGEN_IZQUIERDA + (marca - x_vista_minimo) * escala_x;

        lineas.push_back(
            "  <line x1=\"" + num(x) + "\" y1=\"" + num(margen_arriba)
            + "\" x2=\"" + num(x) + "\" y2=\""
            + num(margen_arriba + alto_area)
            + "\" stroke=\"black\" stroke-opacity=\"0.35\" "
              "stroke-width=\"1\" stroke-dasharray=\"6,4\"/>");
    }

    // ------------------------------------------------------------------
    // AMARRAS Y BARCOS
    // ------------------------------------------------------------------

    lineas.push_back("  <!-- AMARRAS Y BARCOS -->");

    for (std::size_t i = 0; i < puerto->amarras.size(); ++i)
    {
        const AmarraPtr& amarra = puerto->amarras[i];

        double y = static_cast<double>(i) + 1.0;

        // Centro de la fila y borde superior de la barra, en pixeles
        double y_centro = margen_arriba
                          + (y_vista_maximo - y) * escala_y;
        double alto_barra = ALTURA_BARRA * escala_y;
        double y_barra = y_centro - alto_barra / 2.0;

        // zip(amarra.barcos, amarra.tiempo_barco) del original
        std::size_t cantidad = std::min(amarra->barcos.size(),
                                        amarra->tiempo_barco.size());

        for (std::size_t j = 0; j < cantidad; ++j)
        {
            const BarcoPtr& barco = amarra->barcos[j];
            const InfoBarco& info = amarra->tiempo_barco[j];

            int id_barco = info.id;
            double tiempo_desperdiciado = info.desperdicio;
            double hora_entrada = info.hora_entrada;

            double tiempo_servicio = barco->tiempo_servicio;

            // ------------------------------------------------------
            // COLOR SEGUN TIEMPO DE SERVICIO
            // ------------------------------------------------------

            std::string color_barco = color_del_barco(tiempo_servicio);

            // ------------------------------------------------------
            // TIEMPO DE SERVICIO DEL BARCO
            // ------------------------------------------------------

            double x_barra = MARGEN_IZQUIERDA
                             + (hora_entrada - x_vista_minimo) * escala_x;
            double ancho_barra = tiempo_servicio * escala_x;

            lineas.push_back(
                "  <rect x=\"" + num(x_barra) + "\" y=\"" + num(y_barra)
                + "\" width=\"" + num(ancho_barra) + "\" height=\""
                + num(alto_barra) + "\" fill=\"" + color_hex(color_barco)
                + "\" stroke=\"black\" stroke-width=\"1\"/>");

            // ------------------------------------------------------
            // TIEMPO DESPERDICIADO
            // ------------------------------------------------------

            if (tiempo_desperdiciado > 0.0)
            {
                double inicio_desperdicio = hora_entrada + tiempo_servicio;

                double x_desperdicio =
                    MARGEN_IZQUIERDA
                    + (inicio_desperdicio - x_vista_minimo) * escala_x;

                double ancho_desperdicio = tiempo_desperdiciado * escala_x;

                lineas.push_back(
                    "  <rect x=\"" + num(x_desperdicio) + "\" y=\""
                    + num(y_barra) + "\" width=\"" + num(ancho_desperdicio)
                    + "\" height=\"" + num(alto_barra)
                    + "\" fill=\"url(#rayado)\" stroke=\"black\" "
                      "stroke-width=\"1\"/>");
            }

            // ------------------------------------------------------
            // ID DEL BARCO
            // ------------------------------------------------------

            double centro_barco = hora_entrada + tiempo_servicio / 2.0;

            double x_texto = MARGEN_IZQUIERDA
                             + (centro_barco - x_vista_minimo) * escala_x;

            lineas.push_back(
                "  <text x=\"" + num(x_texto) + "\" y=\"" + num(y_centro)
                + "\" text-anchor=\"middle\" dominant-baseline=\"central\" "
                  "font-family=\"sans-serif\" font-size=\""
                + num(LETRA_BARCO * PUNTO_A_PIXEL)
                + "\" font-weight=\"bold\">B" + std::to_string(id_barco)
                + "</text>");
        }
    }

    // ------------------------------------------------------------------
    // EJES
    // ------------------------------------------------------------------

    lineas.push_back("  <!-- EJES -->");

    // Recuadro del area de dibujo
    lineas.push_back(
        "  <rect x=\"" + num(MARGEN_IZQUIERDA) + "\" y=\""
        + num(margen_arriba) + "\" width=\"" + num(ancho_area)
        + "\" height=\"" + num(alto_area)
        + "\" fill=\"none\" stroke=\"black\" stroke-width=\"1\"/>");

    // Marcas y numeros del eje X
    for (double marca : marcas)
    {
        double x = MARGEN_IZQUIERDA + (marca - x_vista_minimo) * escala_x;
        double y_base = margen_arriba + alto_area;

        lineas.push_back(
            "  <line x1=\"" + num(x) + "\" y1=\"" + num(y_base) + "\" x2=\""
            + num(x) + "\" y2=\"" + num(y_base + 4.0)
            + "\" stroke=\"black\" stroke-width=\"1\"/>");

        lineas.push_back(
            "  <text x=\"" + num(x) + "\" y=\"" + num(y_base + 18.0)
            + "\" text-anchor=\"middle\" font-family=\"sans-serif\" "
              "font-size=\"" + num(LETRA_EJES * PUNTO_A_PIXEL) + "\">"
            + num(marca) + "</text>");
    }

    // Etiquetas del eje Y: "Amarra N" (set_yticklabels del original)
    for (std::size_t i = 0; i < puerto->amarras.size(); ++i)
    {
        double y = static_cast<double>(i) + 1.0;

        double y_centro = margen_arriba + (y_vista_maximo - y) * escala_y;

        lineas.push_back(
            "  <line x1=\"" + num(MARGEN_IZQUIERDA - 4.0) + "\" y1=\""
            + num(y_centro) + "\" x2=\"" + num(MARGEN_IZQUIERDA)
            + "\" y2=\"" + num(y_centro)
            + "\" stroke=\"black\" stroke-width=\"1\"/>");

        std::string texto = escapar(
            "Amarra " + std::to_string(puerto->amarras[i]->ID));

        lineas.push_back(
            "  <text x=\"" + num(MARGEN_IZQUIERDA - 8.0) + "\" y=\""
            + num(y_centro)
            + "\" text-anchor=\"end\" dominant-baseline=\"central\" "
              "font-family=\"sans-serif\" font-size=\""
            + num(LETRA_EJES * PUNTO_A_PIXEL) + "\">" + texto + "</text>");
    }

    // Nombres de los ejes
    lineas.push_back(
        "  <text x=\"" + num(MARGEN_IZQUIERDA + ancho_area / 2.0) + "\" y=\""
        + num(alto_total - 14.0)
        + "\" text-anchor=\"middle\" font-family=\"sans-serif\" "
          "font-size=\"" + num(LETRA_EJES * PUNTO_A_PIXEL) + "\">Tiempo"
          "</text>");

    double y_centro_area = margen_arriba + alto_area / 2.0;

    lineas.push_back(
        "  <text x=\"18\" y=\"" + num(y_centro_area)
        + "\" transform=\"rotate(-90 18 " + num(y_centro_area)
        + ")\" text-anchor=\"middle\" font-family=\"sans-serif\" "
          "font-size=\"" + num(LETRA_EJES * PUNTO_A_PIXEL) + "\">Amarras"
          "</text>");

    // Titulo
    lineas.push_back(
        "  <text x=\"" + num(MARGEN_IZQUIERDA + ancho_area / 2.0)
        + "\" y=\"24\" text-anchor=\"middle\" font-family=\"sans-serif\" "
          "font-size=\"" + num(LETRA_TITULO * PUNTO_A_PIXEL) + "\">"
        + escapar("Visualización del Puerto") + "</text>");

    lineas.push_back("</svg>");

    // ------------------------------------------------------------------
    // ESCRITURA DEL ARCHIVO
    //
    // Reemplaza al plt.show() de matplotlib
    // ------------------------------------------------------------------

    std::ofstream salida(archivo);

    if (!salida.is_open())
    {
        throw std::runtime_error("No se pudo escribir el archivo " + archivo);
    }

    for (const std::string& linea : lineas)
    {
        salida << linea << "\n";
    }

    salida.close();

    std::cout << "Visualizacion escrita en " << archivo << std::endl;
}
