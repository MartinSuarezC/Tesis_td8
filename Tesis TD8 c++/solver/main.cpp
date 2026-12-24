#include "busqueda_local.hpp"
#include "constructor_reduccion_amarras.hpp"
#include "registro_constructores.hpp"
#include "visualizacion.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Traduccion a C++ de solver/main.py
//
// Notas de la traduccion:
//  - leer_datos devuelve una struct en lugar de la tupla
//    (barcos, mareas, cant_amarras).
//  - Los tiempos de servicio se leen como int (igual que el int(tiempo) de
//    Python) y se convierten a double recien al armar el Puerto, para que el
//    print(barcos) del final imprima exactamente lo mismo.

// (barcos, mareas, cant_amarras)
struct Datos
{
    std::vector<std::pair<int, int>> barcos;
    std::vector<std::tuple<int, double, double>> mareas;
    int cant_amarras;
};

Datos leer_datos(const std::string& archivo_barcos = "ships.dat",
                 const std::string& archivo_mareas = "tides.dat")
{
    std::vector<std::pair<int, int>> barcos;
    std::vector<std::tuple<int, double, double>> mareas;
    int cant_amarras = 0;

    // Leo ships.dat
    {
        std::ifstream archivo(archivo_barcos);

        if (!archivo.is_open())
        {
            throw std::runtime_error(
                "No se pudo abrir el archivo " + archivo_barcos);
        }

        // Primera linea = cantidad de amarras
        std::string primera_linea;
        std::getline(archivo, primera_linea);
        cant_amarras = std::stoi(primera_linea);

        // Resto = ID barco + tiempo de servicio
        std::string linea;

        while (std::getline(archivo, linea))
        {
            std::istringstream campos(linea);

            std::string id_barco;
            std::string tiempo;

            if (!(campos >> id_barco >> tiempo))
            {
                continue;
            }

            barcos.push_back(std::make_pair(std::stoi(id_barco),
                                            std::stoi(tiempo)));
        }
    }

    // Leo tides.dat
    {
        std::ifstream archivo(archivo_mareas);

        if (!archivo.is_open())
        {
            throw std::runtime_error(
                "No se pudo abrir el archivo " + archivo_mareas);
        }

        std::string linea;

        while (std::getline(archivo, linea))
        {
            std::istringstream campos(linea);

            std::string id_marea;
            std::string inicio;
            std::string fin;

            if (!(campos >> id_marea >> inicio >> fin))
            {
                continue;
            }

            mareas.push_back(std::make_tuple(std::stoi(id_marea),
                                             std::stod(inicio),
                                             std::stod(fin)));
        }
    }

    Datos datos;
    datos.barcos = barcos;
    datos.mareas = mareas;
    datos.cant_amarras = cant_amarras;

    return datos;
}

int main(int argc, char** argv)
{
    try
    {
        ConfiguracionConstructor configuracion;
        bool listar_constructores = false;
        for (int i = 1; i < argc; ++i)
        {
            const std::string argumento = argv[i];
            if (argumento == "--list-constructors")
            {
                listar_constructores = true;
            }
            else if (argumento == "--constructor")
            {
                if (i + 1 >= argc)
                    throw std::invalid_argument(
                        "--constructor requiere un nombre.");
                configuracion.nombre = argv[++i];
            }
            else if (argumento.compare(0, 14, "--constructor=") == 0)
            {
                configuracion.nombre = argumento.substr(14);
            }
            else
            {
                throw std::invalid_argument(
                    "Opcion desconocida '" + argumento
                    + "'. Use --constructor NOMBRE o --list-constructors.");
            }
        }

        const RegistroConstructores registro =
            crear_registro_constructores_estandar();
        if (listar_constructores)
        {
            for (const std::string& nombre : registro.disponibles())
                std::cout << nombre << '\n';
            return 0;
        }

        // Leo los archivos
        Datos datos = leer_datos();

        // El Puerto trabaja con tiempos de servicio en double
        std::vector<std::pair<int, double>> barcos_puerto;
        barcos_puerto.reserve(datos.barcos.size());

        for (const std::pair<int, int>& barco : datos.barcos)
        {
            barcos_puerto.push_back(
                std::make_pair(barco.first, static_cast<double>(barco.second)));
        }

        // Selecciono, ejecuto y valido el constructor por medio del registro.
        const ResultadoEjecucionConstructor ejecucion = ejecutar_constructor(
            registro, barcos_puerto, datos.mareas, datos.cant_amarras,
            configuracion, "ships.dat/tides.dat");
        PuertoPtr puerto = ejecucion.solucion;
        const DiagnosticoConstruccion& diagnostico = ejecucion.diagnostico;

        // El constructor no pudo colocar todos los barcos.
        if (puerto == nullptr)
        {
            std::cerr << "\nNO SE PUDO POR FALTA DE MAREAS\n"
                      << "  " << ejecucion.error << "\n"
                      << diagnostico_mareas(barcos_puerto, datos.mareas)
                      << "\n\nNo se escribio visualizacion.svg"
                      << " (si habia uno de antes, quedo intacto)."
                      << std::endl;

            return 2;
        }

        // El constructor termino, pero quedo con mas amarras que las pedidas:
        // no pudo seguir bajando porque los barcos de la amarra que faltaba
        // borrar no entran en las demas. Corto aca y aviso.
        if (!diagnostico.objetivo_alcanzado)
        {
            std::cerr << "\nNO SE PUDO POR FALTA DE MAREAS\n"
                      << "  Pediste " << diagnostico.amarras_objetivo
                      << " amarras y el solver quedo en "
                      << diagnostico.amarras_obtenidas << ".\n"
                      << "  " << diagnostico.motivo << "\n"
                      << diagnostico_mareas(barcos_puerto, datos.mareas)
                      << "\n\nNo se escribio visualizacion.svg"
                      << " (si habia uno de antes, quedo intacto)."
                      << std::endl;

            return 3;
        }

        // No se permite ejecutar relocate/swap si la validacion independiente
        // encontro una inconsistencia.
        if (!ejecucion.error.empty())
        {
            std::cerr << "\nSOLUCION INVALIDA\n  " << ejecucion.error
                      << "\nNo se ejecuto relocate ni swap." << std::endl;
            return 4;
        }

        std::cout << "Constructor: " << ejecucion.constructor << std::endl;

        puerto = busqueda_local(puerto);

        // Muestro el resultado
        visualizacion(puerto);

        // Equivalente al print(barcos) de Python: [(id, tiempo), (id, tiempo), ...]
        std::cout << "[";

        for (std::size_t i = 0; i < datos.barcos.size(); ++i)
        {
            if (i != 0)
            {
                std::cout << ", ";
            }

            std::cout << "(" << datos.barcos[i].first << ", "
                      << datos.barcos[i].second << ")";
        }

        std::cout << "]" << std::endl;
    }
    catch (const std::exception& error)
    {
        // Python cortaria con un traceback y codigo de salida 1
        std::cerr << error.what() << std::endl;
        return 1;
    }

    return 0;
}
