// Generacion y ejecucion de los experimentos.
//
// Traduccion a C++ de instancias/experimentador.py (ver experimentador.hpp
// para las notas de la traduccion).

#include "experimentador.hpp"

#include "../solver/busqueda_local.hpp"
#include "../solver/constructor_reduccion_amarras.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <stdexcept>
#include <system_error>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace fs = std::filesystem;

// ---------------------------------------------------------------------------
// Constantes del modulo
// ---------------------------------------------------------------------------

const int DURACION_MINIMA_POR_DEFECTO = 5;
const int DURACION_MAXIMA_POR_DEFECTO = 24;

const std::vector<std::string> COLUMNAS = {
    "seed",
    "cantidad_barcos",
    "cantidad_amarras",
    "cantidad_mareas",
    "factor",
    "duracion_barco_min",
    "duracion_barco_max",
    "periodo_marea_min",
    "periodo_marea_max",
    "constructor",
    "tmin_constructor",
    "tmax_constructor",
    "id_amarra_min_constructor",
    "id_amarra_max_constructor",
    "tmin_relocate",
    "tmax_relocate",
    "id_amarra_min_relocate",
    "id_amarra_max_relocate",
    "tmin_completo",
    "tmax_completo",
    "id_amarra_min_completo",
    "id_amarra_max_completo",
    "desperdicio_constructor",
    "desperdicio_relocate",
    "desperdicio_completo",
    "tiempo_constructor",
    "tiempo_relocate",
    "tiempo_swap",
    "tiempo_completo",
    "tiempo_resolucion",
    "mejora_relocate",
    "mejora_final",
    "datos_barcos",
    "datos_mareas",
    "puerto_constructor",
    "puerto_relocate",
    "puerto_completo",
    "estado",
    "error",
};

// ---------------------------------------------------------------------------
// Rutas del proyecto
// ---------------------------------------------------------------------------
//
// Python sacaba las rutas de __file__. En C++ no existe el equivalente en
// tiempo de ejecucion, asi que se busca la raiz del proyecto: la primera
// carpeta (empezando por el directorio actual y subiendo) que tenga
// generator.cpp y solver/. Si eso falla, se puede forzar con TESIS_RAIZ.

namespace
{

bool es_raiz(const fs::path& candidata)
{
    std::error_code ec;

    return fs::exists(candidata / "generator.cpp", ec)
        && fs::is_directory(candidata / "solver", ec);
}

// Sube desde una carpeta buscando la raiz. Tambien vale estar parado dentro
// de instancias/ o de solver/.
fs::path subir_hasta_la_raiz(const fs::path& desde)
{
    for (fs::path candidata = fs::absolute(desde);
         !candidata.empty();
         candidata = candidata.parent_path())
    {
        if (es_raiz(candidata))
        {
            return candidata;
        }

        if (candidata == candidata.parent_path())
        {
            break;
        }
    }

    return fs::path();
}

// La carpeta donde esta el ejecutable. Es lo que hace correr.sh con
// cd "$(dirname "$0")": asi el binario anda desde cualquier lado.
fs::path carpeta_del_ejecutable()
{
#if defined(__APPLE__)
    std::uint32_t largo = 0;
    _NSGetExecutablePath(nullptr, &largo);

    std::string ruta(largo, '\0');

    if (_NSGetExecutablePath(&ruta[0], &largo) != 0)
    {
        return fs::path();
    }

    // El largo incluye el '\0' final
    while (!ruta.empty() && ruta.back() == '\0')
    {
        ruta.pop_back();
    }

    std::error_code ec;
    const fs::path resuelta = fs::weakly_canonical(fs::path(ruta), ec);

    return (ec ? fs::path(ruta) : resuelta).parent_path();
#elif defined(__linux__)
    std::error_code ec;
    const fs::path enlace = fs::read_symlink("/proc/self/exe", ec);

    return ec ? fs::path() : enlace.parent_path();
#else
    return fs::path();
#endif
}

fs::path buscar_raiz()
{
    const char* forzada = std::getenv("TESIS_RAIZ");

    if (forzada != nullptr && *forzada != '\0')
    {
        return fs::absolute(fs::path(forzada));
    }

    std::error_code ec;
    const fs::path actual = fs::current_path(ec);

    if (!ec)
    {
        const fs::path desde_el_cwd = subir_hasta_la_raiz(actual);

        if (!desde_el_cwd.empty())
        {
            return desde_el_cwd;
        }
    }

    // El directorio actual no sirve: se prueba con la carpeta del binario
    const fs::path binario = carpeta_del_ejecutable();

    if (!binario.empty())
    {
        const fs::path desde_el_binario = subir_hasta_la_raiz(binario);

        if (!desde_el_binario.empty())
        {
            return desde_el_binario;
        }
    }

    throw std::runtime_error(
        "No se encontro la raiz del proyecto (la carpeta con generator.cpp y "
        "solver/). Corra el programa desde dentro del proyecto o defina la "
        "variable de entorno TESIS_RAIZ.");
}

} // namespace

const fs::path& raiz_proyecto()
{
    static const fs::path raiz = buscar_raiz();
    return raiz;
}

const fs::path& carpeta_instancias()
{
    static const fs::path carpeta = raiz_proyecto() / "instancias";
    return carpeta;
}

const fs::path& carpeta_solver()
{
    static const fs::path carpeta = raiz_proyecto() / "solver";
    return carpeta;
}

const fs::path& carpeta_salida()
{
    static const fs::path carpeta = carpeta_instancias() / "experimento";
    return carpeta;
}

// ---------------------------------------------------------------------------
// Formato de numeros y de campos CSV
// ---------------------------------------------------------------------------
//
// Python escribe los numeros con str(), que para los float usa la
// representacion decimal mas corta que vuelve a leerse igual. Se replica
// probando precisiones crecientes con snprintf.

std::string formato_numero(double valor)
{
    char buffer[64];

    // 1) La menor cantidad de cifras significativas que vuelve a leerse igual
    int precision = 17;

    for (int intento = 1; intento <= 17; ++intento)
    {
        std::snprintf(buffer, sizeof(buffer), "%.*g", intento, valor);

        if (std::strtod(buffer, nullptr) == valor)
        {
            precision = intento;
            break;
        }
    }

    // 2) Python solo usa notacion exponencial si el exponente es menor que -4
    //    o llega a 16; en el medio escribe el numero en decimal, aunque %g
    //    prefiera el exponente (con %.1g, 30.0 saldria "3e+01" y no "30.0").
    if (valor != 0.0 && std::isfinite(valor))
    {
        const int exponente =
            static_cast<int>(std::floor(std::log10(std::fabs(valor))));

        if (exponente > -5 && exponente < 16)
        {
            const int decimales = std::max(0, precision - 1 - exponente);

            std::snprintf(buffer, sizeof(buffer), "%.*f", decimales, valor);
        }
    }

    std::string texto(buffer);

    // Los ceros que sobran al final de la parte decimal
    if (texto.find('.') != std::string::npos
        && texto.find('e') == std::string::npos
        && texto.find('E') == std::string::npos)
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

    // Python escribe 5.0, no 5
    if (texto.find('.') == std::string::npos
        && texto.find('e') == std::string::npos
        && texto.find('E') == std::string::npos
        && texto.find("inf") == std::string::npos
        && texto.find("nan") == std::string::npos)
    {
        texto += ".0";
    }

    return texto;
}

std::string escapar_csv(const std::string& campo, char delimitador)
{
    const bool hay_que_citar =
        campo.find(delimitador) != std::string::npos
        || campo.find('"') != std::string::npos
        || campo.find('\n') != std::string::npos
        || campo.find('\r') != std::string::npos;

    if (!hay_que_citar)
    {
        return campo;
    }

    std::string citado = "\"";

    for (char caracter : campo)
    {
        if (caracter == '"')
        {
            citado += "\"\"";
        }
        else
        {
            citado += caracter;
        }
    }

    citado += '"';

    return citado;
}

// ---------------------------------------------------------------------------
// medir
// ---------------------------------------------------------------------------

Metricas medir(const PuertoPtr& puerto)
{
    if (puerto == nullptr || puerto->amarras.empty())
    {
        throw std::runtime_error("El puerto no tiene amarras para medir.");
    }

    // min()/max() de Python devuelven el primero de los empatados
    AmarraPtr menor = puerto->amarras.front();
    AmarraPtr mayor = puerto->amarras.front();

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        if (amarra->tiempo_total < menor->tiempo_total)
        {
            menor = amarra;
        }

        if (amarra->tiempo_total > mayor->tiempo_total)
        {
            mayor = amarra;
        }
    }

    double desperdicio = 0.0;

    for (const AmarraPtr& amarra : puerto->amarras)
    {
        desperdicio += amarra->tiempo_desperdiciado;
    }

    Metricas metricas;
    metricas.tmin = menor->tiempo_total;
    metricas.tmax = mayor->tiempo_total;
    metricas.id_min = menor->ID;
    metricas.id_max = mayor->ID;
    metricas.desperdicio = desperdicio;

    return metricas;
}

// ---------------------------------------------------------------------------
// serializar_puerto
// ---------------------------------------------------------------------------
//
// Se arma el JSON a mano con el mismo formato compacto que
// json.dumps(..., separators=(",", ":")).

namespace
{

std::string json_lista_info_barco(const std::vector<InfoBarco>& filas)
{
    std::string json = "[";

    for (std::size_t i = 0; i < filas.size(); ++i)
    {
        if (i != 0)
        {
            json += ",";
        }

        json += "[";
        json += std::to_string(filas[i].id);
        json += ",";
        json += formato_numero(filas[i].tiempo_en_amarra);
        json += ",";
        json += formato_numero(filas[i].desperdicio);
        json += ",";
        json += formato_numero(filas[i].hora_entrada);
        json += "]";
    }

    json += "]";

    return json;
}

} // namespace

std::string serializar_puerto(const PuertoPtr& puerto)
{
    if (puerto == nullptr)
    {
        throw std::runtime_error("No hay puerto para serializar.");
    }

    std::string json = "{";

    json += "\"cantidad_barcos_colocados\":";
    json += std::to_string(puerto->cantidad_barcos_colocados);
    json += ",\"cantidad_barcos_no_colocados\":";
    json += std::to_string(puerto->cantidad_barcos_no_colocados);
    json += ",\"amarras\":[";

    for (std::size_t i = 0; i < puerto->amarras.size(); ++i)
    {
        const AmarraPtr& amarra = puerto->amarras[i];

        if (i != 0)
        {
            json += ",";
        }

        json += "{\"id\":";
        json += std::to_string(amarra->ID);
        json += ",\"barcos\":[";

        for (std::size_t j = 0; j < amarra->barcos.size(); ++j)
        {
            if (j != 0)
            {
                json += ",";
            }

            json += std::to_string(amarra->barcos[j]->ID);
        }

        json += "],\"tiempo_total\":";
        json += formato_numero(amarra->tiempo_total);
        json += ",\"tiempo_desperdiciado\":";
        json += formato_numero(amarra->tiempo_desperdiciado);
        json += ",\"tiempo_barco\":";
        json += json_lista_info_barco(amarra->tiempo_barco);
        json += "}";
    }

    json += "]}";

    return json;
}

// ---------------------------------------------------------------------------
// mejora
// ---------------------------------------------------------------------------

double mejora(double inicial, double final_)
{
    return inicial == 0.0 ? 0.0 : (inicial - final_) / inicial * 100.0;
}

// ---------------------------------------------------------------------------
// ejecutar_instancia
// ---------------------------------------------------------------------------

namespace
{

using Reloj = std::chrono::steady_clock;

double segundos_desde(const Reloj::time_point& inicio)
{
    const std::chrono::duration<double> transcurrido = Reloj::now() - inicio;
    return transcurrido.count();
}

// El Puerto trabaja con tiempos de servicio en double
std::vector<std::pair<int, double>> a_barcos_puerto(
    const std::vector<DatoBarco>& barcos)
{
    std::vector<std::pair<int, double>> convertidos;
    convertidos.reserve(barcos.size());

    for (const DatoBarco& barco : barcos)
    {
        convertidos.push_back(
            std::make_pair(barco.first, static_cast<double>(barco.second)));
    }

    return convertidos;
}

std::string json_datos_barcos(const std::vector<DatoBarco>& barcos)
{
    std::string json = "[";

    for (std::size_t i = 0; i < barcos.size(); ++i)
    {
        if (i != 0)
        {
            json += ",";
        }

        json += "[";
        json += std::to_string(barcos[i].first);
        json += ",";
        json += std::to_string(barcos[i].second);
        json += "]";
    }

    json += "]";

    return json;
}

std::string json_datos_mareas(const std::vector<DatoMarea>& mareas)
{
    std::string json = "[";

    for (std::size_t i = 0; i < mareas.size(); ++i)
    {
        if (i != 0)
        {
            json += ",";
        }

        json += "[";
        json += std::to_string(std::get<0>(mareas[i]));
        json += ",";
        json += formato_numero(std::get<1>(mareas[i]));
        json += ",";
        json += formato_numero(std::get<2>(mareas[i]));
        json += "]";
    }

    json += "]";

    return json;
}

} // namespace

Resultado ejecutar_instancia(const std::vector<DatoBarco>& barcos,
                             const std::vector<DatoMarea>& mareas,
                             int cantidad_amarras,
                             const ConfiguracionConstructor& configuracion,
                             const RegistroConstructores& registro)
{
    const std::vector<std::pair<int, double>> barcos_puerto =
        a_barcos_puerto(barcos);

    Reloj::time_point inicio = Reloj::now();

    const ResultadoEjecucionConstructor ejecucion = ejecutar_constructor(
        registro, barcos_puerto, mareas, cantidad_amarras, configuracion,
        "experimento");
    PuertoPtr puerto_constructor = ejecucion.solucion;

    const double tiempo_constructor = segundos_desde(inicio);

    if (!ejecucion.exitosa())
    {
        throw std::runtime_error(ejecucion.error);
    }

    PuertoPtr puerto_relocate = clonar_puerto(puerto_constructor);

    inicio = Reloj::now();
    busqueda_local(puerto_relocate, false);
    const double tiempo_relocate = segundos_desde(inicio);

    PuertoPtr puerto_completo = clonar_puerto(puerto_relocate);
    inicio = Reloj::now();
    busqueda_local(puerto_completo, true);
    const double tiempo_swap = segundos_desde(inicio);
    const double tiempo_completo = tiempo_relocate + tiempo_swap;

    Resultado resultado;

    resultado.nombre_constructor = ejecucion.constructor;

    resultado.constructor = medir(puerto_constructor);
    resultado.relocate = medir(puerto_relocate);
    resultado.completo = medir(puerto_completo);

    resultado.cantidad_barcos = static_cast<int>(barcos.size());
    resultado.cantidad_amarras = cantidad_amarras;

    resultado.tiempo_constructor = tiempo_constructor;
    resultado.tiempo_relocate = tiempo_relocate;
    resultado.tiempo_swap = tiempo_swap;
    resultado.tiempo_completo = tiempo_completo;
    resultado.tiempo_resolucion = tiempo_constructor + tiempo_completo;

    resultado.mejora_relocate =
        mejora(resultado.constructor.tmax, resultado.relocate.tmax);
    resultado.mejora_final =
        mejora(resultado.constructor.tmax, resultado.completo.tmax);

    resultado.datos_barcos = json_datos_barcos(barcos);
    resultado.datos_mareas = json_datos_mareas(mareas);

    resultado.puerto_constructor_json = serializar_puerto(puerto_constructor);
    resultado.puerto_relocate_json = serializar_puerto(puerto_relocate);
    resultado.puerto_completo_json = serializar_puerto(puerto_completo);

    return resultado;
}

// ---------------------------------------------------------------------------
// obtener_generador
// ---------------------------------------------------------------------------

namespace
{

// Cita un argumento para pasarlo por el shell (equivalente a shlex.quote)
std::string citar_shell(const std::string& texto)
{
    std::string citado = "'";

    for (char caracter : texto)
    {
        if (caracter == '\'')
        {
            citado += "'\\''";
        }
        else
        {
            citado += caracter;
        }
    }

    citado += "'";

    return citado;
}

// Equivalente a subprocess.run(..., check=True)
void correr(const std::string& comando)
{
    const int codigo = std::system(comando.c_str());

    if (codigo != 0)
    {
        throw std::runtime_error(
            "El comando termino con codigo " + std::to_string(codigo)
            + ": " + comando);
    }
}

} // namespace

fs::path obtener_generador()
{
    const fs::path fuente = raiz_proyecto() / "generator.cpp";
    const fs::path ejecutable = raiz_proyecto() / "generator";

    std::error_code ec;

    if (!fs::exists(fuente, ec))
    {
        throw std::runtime_error(
            "No se encontro el generador en " + fuente.string());
    }

    const bool hay_que_compilar =
        !fs::exists(ejecutable, ec)
        || fs::last_write_time(fuente, ec) > fs::last_write_time(ejecutable, ec);

    if (hay_que_compilar)
    {
        correr("g++ " + citar_shell(fuente.string()) + " -O2 -o "
               + citar_shell(ejecutable.string()));
    }

    return ejecutable;
}

// ---------------------------------------------------------------------------
// generar_instancia
// ---------------------------------------------------------------------------

namespace
{

// Equivalente a TemporaryDirectory(): crea la carpeta y la borra al salir,
// incluso si se propaga una excepcion.
class CarpetaTemporal
{
public:
    CarpetaTemporal()
    {
        std::random_device entropia;
        std::mt19937_64 generador(entropia());

        std::error_code ec;

        for (int intento = 0; intento < 100; ++intento)
        {
            const fs::path candidata =
                fs::temp_directory_path(ec)
                / ("experimentador_" + std::to_string(generador()));

            if (fs::create_directory(candidata, ec))
            {
                ruta_ = candidata;
                return;
            }
        }

        throw std::runtime_error("No se pudo crear la carpeta temporal.");
    }

    ~CarpetaTemporal()
    {
        std::error_code ec;
        fs::remove_all(ruta_, ec);
    }

    CarpetaTemporal(const CarpetaTemporal&) = delete;
    CarpetaTemporal& operator=(const CarpetaTemporal&) = delete;

    const fs::path& ruta() const { return ruta_; }

private:
    fs::path ruta_;
};

} // namespace

Instancia generar_instancia(const fs::path& ejecutable,
                            int amarras,
                            int barcos,
                            int mareas,
                            double factor,
                            int seed,
                            int duracion_minima,
                            int duracion_maxima,
                            const PeriodoOpcional& periodo)
{
    Instancia instancia;

    CarpetaTemporal temporal;
    const fs::path& carpeta = temporal.ruta();

    // cwd = carpeta, stdout a /dev/null, check=True
    std::string comando = "cd " + citar_shell(carpeta.string()) + " && "
                        + citar_shell(fs::absolute(ejecutable).string());

    std::vector<std::string> argumentos = {
        std::to_string(amarras),
        std::to_string(barcos),
        std::to_string(mareas),
        formato_numero(factor),
        std::to_string(seed),
        std::to_string(duracion_minima),
        std::to_string(duracion_maxima),
    };

    // Sin periodo no se le pasa nada mas al generador, asi que la instancia
    // sale igual que antes de que existiera esta opcion.
    if (periodo.has_value())
    {
        argumentos.push_back(formato_numero(periodo->minimo));
        argumentos.push_back(formato_numero(periodo->maximo));
    }

    for (const std::string& argumento : argumentos)
    {
        comando += " " + citar_shell(argumento);
    }

    comando += " > /dev/null";

    correr(comando);

    // ships.dat: primera linea = cantidad de amarras, resto = ID + tiempo
    {
        std::ifstream archivo(carpeta / "ships.dat");

        if (!archivo.is_open())
        {
            throw std::runtime_error(
                "El generador no escribio ships.dat en " + carpeta.string());
        }

        std::string linea;

        if (!std::getline(archivo, linea))
        {
            throw std::runtime_error("ships.dat quedo vacio.");
        }

        instancia.cantidad_amarras = std::stoi(linea);

        while (std::getline(archivo, linea))
        {
            std::istringstream campos(linea);

            int id_barco = 0;
            double tiempo = 0.0;

            if (!(campos >> id_barco >> tiempo))
            {
                continue;
            }

            instancia.barcos.push_back(
                std::make_pair(id_barco, static_cast<int>(tiempo)));
        }
    }

    // tides.dat: ID + inicio + fin
    {
        std::ifstream archivo(carpeta / "tides.dat");

        if (!archivo.is_open())
        {
            throw std::runtime_error(
                "El generador no escribio tides.dat en " + carpeta.string());
        }

        std::string linea;

        while (std::getline(archivo, linea))
        {
            std::istringstream campos(linea);

            int id_marea = 0;
            double inicio = 0.0;
            double fin = 0.0;

            if (!(campos >> id_marea >> inicio >> fin))
            {
                continue;
            }

            instancia.mareas.push_back(
                std::make_tuple(id_marea, inicio, fin));
        }
    }

    return instancia;
}

// ---------------------------------------------------------------------------
// ruta_nueva / guardar
// ---------------------------------------------------------------------------

fs::path ruta_nueva(int amarras, int barcos, int pruebas)
{
    std::error_code ec;
    fs::create_directories(carpeta_salida(), ec);

    const std::string base = "resultado_" + std::to_string(amarras) + "_"
                           + std::to_string(barcos) + "_"
                           + std::to_string(pruebas);

    fs::path ruta = carpeta_salida() / (base + ".dat");

    int numero = 2;

    while (fs::exists(ruta, ec))
    {
        ruta = carpeta_salida() / (base + "_" + std::to_string(numero) + ".dat");
        ++numero;
    }

    return ruta;
}

void guardar(const fs::path& ruta, const Fila& fila)
{
    std::error_code ec;
    const bool nuevo = !fs::exists(ruta, ec);

    std::ofstream archivo(ruta, std::ios::app);

    if (!archivo.is_open())
    {
        throw std::runtime_error(
            "No se pudo abrir para escribir " + ruta.string());
    }

    if (nuevo)
    {
        for (std::size_t i = 0; i < COLUMNAS.size(); ++i)
        {
            if (i != 0)
            {
                archivo << '\t';
            }

            archivo << escapar_csv(COLUMNAS[i]);
        }

        archivo << "\r\n";
    }

    // DictWriter escribe en el orden de fieldnames y pone "" en lo que falta
    std::map<std::string, std::string> valores;

    for (const std::pair<std::string, std::string>& campo : fila)
    {
        valores[campo.first] = campo.second;
    }

    for (std::size_t i = 0; i < COLUMNAS.size(); ++i)
    {
        if (i != 0)
        {
            archivo << '\t';
        }

        const std::map<std::string, std::string>::const_iterator encontrado =
            valores.find(COLUMNAS[i]);

        if (encontrado != valores.end())
        {
            archivo << escapar_csv(encontrado->second);
        }
    }

    archivo << "\r\n";
}

// ---------------------------------------------------------------------------
// ejecutar_experimentos
// ---------------------------------------------------------------------------

namespace
{

// Pasa el Resultado a los campos del CSV (el **resultado de Python)
void volcar_resultado(const Resultado& resultado, Fila& fila)
{
    fila.push_back({"constructor", resultado.nombre_constructor});
    fila.push_back({"cantidad_barcos",
                    std::to_string(resultado.cantidad_barcos)});
    fila.push_back({"cantidad_amarras",
                    std::to_string(resultado.cantidad_amarras)});

    fila.push_back({"tiempo_constructor",
                    formato_numero(resultado.tiempo_constructor)});
    fila.push_back({"tiempo_relocate",
                    formato_numero(resultado.tiempo_relocate)});
    fila.push_back({"tiempo_swap",
                    formato_numero(resultado.tiempo_swap)});
    fila.push_back({"tiempo_completo",
                    formato_numero(resultado.tiempo_completo)});
    fila.push_back({"tiempo_resolucion",
                    formato_numero(resultado.tiempo_resolucion)});

    fila.push_back({"mejora_relocate",
                    formato_numero(resultado.mejora_relocate)});
    fila.push_back({"mejora_final", formato_numero(resultado.mejora_final)});

    fila.push_back({"datos_barcos", resultado.datos_barcos});
    fila.push_back({"datos_mareas", resultado.datos_mareas});

    fila.push_back({"puerto_constructor", resultado.puerto_constructor_json});
    fila.push_back({"puerto_relocate", resultado.puerto_relocate_json});
    fila.push_back({"puerto_completo", resultado.puerto_completo_json});

    const std::vector<std::pair<std::string, const Metricas*>> metricas = {
        {"constructor", &resultado.constructor},
        {"relocate", &resultado.relocate},
        {"completo", &resultado.completo},
    };

    for (const std::pair<std::string, const Metricas*>& par : metricas)
    {
        const std::string& nombre = par.first;
        const Metricas& valores = *par.second;

        fila.push_back({"tmin_" + nombre, formato_numero(valores.tmin)});
        fila.push_back({"tmax_" + nombre, formato_numero(valores.tmax)});
        fila.push_back({"id_amarra_min_" + nombre,
                        std::to_string(valores.id_min)});
        fila.push_back({"id_amarra_max_" + nombre,
                        std::to_string(valores.id_max)});
        fila.push_back({"desperdicio_" + nombre,
                        formato_numero(valores.desperdicio)});
    }
}

// Las dos columnas del periodo. Sin periodo quedan vacias, igual que
// cualquier otra columna que no aplica.
void volcar_periodo(const PeriodoOpcional& periodo, Fila& fila)
{
    if (!periodo.has_value())
    {
        return;
    }

    fila.push_back({"periodo_marea_min", formato_numero(periodo->minimo)});
    fila.push_back({"periodo_marea_max", formato_numero(periodo->maximo)});
}

std::string sin_saltos(const std::string& texto)
{
    std::string limpio = texto;

    std::replace(limpio.begin(), limpio.end(), '\n', ' ');

    return limpio;
}

} // namespace

fs::path ejecutar_experimentos(int amarras,
                               int barcos,
                               int mareas,
                               double factor,
                               int pruebas,
                               int duracion_minima,
                               int duracion_maxima,
                               const PeriodoOpcional& periodo,
                               const ConfiguracionConstructor& configuracion)
{
    validar_rango_duraciones(duracion_minima, duracion_maxima);
    validar_rango_periodos(periodo);

    const fs::path ruta = ruta_nueva(amarras, barcos, pruebas);
    const fs::path generador = obtener_generador();
    const RegistroConstructores registro =
        crear_registro_constructores_estandar();

    std::cout << "Resultados: " << ruta.string() << std::endl;

    for (int seed = 1; seed <= pruebas; ++seed)
    {
        std::cout << "Instancia " << seed << "/" << pruebas << " ... "
                  << std::flush;

        try
        {
            const Instancia instancia = generar_instancia(
                generador,
                amarras,
                barcos,
                mareas,
                factor,
                seed,
                duracion_minima,
                duracion_maxima,
                periodo);

            const Resultado resultado = ejecutar_instancia(
                instancia.barcos,
                instancia.mareas,
                instancia.cantidad_amarras,
                configuracion,
                registro);

            Fila fila;
            fila.push_back({"seed", std::to_string(seed)});
            fila.push_back({"cantidad_mareas", std::to_string(mareas)});
            fila.push_back({"factor", formato_numero(factor)});
            fila.push_back({"duracion_barco_min",
                            std::to_string(duracion_minima)});
            fila.push_back({"duracion_barco_max",
                            std::to_string(duracion_maxima)});
            volcar_periodo(periodo, fila);
            fila.push_back({"estado", "OK"});
            fila.push_back({"error", ""});

            volcar_resultado(resultado, fila);

            guardar(ruta, fila);

            std::cout << "OK | Tmax "
                      << formato_numero(resultado.constructor.tmax)
                      << " -> " << formato_numero(resultado.completo.tmax)
                      << std::endl;
        }
        catch (const std::exception& error)
        {
            Fila fila;
            fila.push_back({"seed", std::to_string(seed)});
            fila.push_back({"cantidad_barcos", std::to_string(barcos)});
            fila.push_back({"cantidad_amarras", std::to_string(amarras)});
            fila.push_back({"cantidad_mareas", std::to_string(mareas)});
            fila.push_back({"factor", formato_numero(factor)});
            fila.push_back({"duracion_barco_min",
                            std::to_string(duracion_minima)});
            fila.push_back({"duracion_barco_max",
                            std::to_string(duracion_maxima)});
            volcar_periodo(periodo, fila);
            fila.push_back({"estado", "ERROR"});
            fila.push_back({"error", sin_saltos(error.what())});

            guardar(ruta, fila);

            std::cout << "ERROR: " << error.what() << std::endl;
        }
    }

    return ruta;
}

// ---------------------------------------------------------------------------
// pedir / validar_rango_duraciones
// ---------------------------------------------------------------------------

namespace
{

std::string recortar(const std::string& texto)
{
    const std::string espacios = " \t\n\r\f\v";

    const std::size_t desde = texto.find_first_not_of(espacios);

    if (desde == std::string::npos)
    {
        return "";
    }

    const std::size_t hasta = texto.find_last_not_of(espacios);

    return texto.substr(desde, hasta - desde + 1);
}

} // namespace

int pedir_entero(std::optional<int> valor,
                 const std::string& mensaje,
                 std::optional<int> predeterminado)
{
    while (!valor.has_value())
    {
        std::cout << mensaje << std::flush;

        std::string linea;

        if (!std::getline(std::cin, linea))
        {
            // EOF: Python levantaria EOFError
            throw std::runtime_error("No se pudo leer la entrada.");
        }

        const std::string texto = recortar(linea);

        if (texto.empty() && predeterminado.has_value())
        {
            return predeterminado.value();
        }

        try
        {
            std::size_t leidos = 0;
            const int convertido = std::stoi(texto, &leidos);

            if (leidos != texto.size())
            {
                throw std::invalid_argument("sobran caracteres");
            }

            valor = convertido;
        }
        catch (const std::exception&)
        {
            std::cout << "Valor invalido. Intente nuevamente." << std::endl;
        }
    }

    return valor.value();
}

double pedir_real(std::optional<double> valor,
                  const std::string& mensaje,
                  std::optional<double> predeterminado)
{
    while (!valor.has_value())
    {
        std::cout << mensaje << std::flush;

        std::string linea;

        if (!std::getline(std::cin, linea))
        {
            throw std::runtime_error("No se pudo leer la entrada.");
        }

        const std::string texto = recortar(linea);

        if (texto.empty() && predeterminado.has_value())
        {
            return predeterminado.value();
        }

        try
        {
            std::size_t leidos = 0;
            const double convertido = std::stod(texto, &leidos);

            if (leidos != texto.size())
            {
                throw std::invalid_argument("sobran caracteres");
            }

            valor = convertido;
        }
        catch (const std::exception&)
        {
            std::cout << "Valor invalido. Intente nuevamente." << std::endl;
        }
    }

    return valor.value();
}

void validar_rango_periodos(const PeriodoOpcional& periodo)
{
    if (!periodo.has_value())
    {
        return;
    }

    if (periodo->minimo <= 0.0)
    {
        throw std::invalid_argument(
            "El periodo minimo entre mareas debe ser positivo.");
    }

    if (periodo->maximo < periodo->minimo)
    {
        throw std::invalid_argument(
            "El periodo maximo entre mareas no puede ser menor que el "
            "minimo.");
    }
}

void validar_rango_duraciones(int duracion_minima, int duracion_maxima)
{
    if (duracion_minima <= 0)
    {
        throw std::invalid_argument("La duracion minima debe ser positiva.");
    }

    if (duracion_maxima < duracion_minima)
    {
        throw std::invalid_argument(
            "La duracion maxima no puede ser menor que la minima.");
    }
}
