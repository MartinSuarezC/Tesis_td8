// Ejecuta experimento, analisis y visualizacion en un unico flujo.
//
// Traduccion a C++ de instancias/main.py
//
// Notas de la traduccion:
//  - El ArgumentParser de Python pasa a parsear_argumentos(), que acepta los
//    mismos argumentos y los mismos errores (codigo de salida 2 y mensaje por
//    stderr, igual que parser.error).
//  - Los argumentos que pueden faltar (el nargs="?" de argparse) son
//    std::optional, y pedir_entero / pedir_real de experimentador.hpp hacen el
//    input() con reintento.
//  - El dict que devuelve ejecutar_pipeline pasa a ser la struct Rutas.
//  - La visualizacion genera un SVG y no un PNG: ver visualizador.hpp.

#include "analizador.hpp"
#include "experimentador.hpp"
#include "visualizador.hpp"

#include <exception>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{

const std::string DESCRIPCION =
    "Genera las instancias, analiza la optimalidad y crea el grafico.";

const std::string USO =
    "uso: main [-h] [--pruebas PRUEBAS] [--mostrar]\n"
    "          [--constructor NOMBRE] [--list-constructors]\n"
    "          [amarras] [barcos] [mareas] [factor]\n"
    "          [duracion_minima] [duracion_maxima]\n"
    "          [periodo_minimo] [periodo_maximo]";

// Los argumentos de la linea de comandos, ya parseados
struct Argumentos
{
    std::optional<int> amarras;
    std::optional<int> barcos;
    std::optional<int> mareas;
    std::optional<double> factor;
    std::optional<int> duracion_minima;
    std::optional<int> duracion_maxima;

    // Periodo entre mareas, en horas y de inicio a inicio. Es opcional y solo
    // se pasa por linea de comandos: si no esta, las instancias salen igual
    // que siempre y el modo interactivo no pregunta nada nuevo.
    std::optional<double> periodo_minimo;
    std::optional<double> periodo_maximo;

    std::optional<int> pruebas;
    std::string constructor = "constructor1";
    bool listar_constructores = false;
    bool mostrar = false;
};

// Las rutas que devuelve ejecutar_pipeline
struct Rutas
{
    fs::path resultados;
    fs::path analisis;
    fs::path visualizacion;
};

// Equivalente a parser.error(): mensaje por stderr y codigo de salida 2
[[noreturn]] void error_de_uso(const std::string& mensaje)
{
    std::cerr << USO << "\n" << "main: error: " << mensaje << std::endl;

    std::exit(2);
}

void imprimir_ayuda()
{
    std::cout
        << USO << "\n\n"
        << DESCRIPCION << "\n\n"
        << "argumentos posicionales:\n"
        << "  amarras           cantidad de amarras del puerto\n"
        << "  barcos            cantidad de barcos\n"
        << "  mareas            cantidad de mareas\n"
        << "  factor            escala la duracion de cada marea\n"
        << "  duracion_minima   tiempo de servicio minimo de un barco\n"
        << "  duracion_maxima   tiempo de servicio maximo de un barco\n"
        << "  periodo_minimo    horas minimas entre el inicio de una marea y"
        << " el de la siguiente\n"
        << "  periodo_maximo    horas maximas entre el inicio de una marea y"
        << " el de la siguiente\n\n"
        << "opciones:\n"
        << "  -h, --help        muestra esta ayuda y termina\n"
        << "  --pruebas, --instancias PRUEBAS\n"
        << "                    cantidad de seeds a correr\n"
        << "  --mostrar         abre el grafico al finalizar, ademas de"
        << " guardarlo\n"
        << "  --constructor NOMBRE\n"
        << "                    constructor a ejecutar (default: constructor1)\n"
        << "  --list-constructors\n"
        << "                    lista los constructores disponibles y termina\n"
        << "\n"
        << "Lo que no se pase por linea de comandos se pregunta por consola,"
        << " menos el\nperiodo entre mareas: ese va de a dos y solo por aca."
        << " Sin el, las mareas se\nseparan como siempre (un hueco al azar de"
        << " 0 a 9.9 h)."
        << std::endl;
}

// int(texto) de argparse
int a_entero(const std::string& texto, const std::string& argumento)
{
    try
    {
        std::size_t leidos = 0;
        const int valor = std::stoi(texto, &leidos);

        if (leidos != texto.size())
        {
            throw std::invalid_argument("sobran caracteres");
        }

        return valor;
    }
    catch (const std::exception&)
    {
        error_de_uso("argument " + argumento + ": invalid int value: '"
                     + texto + "'");
    }
}

// float(texto) de argparse
double a_real(const std::string& texto, const std::string& argumento)
{
    try
    {
        std::size_t leidos = 0;
        const double valor = std::stod(texto, &leidos);

        if (leidos != texto.size())
        {
            throw std::invalid_argument("sobran caracteres");
        }

        return valor;
    }
    catch (const std::exception&)
    {
        error_de_uso("argument " + argumento + ": invalid float value: '"
                     + texto + "'");
    }
}

Argumentos parsear_argumentos(int cantidad, char** valores)
{
    Argumentos argumentos;

    // Los posicionales, en el orden en el que los declara argparse
    std::vector<std::string> posicionales;

    for (int i = 1; i < cantidad; ++i)
    {
        const std::string actual = valores[i];

        if (actual == "-h" || actual == "--help")
        {
            imprimir_ayuda();
            std::exit(0);
        }

        if (actual == "--mostrar")
        {
            argumentos.mostrar = true;
            continue;
        }

        if (actual == "--list-constructors")
        {
            argumentos.listar_constructores = true;
            continue;
        }

        if (actual == "--constructor")
        {
            if (i + 1 >= cantidad)
            {
                error_de_uso("argument --constructor: expected one argument");
            }
            argumentos.constructor = valores[++i];
            continue;
        }

        const std::string con_igual_constructor = "--constructor=";
        if (actual.compare(0, con_igual_constructor.size(),
                           con_igual_constructor) == 0)
        {
            argumentos.constructor =
                actual.substr(con_igual_constructor.size());
            continue;
        }

        if (actual == "--pruebas" || actual == "--instancias")
        {
            if (i + 1 >= cantidad)
            {
                error_de_uso("argument " + actual + ": expected one argument");
            }

            ++i;
            argumentos.pruebas = a_entero(valores[i], "--pruebas");
            continue;
        }

        // --pruebas=10 y --instancias=10
        const std::string con_igual_pruebas = "--pruebas=";
        const std::string con_igual_instancias = "--instancias=";

        if (actual.compare(0, con_igual_pruebas.size(), con_igual_pruebas)
            == 0)
        {
            argumentos.pruebas = a_entero(
                actual.substr(con_igual_pruebas.size()), "--pruebas");
            continue;
        }

        if (actual.compare(0,
                           con_igual_instancias.size(),
                           con_igual_instancias) == 0)
        {
            argumentos.pruebas = a_entero(
                actual.substr(con_igual_instancias.size()), "--pruebas");
            continue;
        }

        // Un guion al principio que no es ninguna opcion conocida: argparse
        // tampoco lo toma como posicional
        if (actual.size() > 1 && actual[0] == '-'
            && !std::isdigit(static_cast<unsigned char>(actual[1]))
            && actual[1] != '.')
        {
            error_de_uso("unrecognized arguments: " + actual);
        }

        posicionales.push_back(actual);
    }

    const std::vector<std::string> nombres = {
        "amarras",
        "barcos",
        "mareas",
        "factor",
        "duracion_minima",
        "duracion_maxima",
        "periodo_minimo",
        "periodo_maximo",
    };

    if (posicionales.size() > nombres.size())
    {
        std::string sobrantes;

        for (std::size_t i = nombres.size(); i < posicionales.size(); ++i)
        {
            if (!sobrantes.empty())
            {
                sobrantes += " ";
            }

            sobrantes += posicionales[i];
        }

        error_de_uso("unrecognized arguments: " + sobrantes);
    }

    for (std::size_t i = 0; i < posicionales.size(); ++i)
    {
        switch (i)
        {
            case 0:
                argumentos.amarras = a_entero(posicionales[i], nombres[i]);
                break;
            case 1:
                argumentos.barcos = a_entero(posicionales[i], nombres[i]);
                break;
            case 2:
                argumentos.mareas = a_entero(posicionales[i], nombres[i]);
                break;
            case 3:
                argumentos.factor = a_real(posicionales[i], nombres[i]);
                break;
            case 4:
                argumentos.duracion_minima =
                    a_entero(posicionales[i], nombres[i]);
                break;
            case 5:
                argumentos.duracion_maxima =
                    a_entero(posicionales[i], nombres[i]);
                break;
            case 6:
                argumentos.periodo_minimo =
                    a_real(posicionales[i], nombres[i]);
                break;
            default:
                argumentos.periodo_maximo =
                    a_real(posicionales[i], nombres[i]);
                break;
        }
    }

    return argumentos;
}

// Ejecuta las tres etapas y devuelve las rutas generadas.
Rutas ejecutar_pipeline(int amarras,
                        int barcos,
                        int mareas,
                        double factor,
                        int pruebas,
                        bool mostrar,
                        int duracion_minima,
                        int duracion_maxima,
                        const PeriodoOpcional& periodo,
                        const ConfiguracionConstructor& configuracion)
{
    std::cout << "\n========== 1. EXPERIMENTO ==========" << std::endl;

    const fs::path archivo_resultados = ejecutar_experimentos(
        amarras,
        barcos,
        mareas,
        factor,
        pruebas,
        duracion_minima,
        duracion_maxima,
        periodo,
        configuracion);

    std::cout << "\n========== 2. ANALISIS ==========" << std::endl;

    const fs::path archivo_analizado =
        analizador::analizar_archivo(archivo_resultados);

    std::cout << "\n========== 3. VISUALIZACION ==========" << std::endl;

    const fs::path archivo_grafico =
        visualizador::visualizar_archivo(archivo_analizado, mostrar);

    std::cout << "\n========== PROCESO COMPLETO ==========" << std::endl;
    std::cout << "Resultados:    " << archivo_resultados.string() << std::endl;
    std::cout << "Analisis:      " << archivo_analizado.string() << std::endl;
    std::cout << "Visualizacion: " << archivo_grafico.string() << std::endl;

    Rutas rutas;
    rutas.resultados = archivo_resultados;
    rutas.analisis = archivo_analizado;
    rutas.visualizacion = archivo_grafico;

    return rutas;
}

} // namespace

int main(int cantidad, char** valores)
{
    try
    {
        Argumentos argumentos = parsear_argumentos(cantidad, valores);

        const RegistroConstructores registro =
            crear_registro_constructores_estandar();
        if (argumentos.listar_constructores)
        {
            for (const std::string& nombre : registro.disponibles())
                std::cout << nombre << '\n';
            return 0;
        }

        // Falla temprano, antes de generar archivos, y enumera alternativas.
        registro.crear(argumentos.constructor);
        ConfiguracionConstructor configuracion;
        configuracion.nombre = argumentos.constructor;

        const bool argumentos_originales_completos =
            argumentos.amarras.has_value()
            && argumentos.barcos.has_value()
            && argumentos.mareas.has_value()
            && argumentos.factor.has_value()
            && argumentos.pruebas.has_value();

        // Si se paso el periodo, las duraciones tienen que estar si o si:
        // son posicionales anteriores, asi que ya vinieron. El chequeo de
        // abajo sigue siendo el de Python.
        if (argumentos_originales_completos
            && !argumentos.duracion_minima.has_value()
            && !argumentos.duracion_maxima.has_value())
        {
            argumentos.duracion_minima = DURACION_MINIMA_POR_DEFECTO;
            argumentos.duracion_maxima = DURACION_MAXIMA_POR_DEFECTO;
        }
        else if (argumentos_originales_completos
                 && (!argumentos.duracion_minima.has_value()
                     || !argumentos.duracion_maxima.has_value()))
        {
            error_de_uso(
                "Indique ambas duraciones o ninguna para usar el rango "
                "predeterminado.");
        }

        const int amarras =
            pedir_entero(argumentos.amarras, "Cantidad de amarras: ");
        const int barcos =
            pedir_entero(argumentos.barcos, "Cantidad de barcos: ");
        const int mareas =
            pedir_entero(argumentos.mareas, "Cantidad de mareas: ");
        const double factor = pedir_real(argumentos.factor, "Factor: ");

        const int duracion_minima = pedir_entero(
            argumentos.duracion_minima,
            "Duracion minima de barco ["
                + std::to_string(DURACION_MINIMA_POR_DEFECTO) + " h]: ",
            DURACION_MINIMA_POR_DEFECTO);

        const int duracion_maxima = pedir_entero(
            argumentos.duracion_maxima,
            "Duracion maxima de barco ["
                + std::to_string(DURACION_MAXIMA_POR_DEFECTO) + " h]: ",
            DURACION_MAXIMA_POR_DEFECTO);

        try
        {
            validar_rango_duraciones(duracion_minima, duracion_maxima);
        }
        catch (const std::exception& error)
        {
            error_de_uso(error.what());
        }

        // El periodo entre mareas va de a dos: o los dos o ninguno
        if (argumentos.periodo_minimo.has_value()
            != argumentos.periodo_maximo.has_value())
        {
            error_de_uso(
                "Indique los dos valores del periodo entre mareas o ninguno.");
        }

        PeriodoOpcional periodo;

        if (argumentos.periodo_minimo.has_value())
        {
            PeriodoMareas valores;
            valores.minimo = argumentos.periodo_minimo.value();
            valores.maximo = argumentos.periodo_maximo.value();

            periodo = valores;
        }

        try
        {
            validar_rango_periodos(periodo);
        }
        catch (const std::exception& error)
        {
            error_de_uso(error.what());
        }

        const int pruebas =
            pedir_entero(argumentos.pruebas, "Cantidad de pruebas: ");

        ejecutar_pipeline(amarras,
                          barcos,
                          mareas,
                          factor,
                          pruebas,
                          argumentos.mostrar,
                          duracion_minima,
                          duracion_maxima,
                          periodo,
                          configuracion);
    }
    catch (const std::exception& error)
    {
        // Python cortaria con un traceback y codigo de salida 1
        std::cerr << error.what() << std::endl;
        return 1;
    }

    return 0;
}
