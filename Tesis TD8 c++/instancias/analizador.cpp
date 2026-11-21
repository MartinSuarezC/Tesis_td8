// Analisis de optimalidad de cada seed experimental.
//
// Traduccion a C++ de instancias/analizador.py (ver analizador.hpp para las
// notas de la traduccion).

#include "analizador.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

namespace analizador
{

// ---------------------------------------------------------------------------
// Constantes del modulo
// ---------------------------------------------------------------------------

const double TOLERANCIA = 1e-9;

const std::vector<std::string> METADATOS = {
    "cantidad_barcos",
    "cantidad_amarras",
    "factor",
    "duracion_barco_min",
    "duracion_barco_max",
    "periodo_marea_min",
    "periodo_marea_max",
    "constructor",
    "tiempo_constructor",
    "tiempo_relocate",
    "tiempo_swap",
    "tiempo_resolucion",
};

// El analisis siempre calcula las tres cotas y conserva la mejor.
const std::string COTA_SELECCIONADA = "MAXIMO";

const std::vector<std::string> COLUMNAS = {
    "seed",
    "resultado",
    // *METADATOS
    "cantidad_barcos",
    "cantidad_amarras",
    "factor",
    "duracion_barco_min",
    "duracion_barco_max",
    "periodo_marea_min",
    "periodo_marea_max",
    "constructor",
    "tiempo_constructor",
    "tiempo_relocate",
    "tiempo_swap",
    "tiempo_resolucion",
    "cota",
    "cota_ganadora",
    "valor_promedio_ajustado",
    "valor_packing_ajustado",
    "valor_mareas_ajustado",
    "valor_cota_base",
    "valor_cota_ajustado",
    "id_marea_objetivo",
    "intervalo_marea_objetivo",
    "id_marea_tmax_solucion",
    "intervalo_marea_tmax_solucion",
    "tmax_solucion",
    "brecha_horas",
    "brecha_mareas",
    "observacion",
};

const fs::path& carpeta_salida()
{
    static const fs::path carpeta = carpeta_instancias() / "analisis";
    return carpeta;
}

// ---------------------------------------------------------------------------
// calcular_cota_seleccionada
// ---------------------------------------------------------------------------
//
// Las tres cotas se calculan siempre. MAXIMO conserva la mejor; la seleccion
// definitiva se hace despues de ajustar cada una a las mareas.

namespace
{

using Cota = std::optional<double> (*)(const EntradaCota&);

struct DefinicionCota
{
    std::string nombre;
    Cota calcular;
    int prioridad_empate;
};

// cota_mareas::calcular_cota tiene un segundo parametro opcional para el
// detalle, asi que no se puede apuntar directo con un puntero a funcion
std::optional<double> cota_por_mareas(const EntradaCota& entrada)
{
    return cota_mareas::calcular_cota(entrada);
}

const std::vector<DefinicionCota>& definiciones_cotas()
{
    // MAREAS tiene la mayor prioridad, como criterio explicito de desempate.
    // Entre las otras dos se prefiere PACKING, que domina a PROMEDIO antes del
    // ajuste salvo ruido numerico.
    static const std::vector<DefinicionCota> definiciones = {
        {"PROMEDIO", &cota_promedio::calcular_cota, 0},
        {"PACKING", &cota_paking::calcular_cota, 1},
        {"MAREAS", &cota_por_mareas, 2},
    };

    return definiciones;
}

// Las cotas son todas validas a la vez, asi que la mas grande tambien lo es.
// Una que no se pueda calcular (por ejemplo PACKING sin SCIP, o MAREAS sin las
// mareas en la entrada) se saltea en vez de tumbar a las demas.
std::optional<double> cota_maxima(const EntradaCota& entrada)
{
    // Este chequeo lo hacen todas por separado; aca se hace una vez para que
    // el error salga aunque despues se ignoren las excepciones
    if (entrada.cantidad_amarras <= 0)
    {
        throw std::invalid_argument(
            "La cantidad de amarras debe ser positiva.");
    }

    std::optional<double> mejor;

    for (const DefinicionCota& definicion : definiciones_cotas())
    {
        try
        {
            const std::optional<double> valor = definicion.calcular(entrada);

            if (valor.has_value()
                && (!mejor.has_value() || valor.value() >= mejor.value()))
            {
                // MAREAS esta ultima en prioridad efectiva cuando hay empate
                // exacto; la seleccion tolerante se hace mas abajo.
                mejor = valor;
            }
        }
        catch (const std::exception&)
        {
            // Esa cota no se puede calcular en este binario o con esta
            // entrada; las otras siguen valiendo
        }
    }

    return mejor;
}

} // namespace

std::optional<double> calcular_cota_seleccionada(const EntradaCota& entrada)
{
    return cota_maxima(entrada);
}

// ---------------------------------------------------------------------------
// ajustar_cota_a_mareas / marea_del_tmax
// ---------------------------------------------------------------------------

namespace
{

// sorted(mareas, key=lambda marea: marea[1]): orden estable por inicio
std::vector<DatoMarea> ordenadas_por_inicio(
    const std::vector<DatoMarea>& mareas)
{
    std::vector<DatoMarea> copia = mareas;

    std::stable_sort(
        copia.begin(),
        copia.end(),
        [](const DatoMarea& a, const DatoMarea& b)
        {
            return std::get<1>(a) < std::get<1>(b);
        });

    return copia;
}

} // namespace

std::optional<Marea> ajustar_cota_a_mareas(
    double valor_cota,
    const std::vector<DatoMarea>& mareas)
{
    const std::vector<DatoMarea> ordenadas = ordenadas_por_inicio(mareas);

    // La proyeccion tambien se hace en la grilla entera y en direccion
    // conservadora. Esto evita que una cota como 4.000000000000001 salte a la
    // marea siguiente cuando matematicamente coincide con un extremo en 4.
    const cota_mareas::Tiempo valor_entero =
        cota_mareas::horas_a_tiempo_inferior(valor_cota);

    for (std::size_t posicion = 0; posicion < ordenadas.size(); ++posicion)
    {
        const int id_marea = std::get<0>(ordenadas[posicion]);
        const double inicio = std::get<1>(ordenadas[posicion]);
        const double fin = std::get<2>(ordenadas[posicion]);
        const cota_mareas::Tiempo inicio_entero =
            cota_mareas::horas_a_tiempo_inferior(inicio);
        const cota_mareas::Tiempo fin_entero =
            cota_mareas::horas_a_tiempo_superior(fin);

        if (valor_entero <= fin_entero)
        {
            Marea marea;
            marea.posicion = posicion;
            marea.id = id_marea;
            marea.inicio = inicio;
            marea.fin = fin;

            if (valor_entero <= inicio_entero)
            {
                // La cota cuantizada puede quedar unas microhoras antes del
                // comienzo real. Para comparar contra una solucion que
                // termina exactamente en la marea, usamos el extremo real.
                marea.tiempo = inicio;
            }
            else if (valor_cota <= fin)
            {
                marea.tiempo = std::max(valor_cota, inicio);
            }
            else
            {
                // El caso ambiguo por cuantizacion sigue siendo conservador:
                // devolvemos el valor entero inferior, nunca el fin real.
                marea.tiempo = cota_mareas::tiempo_a_horas(valor_entero);
            }

            return marea;
        }
    }

    return std::nullopt;
}

std::optional<Marea> marea_del_tmax(double tmax,
                                    const std::vector<DatoMarea>& mareas)
{
    const std::vector<DatoMarea> ordenadas = ordenadas_por_inicio(mareas);

    for (std::size_t posicion = 0; posicion < ordenadas.size(); ++posicion)
    {
        const int id_marea = std::get<0>(ordenadas[posicion]);
        const double inicio = std::get<1>(ordenadas[posicion]);
        const double fin = std::get<2>(ordenadas[posicion]);

        if (inicio - TOLERANCIA <= tmax && tmax <= fin + TOLERANCIA)
        {
            Marea marea;
            marea.posicion = posicion;
            marea.id = id_marea;
            marea.inicio = inicio;
            marea.fin = fin;

            return marea;
        }
    }

    return std::nullopt;
}

std::string intervalo(const std::optional<Marea>& marea)
{
    if (!marea.has_value())
    {
        return "";
    }

    return "[" + formato_numero(marea->inicio) + ", "
         + formato_numero(marea->fin) + "]";
}

// ---------------------------------------------------------------------------
// Lectura del .dat de resultados (el csv.DictReader de Python)
// ---------------------------------------------------------------------------

namespace
{

// Parte una linea CSV respetando los campos entre comillas. Devuelve false si
// el campo quedo abierto (hay un salto de linea dentro de las comillas).
bool partir_linea(const std::string& linea,
                  char delimitador,
                  std::vector<std::string>& campos,
                  bool& dentro_de_comillas,
                  std::string& parcial)
{
    std::string actual = parcial;
    parcial.clear();

    for (std::size_t i = 0; i < linea.size(); ++i)
    {
        const char caracter = linea[i];

        if (dentro_de_comillas)
        {
            if (caracter == '"')
            {
                // Comilla duplicada = comilla literal
                if (i + 1 < linea.size() && linea[i + 1] == '"')
                {
                    actual += '"';
                    ++i;
                }
                else
                {
                    dentro_de_comillas = false;
                }
            }
            else
            {
                actual += caracter;
            }
        }
        else if (caracter == '"' && actual.empty())
        {
            dentro_de_comillas = true;
        }
        else if (caracter == delimitador)
        {
            campos.push_back(actual);
            actual.clear();
        }
        else
        {
            actual += caracter;
        }
    }

    if (dentro_de_comillas)
    {
        // El campo sigue en la linea siguiente
        parcial = actual + "\n";
        return false;
    }

    campos.push_back(actual);

    return true;
}

// Saca el \r final que deja el terminador \r\n del csv de Python
std::string sin_retorno(const std::string& linea)
{
    if (!linea.empty() && linea.back() == '\r')
    {
        return linea.substr(0, linea.size() - 1);
    }

    return linea;
}

std::vector<std::string> leer_registro(std::istream& archivo,
                                       char delimitador,
                                       bool& hubo_registro)
{
    std::vector<std::string> campos;
    bool dentro_de_comillas = false;
    std::string parcial;
    std::string linea;

    hubo_registro = false;

    while (std::getline(archivo, linea))
    {
        hubo_registro = true;

        if (partir_linea(sin_retorno(linea),
                         delimitador,
                         campos,
                         dentro_de_comillas,
                         parcial))
        {
            return campos;
        }
    }

    return campos;
}

} // namespace

std::vector<FilaLeida> leer_dat(const fs::path& ruta)
{
    std::ifstream archivo(ruta, std::ios::binary);

    if (!archivo.is_open())
    {
        throw std::runtime_error("No se pudo abrir " + ruta.string());
    }

    bool hubo_registro = false;

    const std::vector<std::string> encabezados =
        leer_registro(archivo, '\t', hubo_registro);

    std::vector<FilaLeida> filas;

    if (!hubo_registro)
    {
        // Archivo vacio: csv.DictReader tampoco devuelve nada
        return filas;
    }

    while (true)
    {
        const std::vector<std::string> campos =
            leer_registro(archivo, '\t', hubo_registro);

        if (!hubo_registro)
        {
            break;
        }

        // DictReader saltea las lineas totalmente vacias
        if (campos.size() == 1 && campos[0].empty())
        {
            continue;
        }

        FilaLeida fila;

        for (std::size_t i = 0; i < encabezados.size(); ++i)
        {
            fila[encabezados[i]] = i < campos.size() ? campos[i] : "";
        }

        filas.push_back(fila);
    }

    return filas;
}

// ---------------------------------------------------------------------------
// Parseo del JSON (el json.loads de Python)
// ---------------------------------------------------------------------------
//
// Solo hace falta leer listas de listas de numeros ("[[1,5],[2,7]]"), que es
// lo que escribe el experimentador en datos_barcos y datos_mareas.

namespace
{

void saltear_espacios(const std::string& texto, std::size_t& i)
{
    while (i < texto.size()
           && (texto[i] == ' ' || texto[i] == '\t' || texto[i] == '\n'
               || texto[i] == '\r'))
    {
        ++i;
    }
}

double leer_numero(const std::string& texto, std::size_t& i)
{
    const char* desde = texto.c_str() + i;
    char* hasta = nullptr;

    const double valor = std::strtod(desde, &hasta);

    if (hasta == desde)
    {
        throw std::runtime_error("se esperaba un numero");
    }

    i += static_cast<std::size_t>(hasta - desde);

    return valor;
}

void esperar(const std::string& texto, std::size_t& i, char caracter)
{
    saltear_espacios(texto, i);

    if (i >= texto.size() || texto[i] != caracter)
    {
        throw std::runtime_error(std::string("se esperaba '") + caracter + "'");
    }

    ++i;
}

} // namespace

std::vector<std::vector<double>> parsear_lista_de_listas(
    const std::string& texto)
{
    std::vector<std::vector<double>> listas;

    std::size_t i = 0;

    esperar(texto, i, '[');
    saltear_espacios(texto, i);

    if (i < texto.size() && texto[i] == ']')
    {
        ++i;
        saltear_espacios(texto, i);

        if (i != texto.size())
        {
            throw std::runtime_error("sobran caracteres al final");
        }

        return listas;
    }

    while (true)
    {
        std::vector<double> interna;

        esperar(texto, i, '[');
        saltear_espacios(texto, i);

        if (i < texto.size() && texto[i] == ']')
        {
            ++i;
        }
        else
        {
            while (true)
            {
                saltear_espacios(texto, i);
                interna.push_back(leer_numero(texto, i));
                saltear_espacios(texto, i);

                if (i < texto.size() && texto[i] == ',')
                {
                    ++i;
                    continue;
                }

                esperar(texto, i, ']');
                break;
            }
        }

        listas.push_back(interna);

        saltear_espacios(texto, i);

        if (i < texto.size() && texto[i] == ',')
        {
            ++i;
            continue;
        }

        esperar(texto, i, ']');
        break;
    }

    saltear_espacios(texto, i);

    if (i != texto.size())
    {
        throw std::runtime_error("sobran caracteres al final");
    }

    return listas;
}

// ---------------------------------------------------------------------------
// metadatos_fila / no_evaluable
// ---------------------------------------------------------------------------

namespace
{

// fila.get(clave, "") de Python
std::string obtener(const FilaLeida& fila, const std::string& clave)
{
    const FilaLeida::const_iterator encontrado = fila.find(clave);

    return encontrado == fila.end() ? "" : encontrado->second;
}

// Agrega al final, asi el ultimo valor es el que vale (igual que el dict.update
// y el **valores de Python)
void poner(Fila& fila, const std::string& clave, const std::string& valor)
{
    fila.push_back({clave, valor});
}

} // namespace

Fila metadatos_fila(const FilaLeida& fila)
{
    Fila metadatos;

    for (const std::string& campo : METADATOS)
    {
        poner(metadatos, campo, obtener(fila, campo));
    }

    return metadatos;
}

Fila no_evaluable(const std::string& seed,
                  const std::string& motivo,
                  const Fila& valores)
{
    Fila fila;

    poner(fila, "seed", seed);
    poner(fila, "resultado", "NO_EVALUABLE");
    poner(fila, "cota", COTA_SELECCIONADA);
    poner(fila, "observacion", motivo);

    // **valores va al final: pisa lo anterior si repite una clave
    fila.insert(fila.end(), valores.begin(), valores.end());

    return fila;
}

// ---------------------------------------------------------------------------
// analizar_fila
// ---------------------------------------------------------------------------

namespace
{

// math.isclose(a, b, abs_tol=TOLERANCIA) con el rel_tol por defecto de Python
bool isclose(double a, double b)
{
    const double rel_tol = 1e-09;

    if (a == b)
    {
        return true;
    }

    if (std::isinf(a) || std::isinf(b))
    {
        return false;
    }

    const double diferencia = std::fabs(a - b);

    return diferencia
        <= std::max(rel_tol * std::max(std::fabs(a), std::fabs(b)),
                    TOLERANCIA);
}

struct CotaAjustada
{
    std::string nombre;
    double valor_base = 0.0;
    Marea objetivo;
    int prioridad_empate = 0;
};

std::vector<CotaAjustada> calcular_cotas_ajustadas(
    const EntradaCota& entrada,
    const std::vector<DatoMarea>& mareas)
{
    std::vector<CotaAjustada> calculadas;

    for (const DefinicionCota& definicion : definiciones_cotas())
    {
        const std::optional<double> base = definicion.calcular(entrada);

        if (!base.has_value())
        {
            throw std::runtime_error(
                "La cota " + definicion.nombre
                + " no quedo demostrada por su solver.");
        }

        const std::optional<Marea> ajustada =
            ajustar_cota_a_mareas(base.value(), mareas);

        if (!ajustada.has_value())
        {
            throw std::runtime_error(
                "La cota " + definicion.nombre
                + " no pudo ajustarse a las mareas disponibles.");
        }

        CotaAjustada cota;
        cota.nombre = definicion.nombre;
        cota.valor_base = base.value();
        cota.objetivo = ajustada.value();
        cota.prioridad_empate = definicion.prioridad_empate;
        calculadas.push_back(cota);
    }

    return calculadas;
}

const CotaAjustada* elegir_mejor_cota(
    const std::vector<CotaAjustada>& cotas)
{
    const CotaAjustada* mejor = nullptr;

    for (const CotaAjustada& candidata : cotas)
    {
        if (mejor == nullptr)
        {
            mejor = &candidata;
            continue;
        }

        const bool empate = isclose(candidata.objetivo.tiempo,
                                    mejor->objetivo.tiempo);

        if ((!empate
             && candidata.objetivo.tiempo > mejor->objetivo.tiempo)
            || (empate
                && candidata.prioridad_empate > mejor->prioridad_empate))
        {
            mejor = &candidata;
        }
    }

    return mejor;
}

std::string valor_ajustado_de(const std::vector<CotaAjustada>& cotas,
                              const std::string& nombre)
{
    for (const CotaAjustada& cota : cotas)
    {
        if (cota.nombre == nombre)
        {
            return formato_numero(cota.objetivo.tiempo);
        }
    }

    return "";
}

// float(texto) / int(texto) de Python, que exigen que no sobre nada
double a_real(const std::string& texto)
{
    std::size_t leidos = 0;
    const double valor = std::stod(texto, &leidos);

    while (leidos < texto.size()
           && (texto[leidos] == ' ' || texto[leidos] == '\t'))
    {
        ++leidos;
    }

    if (leidos != texto.size())
    {
        throw std::invalid_argument("no es un numero: '" + texto + "'");
    }

    return valor;
}

int a_entero(const std::string& texto)
{
    std::size_t leidos = 0;
    const int valor = std::stoi(texto, &leidos);

    while (leidos < texto.size()
           && (texto[leidos] == ' ' || texto[leidos] == '\t'))
    {
        ++leidos;
    }

    if (leidos != texto.size())
    {
        throw std::invalid_argument("no es un entero: '" + texto + "'");
    }

    return valor;
}

} // namespace

Fila analizar_fila(const FilaLeida& fila)
{
    const std::string seed = obtener(fila, "seed");
    const Fila metadatos = metadatos_fila(fila);

    if (obtener(fila, "estado") != "OK")
    {
        const std::string error = obtener(fila, "error");

        return no_evaluable(
            seed,
            error.empty() ? "La instancia no termino correctamente." : error,
            metadatos);
    }

    EntradaCota entrada_cota;
    std::vector<DatoMarea> mareas;
    double tmax = 0.0;

    try
    {
        const std::vector<std::vector<double>> barcos =
            parsear_lista_de_listas(obtener(fila, "datos_barcos"));

        for (const std::vector<double>& barco : barcos)
        {
            if (barco.size() < 2)
            {
                throw std::runtime_error(
                    "un barco no tiene (id, tiempo de servicio)");
            }

            entrada_cota.barcos.push_back(
                std::make_pair(static_cast<int>(barco[0]), barco[1]));
        }

        entrada_cota.cantidad_amarras =
            a_entero(obtener(fila, "cantidad_amarras"));

        const std::vector<std::vector<double>> leidas =
            parsear_lista_de_listas(obtener(fila, "datos_mareas"));

        for (const std::vector<double>& marea : leidas)
        {
            if (marea.size() < 3)
            {
                throw std::runtime_error(
                    "una marea no tiene (id, inicio, fin)");
            }

            mareas.push_back(std::make_tuple(
                static_cast<int>(marea[0]), marea[1], marea[2]));
        }

        // La cota por cantidad de mareas las necesita; las otras las ignoran
        entrada_cota.mareas = mareas;

        tmax = a_real(obtener(fila, "tmax_completo"));
    }
    catch (const std::exception& error)
    {
        return no_evaluable(
            seed,
            std::string("Datos invalidos: ") + error.what(),
            metadatos);
    }

    std::vector<CotaAjustada> cotas;

    try
    {
        cotas = calcular_cotas_ajustadas(entrada_cota, mareas);
    }
    catch (const std::exception& error)
    {
        return no_evaluable(
            seed,
            std::string("No se pudieron calcular las tres cotas: ")
                + error.what(),
            metadatos);
    }

    const CotaAjustada* mejor_cota = elegir_mejor_cota(cotas);

    if (mejor_cota == nullptr)
    {
        return no_evaluable(
            seed,
            "Ninguna de las tres cotas pudo calcularse y ajustarse.",
            metadatos);
    }

    const Marea& objetivo = mejor_cota->objetivo;
    const std::optional<Marea> marea_fin = marea_del_tmax(tmax, mareas);

    if (!marea_fin.has_value())
    {
        return no_evaluable(
            seed,
            "No se pudo identificar una marea valida.",
            metadatos);
    }

    const double brecha_horas = tmax - objetivo.tiempo;

    // Las posiciones son indices, asi que la resta se hace en entero con signo
    const long long brecha_mareas =
        static_cast<long long>(marea_fin->posicion)
        - static_cast<long long>(objetivo.posicion);

    Fila valores = metadatos;

    poner(valores, "cota", COTA_SELECCIONADA);
    poner(valores, "cota_ganadora", mejor_cota->nombre);
    poner(valores,
          "valor_promedio_ajustado",
          valor_ajustado_de(cotas, "PROMEDIO"));
    poner(valores,
          "valor_packing_ajustado",
          valor_ajustado_de(cotas, "PACKING"));
    poner(valores,
          "valor_mareas_ajustado",
          valor_ajustado_de(cotas, "MAREAS"));
    poner(valores,
          "valor_cota_base",
          formato_numero(mejor_cota->valor_base));
    poner(valores, "valor_cota_ajustado", formato_numero(objetivo.tiempo));
    poner(valores, "id_marea_objetivo", std::to_string(objetivo.id));
    poner(valores,
          "intervalo_marea_objetivo",
          intervalo(std::optional<Marea>(objetivo)));
    poner(valores, "id_marea_tmax_solucion", std::to_string(marea_fin->id));
    poner(valores, "intervalo_marea_tmax_solucion", intervalo(marea_fin));
    poner(valores, "tmax_solucion", formato_numero(tmax));
    poner(valores, "brecha_horas", formato_numero(brecha_horas));
    poner(valores, "brecha_mareas", std::to_string(brecha_mareas));

    if (brecha_horas < -TOLERANCIA || brecha_mareas < 0)
    {
        return no_evaluable(
            seed,
            "El Tmax es menor que la cota demostrada; los datos son "
            "inconsistentes.",
            valores);
    }

    const bool es_optimo = isclose(tmax, objetivo.tiempo);

    Fila resultado;

    poner(resultado, "seed", seed);
    poner(resultado,
          "resultado",
          es_optimo ? "OPTIMO_GARANTIZADO" : "NO_GARANTIZADO");

    resultado.insert(resultado.end(), valores.begin(), valores.end());

    poner(resultado,
          "observacion",
          es_optimo
              ? "El Tmax coincide con la cota ajustada dentro de la "
                "tolerancia numerica. Cota ganadora: "
                    + mejor_cota->nombre + "."
              : "El Tmax supera la cota ajustada. Cota ganadora: "
                    + mejor_cota->nombre + ".");

    return resultado;
}

// ---------------------------------------------------------------------------
// ruta_nueva / analizar_archivo
// ---------------------------------------------------------------------------

fs::path ruta_nueva(const fs::path& resultado)
{
    std::error_code ec;
    fs::create_directories(carpeta_salida(), ec);

    // re.sub(r"^resultado_", "analizado_", resultado.stem)
    std::string nombre = resultado.stem().string();

    const std::string prefijo = "resultado_";

    if (nombre.compare(0, prefijo.size(), prefijo) == 0)
    {
        nombre = "analizado_" + nombre.substr(prefijo.size());
    }

    fs::path ruta = carpeta_salida() / (nombre + ".dat");

    int numero = 2;

    while (fs::exists(ruta, ec))
    {
        ruta = carpeta_salida() / (nombre + "_" + std::to_string(numero)
                                   + ".dat");
        ++numero;
    }

    return ruta;
}

namespace
{

// writer.writeheader() + writer.writerows(analisis), con el modo "x" de
// Python: falla si el archivo ya existe.
void escribir_analisis(const fs::path& salida,
                       const std::vector<Fila>& analisis)
{
    std::error_code ec;

    if (fs::exists(salida, ec))
    {
        throw std::runtime_error("El archivo ya existe: " + salida.string());
    }

    std::ofstream archivo(salida, std::ios::binary);

    if (!archivo.is_open())
    {
        throw std::runtime_error(
            "No se pudo abrir para escribir " + salida.string());
    }

    for (std::size_t i = 0; i < COLUMNAS.size(); ++i)
    {
        if (i != 0)
        {
            archivo << '\t';
        }

        archivo << escapar_csv(COLUMNAS[i]);
    }

    archivo << "\r\n";

    for (const Fila& fila : analisis)
    {
        // DictWriter escribe en el orden de fieldnames y pone "" en lo que
        // falta. El ultimo valor de cada clave es el que vale.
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

            const std::map<std::string, std::string>::const_iterator
                encontrado = valores.find(COLUMNAS[i]);

            if (encontrado != valores.end())
            {
                archivo << escapar_csv(encontrado->second);
            }
        }

        archivo << "\r\n";
    }
}

// El fila["resultado"] del conteo final
std::string resultado_de(const Fila& fila)
{
    std::string valor;

    for (const std::pair<std::string, std::string>& campo : fila)
    {
        if (campo.first == "resultado")
        {
            valor = campo.second;
        }
    }

    return valor;
}

} // namespace

fs::path analizar_archivo(const fs::path& resultado)
{
    const std::vector<FilaLeida> filas = leer_dat(resultado);

    std::vector<Fila> analisis;
    analisis.reserve(filas.size());

    for (const FilaLeida& fila : filas)
    {
        analisis.push_back(analizar_fila(fila));
    }

    const fs::path salida = ruta_nueva(resultado);

    escribir_analisis(salida, analisis);

    // sorted(conteos.items()): el std::map ya queda ordenado por clave
    std::map<std::string, int> conteos;

    for (const Fila& fila : analisis)
    {
        ++conteos[resultado_de(fila)];
    }

    std::cout << "Analisis guardado en: " << salida.string() << std::endl;

    for (const std::pair<const std::string, int>& par : conteos)
    {
        std::cout << par.first << ": " << par.second << std::endl;
    }

    return salida;
}

} // namespace analizador
