#ifndef VISUALIZACION_HPP
#define VISUALIZACION_HPP

#include "objetos.hpp"

#include <string>

// Traduccion a C++ de solver/visualizacion.py
//
// El original usa matplotlib (plt.show() abre una ventana). C++ no tiene un
// equivalente directo, asi que esta version escribe un SVG a mano y avisa por
// pantalla donde quedo el archivo. Se abre con cualquier navegador.
//
// El grafico mantiene la misma codificacion visual que el de Python:
//  - bandas celestes para las mareas, con la etiqueta "Marea N" rotada arriba
//  - una barra por barco, coloreada segun su tiempo de servicio
//    (<=5 gold, <=10 orange, el resto red), con borde negro
//  - el tiempo desperdiciado como barra gris rayada a continuacion
//  - el ID del barco ("B7") centrado y en negrita sobre su barra
//  - eje Y con "Amarra N", eje X con grilla punteada, titulo y nombres de ejes
void visualizacion(const PuertoPtr& puerto,
                   const std::string& archivo = "visualizacion.svg");

#endif // VISUALIZACION_HPP
