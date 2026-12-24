#include "registro_constructores.hpp"

#include "../constructor2/constructor2.hpp"
#include "../constructor3/constructor3.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace
{

std::string normalizar_nombre(const std::string& nombre)
{
    std::size_t inicio = 0;
    while (inicio < nombre.size()
           && std::isspace(static_cast<unsigned char>(nombre[inicio])))
    {
        ++inicio;
    }

    std::size_t fin = nombre.size();
    while (fin > inicio
           && std::isspace(static_cast<unsigned char>(nombre[fin - 1])))
    {
        --fin;
    }

    std::string normalizado = nombre.substr(inicio, fin - inicio);
    std::transform(normalizado.begin(), normalizado.end(),
                   normalizado.begin(), [](unsigned char caracter) {
                       return static_cast<char>(std::tolower(caracter));
                   });
    return normalizado;
}

std::string unir(const std::vector<std::string>& nombres)
{
    std::ostringstream salida;
    for (std::size_t i = 0; i < nombres.size(); ++i)
    {
        if (i != 0) salida << ", ";
        salida << nombres[i];
    }
    return salida.str();
}

class AdaptadorConstructor1 : public Constructor
{
public:
    std::string nombre() const override { return "constructor1"; }

    ResultadoConstruccion construir(
        const std::vector<std::pair<int, double>>& barcos,
        const std::vector<std::tuple<int, double, double>>& mareas,
        int cantidad_amarras,
        const ConfiguracionConstructor&) const override
    {
        ResultadoConstruccion resultado;
        resultado.solucion = constructor_reduccion_amarras(
            barcos, mareas, cantidad_amarras, &resultado.diagnostico);
        return resultado;
    }
};

class AdaptadorConstructor2 : public Constructor
{
public:
    std::string nombre() const override { return "constructor2"; }

    ResultadoConstruccion construir(
        const std::vector<std::pair<int, double>>& barcos,
        const std::vector<std::tuple<int, double, double>>& mareas,
        int cantidad_amarras,
        const ConfiguracionConstructor&) const override
    {
        ResultadoConstruccion resultado;
        resultado.solucion = constructor2(
            barcos, mareas, cantidad_amarras, &resultado.diagnostico);
        return resultado;
    }
};

class AdaptadorConstructor3 : public Constructor
{
public:
    std::string nombre() const override { return "constructor3"; }

    ResultadoConstruccion construir(
        const std::vector<std::pair<int, double>>& barcos,
        const std::vector<std::tuple<int, double, double>>& mareas,
        int cantidad_amarras,
        const ConfiguracionConstructor& configuracion) const override
    {
        ConfiguracionConstructor3 especifica;
        if (configuracion.limite_retrocesos.has_value())
        {
            especifica.max_retrocesos =
                configuracion.limite_retrocesos.value();
        }

        ResultadoConstruccion resultado;
        resultado.solucion = constructor3(
            barcos, mareas, cantidad_amarras, especifica,
            &resultado.diagnostico, nullptr);
        return resultado;
    }
};

bool casi_igual(double izquierda, double derecha)
{
    const double escala = std::max(
        1.0, std::max(std::fabs(izquierda), std::fabs(derecha)));
    return std::fabs(izquierda - derecha) <= 1e-9 * escala;
}

bool salida_en_marea(
    double salida,
    const std::vector<std::tuple<int, double, double>>& mareas)
{
    for (const auto& marea : mareas)
    {
        if (std::get<1>(marea) <= salida
            && salida <= std::get<2>(marea))
        {
            return true;
        }
    }
    return false;
}

ResultadoValidacion fallo_validacion(const std::string& constructor,
                                     const std::string& instancia,
                                     const std::string& condicion)
{
    ResultadoValidacion resultado;
    resultado.error = "Constructor '" + constructor + "', instancia '"
                      + instancia + "': " + condicion;
    return resultado;
}

} // namespace

void RegistroConstructores::registrar(const std::string& nombre,
                                      FactoryConstructor factory)
{
    const std::string clave = normalizar_nombre(nombre);
    if (clave.empty())
    {
        throw std::invalid_argument(
            "El nombre de un constructor no puede estar vacio.");
    }
    if (!factory)
    {
        throw std::invalid_argument(
            "La factory del constructor '" + clave + "' es nula.");
    }
    if (factories_.count(clave) != 0)
    {
        throw std::invalid_argument(
            "El constructor '" + clave + "' ya esta registrado.");
    }
    factories_.emplace(clave, std::move(factory));
}

std::unique_ptr<Constructor> RegistroConstructores::crear(
    const std::string& nombre) const
{
    const std::string clave = normalizar_nombre(nombre);
    const auto encontrado = factories_.find(clave);
    if (encontrado == factories_.end())
    {
        throw std::invalid_argument(
            "Constructor desconocido '" + nombre
            + "'. Disponibles: " + unir(disponibles()) + ".");
    }
    std::unique_ptr<Constructor> constructor = encontrado->second();
    if (constructor == nullptr)
    {
        throw std::runtime_error(
            "La factory del constructor '" + clave + "' devolvio null.");
    }
    return constructor;
}

std::vector<std::string> RegistroConstructores::disponibles() const
{
    std::vector<std::string> nombres;
    nombres.reserve(factories_.size());
    for (const auto& entrada : factories_) nombres.push_back(entrada.first);
    return nombres;
}

RegistroConstructores crear_registro_constructores_estandar()
{
    RegistroConstructores registro;
    registro.registrar("constructor1", [] {
        return std::make_unique<AdaptadorConstructor1>();
    });
    registro.registrar("constructor2", [] {
        return std::make_unique<AdaptadorConstructor2>();
    });
    registro.registrar("constructor3", [] {
        return std::make_unique<AdaptadorConstructor3>();
    });
    return registro;
}

ResultadoValidacion validar_solucion_constructor(
    const PuertoPtr& solucion,
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int cantidad_amarras,
    const std::string& constructor,
    const std::string& instancia)
{
    if (solucion == nullptr)
    {
        return fallo_validacion(constructor, instancia,
                                "la solucion es nula.");
    }
    if (solucion->amarras.size()
        != static_cast<std::size_t>(cantidad_amarras))
    {
        return fallo_validacion(
            constructor, instancia,
            "cantidad incorrecta de amarras: esperadas "
                + std::to_string(cantidad_amarras) + ", obtenidas "
                + std::to_string(solucion->amarras.size()) + ".");
    }

    std::unordered_map<int, double> esperados;
    for (const auto& barco : barcos)
    {
        if (!esperados.emplace(barco.first, barco.second).second)
        {
            return fallo_validacion(
                constructor, instancia,
                "la entrada contiene el barco duplicado "
                    + std::to_string(barco.first) + ".");
        }
    }

    std::unordered_set<int> universo_puerto;
    for (const BarcoPtr& barco : solucion->barcos)
    {
        if (barco == nullptr)
        {
            return fallo_validacion(constructor, instancia,
                                    "el universo contiene un barco nulo.");
        }
        const auto esperado = esperados.find(barco->ID);
        if (esperado == esperados.end())
        {
            return fallo_validacion(
                constructor, instancia,
                "barco desconocido " + std::to_string(barco->ID)
                    + " en el universo del puerto.");
        }
        if (!universo_puerto.insert(barco->ID).second)
        {
            return fallo_validacion(
                constructor, instancia,
                "barco duplicado " + std::to_string(barco->ID)
                    + " en el universo del puerto.");
        }
        if (!casi_igual(barco->tiempo_servicio, esperado->second))
        {
            return fallo_validacion(
                constructor, instancia,
                "tiempo de servicio inconsistente para el barco "
                    + std::to_string(barco->ID) + ".");
        }
    }
    if (universo_puerto.size() != esperados.size())
    {
        return fallo_validacion(
            constructor, instancia,
            "faltan barcos en el universo del puerto.");
    }

    std::unordered_set<int> asignados;
    for (std::size_t indice = 0; indice < solucion->amarras.size(); ++indice)
    {
        const AmarraPtr& amarra = solucion->amarras[indice];
        if (amarra == nullptr)
        {
            return fallo_validacion(
                constructor, instancia,
                "la amarra " + std::to_string(indice + 1) + " es nula.");
        }
        if (amarra->barcos.size() != amarra->tiempo_barco.size())
        {
            return fallo_validacion(
                constructor, instancia,
                "la amarra " + std::to_string(amarra->ID)
                    + " tiene distinta cantidad de barcos y tiempos.");
        }

        double tiempo = 0.0;
        double desperdicio = 0.0;
        for (std::size_t posicion = 0;
             posicion < amarra->barcos.size(); ++posicion)
        {
            const BarcoPtr& barco = amarra->barcos[posicion];
            if (barco == nullptr)
            {
                return fallo_validacion(
                    constructor, instancia,
                    "barco nulo en amarra "
                        + std::to_string(amarra->ID) + ".");
            }
            const auto esperado = esperados.find(barco->ID);
            if (esperado == esperados.end())
            {
                return fallo_validacion(
                    constructor, instancia,
                    "barco desconocido " + std::to_string(barco->ID)
                        + " en amarra " + std::to_string(amarra->ID) + ".");
            }
            if (!asignados.insert(barco->ID).second)
            {
                return fallo_validacion(
                    constructor, instancia,
                    "barco duplicado " + std::to_string(barco->ID)
                        + " en amarra " + std::to_string(amarra->ID) + ".");
            }

            const InfoBarco& info = amarra->tiempo_barco[posicion];
            if (info.id != barco->ID || !casi_igual(info.hora_entrada, tiempo))
            {
                return fallo_validacion(
                    constructor, instancia,
                    "orden o tiempo de entrada incoherente para el barco "
                        + std::to_string(barco->ID) + " en amarra "
                        + std::to_string(amarra->ID) + ".");
            }
            const double desperdicio_esperado =
                info.tiempo_en_amarra - esperado->second;
            if (desperdicio_esperado < -1e-9
                || !casi_igual(info.desperdicio, desperdicio_esperado))
            {
                return fallo_validacion(
                    constructor, instancia,
                    "desperdicio incoherente para el barco "
                        + std::to_string(barco->ID) + " en amarra "
                        + std::to_string(amarra->ID) + ".");
            }

            const double salida = info.hora_entrada
                                  + info.tiempo_en_amarra;
            if (!salida_en_marea(salida, mareas))
            {
                return fallo_validacion(
                    constructor, instancia,
                    "el barco " + std::to_string(barco->ID)
                        + " de la amarra " + std::to_string(amarra->ID)
                        + " sale fuera de las mareas.");
            }
            tiempo = salida;
            desperdicio += info.desperdicio;
        }

        if (!casi_igual(amarra->tiempo_total, tiempo)
            || !casi_igual(amarra->tiempo_desperdiciado, desperdicio))
        {
            return fallo_validacion(
                constructor, instancia,
                "totales incoherentes en amarra "
                    + std::to_string(amarra->ID) + ".");
        }
    }

    if (asignados.size() != esperados.size())
    {
        std::vector<int> faltantes;
        for (const auto& esperado : esperados)
        {
            if (asignados.count(esperado.first) == 0)
                faltantes.push_back(esperado.first);
        }
        std::sort(faltantes.begin(), faltantes.end());
        std::ostringstream detalle;
        detalle << "faltan barcos:";
        for (int id : faltantes) detalle << " " << id;
        detalle << ".";
        return fallo_validacion(constructor, instancia, detalle.str());
    }

    if (solucion->cantidad_barcos_colocados
            != static_cast<int>(esperados.size())
        || solucion->cantidad_barcos_no_colocados != 0)
    {
        return fallo_validacion(
            constructor, instancia,
            "quedan barcos pendientes: colocados="
                + std::to_string(solucion->cantidad_barcos_colocados)
                + ", pendientes="
                + std::to_string(solucion->cantidad_barcos_no_colocados)
                + ".");
    }

    ResultadoValidacion resultado;
    resultado.valida = true;
    return resultado;
}

ResultadoEjecucionConstructor ejecutar_constructor(
    const RegistroConstructores& registro,
    const std::vector<std::pair<int, double>>& barcos,
    const std::vector<std::tuple<int, double, double>>& mareas,
    int cantidad_amarras,
    const ConfiguracionConstructor& configuracion,
    const std::string& instancia)
{
    std::unique_ptr<Constructor> constructor =
        registro.crear(configuracion.nombre);
    ResultadoConstruccion construccion = constructor->construir(
        barcos, mareas, cantidad_amarras, configuracion);

    ResultadoEjecucionConstructor resultado;
    resultado.solucion = construccion.solucion;
    resultado.diagnostico = construccion.diagnostico;
    resultado.constructor = constructor->nombre();

    const ResultadoValidacion validacion = validar_solucion_constructor(
        resultado.solucion, barcos, mareas, cantidad_amarras,
        resultado.constructor, instancia);
    if (!validacion.valida)
    {
        resultado.error = validacion.error;
        if (resultado.solucion == nullptr
            && !resultado.diagnostico.motivo.empty())
        {
            resultado.error += " " + resultado.diagnostico.motivo;
        }
    }
    return resultado;
}
