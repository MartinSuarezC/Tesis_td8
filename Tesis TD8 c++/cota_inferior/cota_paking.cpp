// Cota inferior por packing: el minimo tiempo maximo posible entre todas las
// amarras, resuelto como un MIP.
//
// Traduccion a C++ de cota_inferior/cota_paking.py (ver cota_inferior.hpp para
// las notas de la traduccion).
//
// El original usa pyscipopt. Aca se arma el mismo modelo con la API de C de
// SCIP, que es la misma libreria por debajo:
//
//   min z
//   s.a.  sum_j x[i][j] == 1            para cada barco i
//         sum_i t_i x[i][j] - z <= 0    para cada amarra j
//         x binaria, z >= 0 continua
//
// Si el proyecto se compila sin SCIP (sin -DHAY_SCIP), calcular_cota lanza en
// vez de devolver un numero: una cota que no se pudo demostrar no se inventa.
// El Makefile define HAY_SCIP solo cuando encuentra la libreria.

#include "cota_inferior.hpp"

#include <map>
#include <stdexcept>
#include <string>

#ifdef HAY_SCIP
#include <scip/scip.h>
#include <scip/scipdefplugins.h>
#endif

namespace cota_paking
{

bool hay_solver()
{
#ifdef HAY_SCIP
    return true;
#else
    return false;
#endif
}

#ifdef HAY_SCIP

namespace
{

// Corta con una excepcion si SCIP devuelve un error, asi no se sigue con un
// modelo a medio armar
void revisar(SCIP_RETCODE codigo, const std::string& paso)
{
    if (codigo != SCIP_OKAY)
    {
        throw std::runtime_error("SCIP fallo en " + paso + " (codigo "
                                 + std::to_string(codigo) + ").");
    }
}

// Libera el SCIP* aunque se escape una excepcion
class Modelo
{
public:
    Modelo()
    {
        revisar(SCIPcreate(&scip_), "SCIPcreate");
        revisar(SCIPincludeDefaultPlugins(scip_), "SCIPincludeDefaultPlugins");
    }

    ~Modelo()
    {
        if (scip_ != nullptr)
        {
            SCIPfree(&scip_);
        }
    }

    Modelo(const Modelo&) = delete;
    Modelo& operator=(const Modelo&) = delete;

    SCIP* get() const { return scip_; }

private:
    SCIP* scip_ = nullptr;
};

} // namespace

std::optional<double> tiempo_maximo_minimo(
    const std::vector<std::pair<int, double>>& barcos,
    int cantidad_amarras)
{
    // El dict {barco: tiempo} de Python: con ids repetidos vale el ultimo
    std::map<int, double> tiempos;

    for (const std::pair<int, double>& barco : barcos)
    {
        tiempos[barco.first] = barco.second;
    }

    Modelo modelo;
    SCIP* scip = modelo.get();

    // model.hideOutput()
    SCIPsetMessagehdlrQuiet(scip, TRUE);

    revisar(SCIPcreateProbBasic(scip, "asignacion_barcos"),
            "SCIPcreateProbBasic");
    revisar(SCIPsetObjsense(scip, SCIP_OBJSENSE_MINIMIZE), "SCIPsetObjsense");

    // z = carga maxima entre todas las amarras (la unica en la funcion
    // objetivo, con coeficiente 1)
    SCIP_VAR* z = nullptr;

    revisar(SCIPcreateVarBasic(scip,
                               &z,
                               "z",
                               0.0,
                               SCIPinfinity(scip),
                               1.0,
                               SCIP_VARTYPE_CONTINUOUS),
            "crear z");
    revisar(SCIPaddVar(scip, z), "agregar z");

    // x[i][j] = 1 si el barco i va a la amarra j
    std::map<int, std::vector<SCIP_VAR*>> x;

    for (const std::pair<const int, double>& barco : tiempos)
    {
        std::vector<SCIP_VAR*> fila;
        fila.reserve(static_cast<std::size_t>(cantidad_amarras));

        for (int j = 1; j <= cantidad_amarras; ++j)
        {
            SCIP_VAR* variable = nullptr;

            const std::string nombre = "x_" + std::to_string(barco.first)
                                     + "_" + std::to_string(j);

            revisar(SCIPcreateVarBasic(scip,
                                       &variable,
                                       nombre.c_str(),
                                       0.0,
                                       1.0,
                                       0.0,
                                       SCIP_VARTYPE_BINARY),
                    "crear " + nombre);
            revisar(SCIPaddVar(scip, variable), "agregar " + nombre);

            fila.push_back(variable);
        }

        x[barco.first] = fila;
    }

    // Cada barco va a exactamente una amarra
    for (const std::pair<const int, double>& barco : tiempos)
    {
        const std::vector<SCIP_VAR*>& fila = x.at(barco.first);

        std::vector<SCIP_Real> coeficientes(fila.size(), 1.0);

        SCIP_CONS* restriccion = nullptr;

        const std::string nombre = "asignado_" + std::to_string(barco.first);

        revisar(SCIPcreateConsBasicLinear(scip,
                                          &restriccion,
                                          nombre.c_str(),
                                          static_cast<int>(fila.size()),
                                          const_cast<SCIP_VAR**>(fila.data()),
                                          coeficientes.data(),
                                          1.0,
                                          1.0),
                "crear " + nombre);
        revisar(SCIPaddCons(scip, restriccion), "agregar " + nombre);
        revisar(SCIPreleaseCons(scip, &restriccion), "liberar " + nombre);
    }

    // La carga de cada amarra no puede superar z
    for (int j = 1; j <= cantidad_amarras; ++j)
    {
        std::vector<SCIP_VAR*> variables;
        std::vector<SCIP_Real> coeficientes;

        for (const std::pair<const int, double>& barco : tiempos)
        {
            variables.push_back(x.at(barco.first)[static_cast<std::size_t>(j)
                                                  - 1]);
            coeficientes.push_back(barco.second);
        }

        // ... - z <= 0
        variables.push_back(z);
        coeficientes.push_back(-1.0);

        SCIP_CONS* restriccion = nullptr;

        const std::string nombre = "carga_" + std::to_string(j);

        revisar(SCIPcreateConsBasicLinear(scip,
                                          &restriccion,
                                          nombre.c_str(),
                                          static_cast<int>(variables.size()),
                                          variables.data(),
                                          coeficientes.data(),
                                          -SCIPinfinity(scip),
                                          0.0),
                "crear " + nombre);
        revisar(SCIPaddCons(scip, restriccion), "agregar " + nombre);
        revisar(SCIPreleaseCons(scip, &restriccion), "liberar " + nombre);
    }

    revisar(SCIPsolve(scip), "SCIPsolve");

    // Una solucion factible no certifica una cota inferior: solo el estado
    // optimal prueba que el valor objetivo es el minimo del modelo relajado.
    const bool optimo = SCIPgetStatus(scip) == SCIP_STATUS_OPTIMAL;

    std::optional<double> resultado;

    if (optimo)
    {
        SCIP_SOL* solucion = SCIPgetBestSol(scip);

        if (solucion != nullptr)
        {
            resultado = SCIPgetSolOrigObj(scip, solucion);
        }
    }

    // Las variables se liberan a mano; las restricciones ya se liberaron
    revisar(SCIPreleaseVar(scip, &z), "liberar z");

    for (std::pair<const int, std::vector<SCIP_VAR*>>& fila : x)
    {
        for (SCIP_VAR*& variable : fila.second)
        {
            revisar(SCIPreleaseVar(scip, &variable), "liberar una x");
        }
    }

    return resultado;
}

#else // HAY_SCIP

std::optional<double> tiempo_maximo_minimo(
    const std::vector<std::pair<int, double>>&,
    int)
{
    throw std::runtime_error(
        "La cota de packing necesita SCIP y este binario se compilo sin el. "
        "Compile con SCIP=/ruta/a/scip (ver el Makefile).");
}

#endif // HAY_SCIP

std::optional<double> calcular_cota(const cota_inferior::EntradaCota& entrada)
{
    const int cantidad_amarras = entrada.cantidad_amarras;

    if (cantidad_amarras <= 0)
    {
        throw std::invalid_argument(
            "La cantidad de amarras debe ser positiva.");
    }

    return tiempo_maximo_minimo(entrada.barcos, cantidad_amarras);
}

} // namespace cota_paking
