#include "../solver/busqueda_local.hpp"
#include "../solver/registro_constructores.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{

using Barcos = std::vector<std::pair<int, double>>;
using Mareas = std::vector<std::tuple<int, double, double>>;

void comprobar(bool condicion, const std::string& mensaje)
{
    if (!condicion)
    {
        std::cerr << "FALLO: " << mensaje << '\n';
        std::exit(1);
    }
}

const Barcos BARCOS{{1, 2.0}, {2, 3.0}, {3, 4.0}, {4, 5.0}};
const Mareas MAREAS{{1, 0.0, 1000.0}};

ResultadoEjecucionConstructor ejecutar(const std::string& nombre)
{
    ConfiguracionConstructor configuracion;
    configuracion.nombre = nombre;
    return ejecutar_constructor(crear_registro_constructores_estandar(),
                                BARCOS, MAREAS, 2, configuracion,
                                "prueba-comun");
}

void comprobar_selecciones()
{
    for (const std::string& nombre :
         {"constructor1", "constructor2", "constructor3"})
    {
        const ResultadoEjecucionConstructor resultado = ejecutar(nombre);
        comprobar(resultado.exitosa(), "debe seleccionar " + nombre
                                     + ": " + resultado.error);
        comprobar(resultado.constructor == nombre,
                  "debe registrar el nombre exacto " + nombre);
    }

    ConfiguracionConstructor predeterminada;
    const ResultadoEjecucionConstructor resultado = ejecutar_constructor(
        crear_registro_constructores_estandar(), BARCOS, MAREAS, 2,
        predeterminada, "prueba-default");
    comprobar(resultado.exitosa()
                  && resultado.constructor == "constructor1",
              "sin nombre debe usar constructor1");

    const ResultadoEjecucionConstructor normalizado =
        ejecutar("  ConSTRuctor2  ");
    comprobar(normalizado.exitosa()
                  && normalizado.constructor == "constructor2",
              "los nombres deben compararse sin mayusculas ni espacios");
}

void comprobar_registro_y_errores()
{
    const RegistroConstructores registro =
        crear_registro_constructores_estandar();
    const std::vector<std::string> esperados{
        "constructor1", "constructor2", "constructor3"};
    comprobar(registro.disponibles() == esperados,
              "el listado debe ser estable y ordenado");

    try
    {
        registro.crear("inexistente");
        comprobar(false, "un constructor desconocido debe fallar");
    }
    catch (const std::invalid_argument& error)
    {
        const std::string mensaje = error.what();
        comprobar(mensaje.find("inexistente") != std::string::npos,
                  "el error debe incluir el nombre desconocido");
        for (const std::string& nombre : esperados)
        {
            comprobar(mensaje.find(nombre) != std::string::npos,
                      "el error debe listar " + nombre);
        }
    }
}

PuertoPtr solucion_valida()
{
    const ResultadoEjecucionConstructor resultado = ejecutar("constructor2");
    comprobar(resultado.exitosa(), "se necesita una solucion base valida");
    return clonar_puerto(resultado.solucion);
}

void comprobar_rechazos()
{
    {
        PuertoPtr puerto = solucion_valida();
        const AmarraPtr& amarra = puerto->amarras.front();
        amarra->barcos.push_back(amarra->barcos.front());
        amarra->tiempo_barco.push_back(amarra->tiempo_barco.front());
        const ResultadoValidacion validacion = validar_solucion_constructor(
            puerto, BARCOS, MAREAS, 2, "mal-duplicado", "duplicados");
        comprobar(!validacion.valida
                      && validacion.error.find("duplicado")
                             != std::string::npos,
                  "debe rechazar barcos duplicados");
    }

    {
        PuertoPtr puerto = solucion_valida();
        AmarraPtr amarra;
        for (const AmarraPtr& candidata : puerto->amarras)
        {
            if (!candidata->barcos.empty())
            {
                amarra = candidata;
                break;
            }
        }
        amarra->barcos.pop_back();
        amarra->tiempo_barco.pop_back();
        amarra->tiempo_total = amarra->tiempo_barco.empty()
                                   ? 0.0
                                   : amarra->tiempo_barco.back().hora_entrada
                                         + amarra->tiempo_barco.back()
                                               .tiempo_en_amarra;
        amarra->tiempo_desperdiciado = 0.0;
        for (const InfoBarco& info : amarra->tiempo_barco)
            amarra->tiempo_desperdiciado += info.desperdicio;
        const ResultadoValidacion validacion = validar_solucion_constructor(
            puerto, BARCOS, MAREAS, 2, "mal-faltante", "faltantes");
        comprobar(!validacion.valida
                      && validacion.error.find("faltan barcos")
                             != std::string::npos,
                  "debe rechazar barcos faltantes");
    }

    {
        const ResultadoValidacion validacion = validar_solucion_constructor(
            solucion_valida(), BARCOS, MAREAS, 1, "mal-k", "amarras");
        comprobar(!validacion.valida
                      && validacion.error.find("cantidad incorrecta")
                             != std::string::npos,
                  "debe rechazar una cantidad incorrecta de amarras");
    }

    {
        const Barcos barcos{{1, 2.0}};
        const Mareas mareas{{1, 0.0, 10.0}};
        PuertoPtr puerto = std::make_shared<Puerto>(1, barcos, mareas);
        comprobar(puerto->agregar_barco(puerto->amarras[0],
                                        puerto->barcos[0]),
                  "la solucion de marea base debe ser factible");
        InfoBarco& info = puerto->amarras[0]->tiempo_barco[0];
        info.tiempo_en_amarra = 11.0;
        info.desperdicio = 9.0;
        puerto->amarras[0]->tiempo_total = 11.0;
        puerto->amarras[0]->tiempo_desperdiciado = 9.0;
        const ResultadoValidacion validacion = validar_solucion_constructor(
            puerto, barcos, mareas, 1, "mal-marea", "mareas");
        comprobar(!validacion.valida
                      && validacion.error.find("fuera de las mareas")
                             != std::string::npos,
                  "debe rechazar una secuencia que viola mareas");
    }
}

void comprobar_compatibilidad_busqueda_local()
{
    for (const std::string& nombre :
         {"constructor1", "constructor2", "constructor3"})
    {
        ResultadoEjecucionConstructor resultado = ejecutar(nombre);
        PuertoPtr puerto = clonar_puerto(resultado.solucion);
        comprobar(busqueda_local(puerto, false) != nullptr,
                  nombre + " debe ser compatible con relocate");
        comprobar(busqueda_local(puerto, true) != nullptr,
                  nombre + " debe ser compatible con swap");
        const ResultadoValidacion validacion = validar_solucion_constructor(
            puerto, BARCOS, MAREAS, 2, nombre, "post-busqueda-local");
        comprobar(validacion.valida,
                  nombre + " debe seguir siendo valido: "
                      + validacion.error);
    }
}

class ConstructorFicticio : public Constructor
{
public:
    std::string nombre() const override { return "ficticio"; }

    ResultadoConstruccion construir(
        const Barcos& barcos,
        const Mareas& mareas,
        int cantidad_amarras,
        const ConfiguracionConstructor&) const override
    {
        ResultadoConstruccion resultado;
        resultado.solucion = std::make_shared<Puerto>(
            cantidad_amarras, barcos, mareas);
        for (std::size_t i = 0; i < resultado.solucion->barcos.size(); ++i)
        {
            const bool agregado = resultado.solucion->agregar_barco(
                resultado.solucion->amarras[i % cantidad_amarras],
                resultado.solucion->barcos[i]);
            if (!agregado)
            {
                resultado.solucion = nullptr;
                resultado.diagnostico.motivo =
                    "El constructor ficticio no pudo agregar un barco.";
                return resultado;
            }
        }
        resultado.diagnostico.objetivo_alcanzado = true;
        resultado.diagnostico.hay_solucion = true;
        resultado.diagnostico.amarras_objetivo = cantidad_amarras;
        resultado.diagnostico.amarras_obtenidas = cantidad_amarras;
        return resultado;
    }
};

void comprobar_extension_sin_cambiar_instancia()
{
    RegistroConstructores registro;
    registro.registrar("ficticio", [] {
        return std::make_unique<ConstructorFicticio>();
    });
    ConfiguracionConstructor configuracion;
    configuracion.nombre = "ficticio";
    const ResultadoEjecucionConstructor resultado = ejecutar_constructor(
        registro, BARCOS, MAREAS, 2, configuracion, "extension");
    comprobar(resultado.exitosa() && resultado.constructor == "ficticio",
              "un constructor nuevo debe requerir solo registrarlo");
}

} // namespace

int main()
{
    comprobar_selecciones();
    comprobar_registro_y_errores();
    comprobar_rechazos();
    comprobar_compatibilidad_busqueda_local();
    comprobar_extension_sin_cambiar_instancia();
    std::cout << "OK: registro, seleccion y validacion de constructores\n";
    return 0;
}
