#ifndef REGISTRO_CONSTRUCTORES_HPP
#define REGISTRO_CONSTRUCTORES_HPP

#include "constructor_reduccion_amarras.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// Configuracion comun. Cada constructor consume solamente los campos que
// entiende; los demas se ignoran de forma segura.
struct ConfiguracionConstructor
{
    std::string nombre = "constructor1";
    std::optional<std::uint64_t> semilla;
    std::optional<std::size_t> limite_retrocesos;
    std::optional<std::size_t> limite_reinicios;
    std::optional<double> limite_tiempo_segundos;
    bool determinista = true;
    int nivel_logging = 0;
};

struct ResultadoConstruccion
{
    PuertoPtr solucion;
    DiagnosticoConstruccion diagnostico;
};

class Constructor
{
public:
    virtual ~Constructor() = default;

    virtual std::string nombre() const = 0;

    virtual ResultadoConstruccion construir(
        const std::vector<std::pair<int, double>>& barcos,
        const std::vector<std::tuple<int, double, double>>& mareas,
        int cantidad_amarras,
        const ConfiguracionConstructor& configuracion) const = 0;
};

using FactoryConstructor =
    std::function<std::unique_ptr<Constructor>()>;

// Registro por valor, sin estado global mutable. Los nombres se normalizan
// quitando espacios exteriores y pasando ASCII a minusculas.
class RegistroConstructores
{
public:
    void registrar(const std::string& nombre, FactoryConstructor factory);

    std::unique_ptr<Constructor> crear(const std::string& nombre) const;

    std::vector<std::string> disponibles() const;

private:
    std::map<std::string, FactoryConstructor> factories_;
};

RegistroConstructores crear_registro_constructores_estandar();

struct ResultadoValidacion
{
    bool valida = false;
    std::string error;
};

// Valida una solucion contra la instancia original, sin confiar en el
// constructor que la produjo.
ResultadoValidacion validar_solucion_constructor(
    const PuertoPtr& solucion,
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int cantidad_amarras,
    const std::string& constructor,
    const std::string& instancia);

struct ResultadoEjecucionConstructor
{
    PuertoPtr solucion;
    DiagnosticoConstruccion diagnostico;
    std::string constructor;
    std::string error;

    bool exitosa() const
    {
        return solucion != nullptr && error.empty();
    }
};

// Punto unico usado por las capas de ejecucion. Selecciona por nombre,
// construye y valida antes de devolver una solucion utilizable.
ResultadoEjecucionConstructor ejecutar_constructor(
    const RegistroConstructores& registro,
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int cantidad_amarras,
    const ConfiguracionConstructor& configuracion =
        ConfiguracionConstructor(),
    const std::string& instancia = "instancia");

#endif // REGISTRO_CONSTRUCTORES_HPP
