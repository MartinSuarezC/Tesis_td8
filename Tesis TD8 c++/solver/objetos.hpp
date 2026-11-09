#ifndef OBJETOS_HPP
#define OBJETOS_HPP

#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// Traduccion a C++ de solver/objetos.py
//
// Notas de la traduccion:
//  - Los objetos Barco / Amarra se manejan con shared_ptr para replicar la
//    semantica de referencias de Python (identidad, comparaciones "is", etc.).
//  - Los "None" de Python se representan con std::optional o con punteros nulos.
//  - Las listas [id, tiempo en amarra, desperdicio, hora de entrada] pasan a ser
//    la struct InfoBarco.

// ---------------------------------------------------------------------------
// Barco
// ---------------------------------------------------------------------------

class Barco
{
public:
    int ID;
    double tiempo_servicio;

    Barco(int id, double tiempo_servicio);
};

using BarcoPtr = std::shared_ptr<Barco>;

// ---------------------------------------------------------------------------
// Marea
// ---------------------------------------------------------------------------

class Marea
{
public:
    int ID;
    double inicio;
    double fin;

    Marea(int id, double inicio, double fin);
};

using MareaPtr = std::shared_ptr<Marea>;

// ---------------------------------------------------------------------------
// InfoBarco: una fila de la lista tiempo_barco
// [id, tiempo en la amarra, tiempo perdido, hora en la que entro]
// ---------------------------------------------------------------------------

struct InfoBarco
{
    int id;
    double tiempo_en_amarra;
    double desperdicio;
    double hora_entrada;
};

// ---------------------------------------------------------------------------
// Amarra
// ---------------------------------------------------------------------------

// Resultado de calcular_entrada: (tiempo_total, tiempo_desperdiciado, tiempo_barco)
struct ResultadoEntrada
{
    double tiempo_total;
    double tiempo_desperdiciado;
    std::vector<InfoBarco> tiempo_barco;
};

// Resultado de calcular_salida: (barcos, tiempo_total, tiempo_desperdiciado, tiempo_barco)
struct ResultadoSalida
{
    std::vector<BarcoPtr> barcos;
    double tiempo_total;
    double tiempo_desperdiciado;
    std::vector<InfoBarco> tiempo_barco;
};

class Amarra
{
public:
    int ID;
    std::vector<BarcoPtr> barcos;
    std::vector<InfoBarco> tiempo_barco;

    // Tiempo en el que el ultimo barco se va de la marea
    double tiempo_total;

    // Tiempo que un barco esta ocupando la marea innecesariamente
    // (cuando se paso del tiempo pedido por el barco)
    double tiempo_desperdiciado;

    // Pares [inicio, fin] de cada marea
    std::vector<std::pair<double, double>> mareas;

    Amarra(int id, const std::vector<MareaPtr>& mareas);

    static std::vector<std::pair<double, double>> setear_mareas(
        const std::vector<MareaPtr>& mareas);

    // Pregunta si se puede agregar un barco, devuelve true si hay una marea
    // en la cual pueda salir
    bool barco_entra(const BarcoPtr& barco) const;

    // Pregunta si se puede borrar un barco, devuelve true si ya esta el barco
    // en la amarra
    bool barco_sale(const BarcoPtr& barco) const;

    // Calcula como quedarian los tiempos si agregamos un barco en una posicion.
    // pos == nullopt => al final (como el pos=None de Python)
    std::optional<ResultadoEntrada> calcular_entrada(
        const BarcoPtr& barco,
        std::optional<std::size_t> pos = std::nullopt) const;

    // Calcula como quedarian todos los tiempos si sacamos ese barco
    std::optional<ResultadoSalida> calcular_salida(const BarcoPtr& barco) const;

    bool borrar_barco(const BarcoPtr& barco);

    bool agregar_barco(const BarcoPtr& barco,
                       std::optional<std::size_t> pos = std::nullopt);
};

using AmarraPtr = std::shared_ptr<Amarra>;

// ---------------------------------------------------------------------------
// Puerto
// ---------------------------------------------------------------------------

// (tiempo_total, tiempo_desperdiciado)
struct CosteAmarra
{
    double tiempo_total;
    double tiempo_desperdiciado;
};

// (tmax, vector_tiempos, desperdicio_total)
struct ResultadoRelocate
{
    double tmax;
    std::vector<double> vector_tiempos;
    double desperdicio_total;
};

class Puerto
{
public:
    std::vector<MareaPtr> mareas;
    std::vector<AmarraPtr> amarras;
    std::vector<BarcoPtr> barcos;

    // (amarra de menor tiempo_total, amarra de menor tiempo_desperdiciado)
    std::pair<AmarraPtr, AmarraPtr> amarra_de_menor_coste;

    // (amarra de mayor tiempo_total, amarra de mayor tiempo_desperdiciado)
    std::pair<AmarraPtr, AmarraPtr> amarra_de_mayor_coste;

    int cantidad_barcos_colocados;
    int cantidad_barcos_no_colocados;

    // barcos: pares (id, tiempo_servicio)
    // mareas: ternas (id, inicio, fin)
    Puerto(int cantidad_amarras,
           const std::vector<std::pair<int, double>>& barcos,
           const std::vector<std::tuple<int, double, double>>& mareas);

    void settear_mareas(
        const std::vector<std::tuple<int, double, double>>& mareas);

    void settear_amarras(int cantidad_amarras);

    void settear_barcos(const std::vector<std::pair<int, double>>& barcos);

    void actualizar_costes_amarras();

    void agregar_amarra();

    // Devuelve los barcos que quedaron sueltos, o nullopt si la amarra no
    // pertenece al puerto
    std::optional<std::vector<BarcoPtr>> borrar_amarra(const AmarraPtr& amarra);

    std::optional<CosteAmarra> consulta_agregar_barco(
        const AmarraPtr& amarra,
        const BarcoPtr& barco,
        std::optional<std::size_t> pos = std::nullopt) const;

    std::optional<CosteAmarra> consulta_borrar_barco(
        const AmarraPtr& amarra,
        const BarcoPtr& barco) const;

    bool agregar_barco(const AmarraPtr& amarra,
                       const BarcoPtr& barco,
                       std::optional<std::size_t> pos = std::nullopt);

    bool borrar_barco(const AmarraPtr& amarra, const BarcoPtr& barco);

    std::optional<ResultadoRelocate> consulta_relocate(
        const AmarraPtr& amarra_origen,
        const BarcoPtr& barco,
        const AmarraPtr& amarra_destino,
        std::optional<std::size_t> pos) const;

    // Equivalente al __str__ de Python
    std::string to_string() const;

private:
    bool contiene_amarra(const AmarraPtr& amarra) const;
};

using PuertoPtr = std::shared_ptr<Puerto>;

std::ostream& operator<<(std::ostream& os, const Puerto& puerto);

#endif // OBJETOS_HPP
