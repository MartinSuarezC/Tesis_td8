# Como correr una instancia

Hay dos cosas distintas que se pueden correr:

- **una instancia**, para ver el resultado del solver dibujado: es lo que
  explica esta primera parte;
- **un experimento**, que corre muchas seeds seguidas, analiza si cada
  solucion es optima y arma un resumen grafico: ver
  [Correr experimentos](#correr-experimentos-muchas-instancias) mas abajo.

## La forma corta

```bash
./correr.sh
```

Eso compila todo, genera una instancia y corre el solver. Si estas en VS Code
es lo mismo que apretar **Cmd+Shift+B** (la tarea "Generar y correr" es la
default).

El constructor original (`constructor1`) sigue siendo el predeterminado. Para
elegir otro sin cambiar los parametros del script:

```bash
CONSTRUCTOR=constructor2 ./correr.sh
CONSTRUCTOR=constructor3 ./correr.sh
```

El ejecutable tambien acepta la opcion directamente (sobre los `ships.dat` y
`tides.dat` ya generados):

```bash
./solver/main --constructor constructor1
./solver/main --constructor constructor2
./solver/main --constructor constructor3
./solver/main --list-constructors
```

Los nombres no distinguen mayusculas/minusculas y permiten espacios
exteriores; la salida siempre registra el nombre canonico en minusculas. Un
nombre desconocido termina con un error que enumera los disponibles.

## Con parametros

```bash
./correr.sh <amarras> <barcos> <mareas> <factor> <seed> [barco_min] [barco_max] [periodo_min] [periodo_max]
```

| Parametro   | Default | Que es                                            |
|-------------|---------|---------------------------------------------------|
| `amarras`   | 5       | cantidad de amarras del puerto                    |
| `barcos`    | 20      | cantidad de barcos                                |
| `mareas`    | 15      | cantidad de mareas                                |
| `factor`    | 5       | escala la duracion de cada marea                  |
| `seed`      | 123     | semilla del generador (misma seed = misma instancia) |
| `barco_min` | 5       | tiempo de servicio minimo de un barco             |
| `barco_max` | 24      | tiempo de servicio maximo de un barco             |
| `periodo_min` | sin limite | horas minimas entre el inicio de una marea y el de la siguiente |
| `periodo_max` | sin limite | horas maximas entre el inicio de una marea y el de la siguiente |

Ejemplos:

```bash
./correr.sh 8 50 20 5 7
```

```bash
./correr.sh 8 50 20 5 7 10 40
```

### El periodo entre mareas

Los dos ultimos parametros son opcionales y van juntos. Controlan cada cuanto
pasa una marea, **de inicio a inicio**:

```bash
./correr.sh 5 20 15 5 123 5 24 10 12
```

Eso hace que cada marea empiece entre 10 y 12 horas despues de la anterior.

Sin esos dos valores las mareas se separan como siempre: un hueco al azar de 0
a 9.9 horas entre el fin de una y el inicio de la siguiente. O sea que una
corrida sin ellos da exactamente la misma instancia que antes de que existiera
esta opcion (verificado comparando `tides.dat` byte a byte).

Dos detalles:

- se mide de inicio a inicio, asi que el hueco libre real es el periodo menos
  lo que dura la marea (con `factor` 5, hasta 5 h);
- si una marea durara mas que el periodo sorteado, la siguiente esperaria a
  que termine, para que no se pisen.

## Archivos que se generan

Todos quedan en esta carpeta (la raiz del proyecto) y **se sobrescriben en cada
corrida**:

- `ships.dat` — primera linea = cantidad de amarras, despues `id<TAB>tiempo` por barco
- `tides.dat` — una linea por marea: `id<TAB>inicio<TAB>fin`
- `visualizacion.svg` — el resultado

Si una instancia te interesa guardar, copiala antes de volver a correr:

```bash
mkdir -p instancias/experimento/corrida1 && cp ships.dat tides.dat visualizacion.svg instancias/experimento/corrida1/
```

## Ver el resultado

El solver no abre una ventana (el original en Python usaba matplotlib). Escribe
un SVG que se abre con cualquier navegador:

```bash
open visualizacion.svg
```

Como leer el grafico:

- una fila por amarra (eje Y), el tiempo en el eje X
- una barra por barco, con su ID encima; el color va por tiempo de servicio
  (hasta 5 dorado, hasta 10 naranja, mas que eso rojo)
- bandas celestes verticales = mareas
- barras grises rayadas = tiempo desperdiciado

Por consola solo salen la linea de confirmacion y la lista de barcos de la
instancia, `[(id, tiempo), ...]`.

## Cuando no se puede

Antes, una instancia como `./correr.sh 8 50 20 5 7 10 50` se colgaba para
siempre sin decir nada. Ahora corta y avisa:

```
NO SE PUDO POR FALTA DE MAREAS
  Pediste 8 amarras y el solver quedo en 9.
  No se pudo bajar de 9 a 8 amarras por falta de mareas: para borrar una
  amarra mas hay que mover todos sus barcos a las otras, y esos barcos no
  entran porque cada uno solo puede salir durante una marea.
  Mareas: 20 (la ultima termina en t=162.4)
  Hueco mas grande entre mareas: 9.7
  Tiempo de servicio de los barcos: entre 10 y 49
  --> Ningun barco entra en un hueco entre mareas (el mas corto tarda 10 y el
      hueco mas grande es 9.7). ...

No se escribio visualizacion.svg (si habia uno de antes, quedo intacto).
```

En ese caso **no se escribe el SVG**: queda el de la corrida anterior, para no
perderlo ni dejar un dibujo que no corresponde a lo que pediste.

Codigos de salida:

| Codigo | Que paso                                                      |
|--------|---------------------------------------------------------------|
| 0      | Anduvo: se llego a la cantidad de amarras pedida y se escribio el SVG |
| 2      | No hay solucion: algun barco no entra en ninguna marea        |
| 3      | Hay solucion pero con mas amarras que las pedidas             |

### Como leer el diagnostico

La clave es el **hueco mas grande entre mareas** contra el **barco mas corto**.
Un barco solo puede salir durante una marea, asi que si el hueco mas grande es
menor que el barco mas corto, ningun barco llega a entrar y salir entre dos
mareas: cada uno tiene que esperar la marea siguiente, cada amarra atiende muy
pocos barcos y no se puede bajar la cantidad de amarras.

Para que entren mas barcos por amarra: mas mareas, `factor` mas chico (mareas
mas cortas, asi los huecos son mas grandes) o barcos mas cortos.

### Que NO cambio

El algoritmo quedo igual. El aviso es solo un chequeo en `main.cpp` sobre lo
que devuelve el constructor, mas una funcion `diagnostico_mareas` que mira la
instancia y no toca nada. El constructor y la busqueda local tienen la misma
logica que antes, asi que las instancias que ya andaban dan exactamente el
mismo resultado (verificado comparando los SVG byte a byte).

## Si tarda en arrancar

Lo que tarda es **compilar**, no resolver. Con 50 barcos el solver corre en
~1,4 s; compilar los cinco archivos del solver son ~7 s.

Por eso la compilacion ahora pasa por el `Makefile`: se hace en paralelo y
saltea los archivos que no cambiaron. En la practica:

| Caso                          | Tiempo |
|-------------------------------|--------|
| De cero (`make clean` antes)  | ~5 s   |
| Sin tocar nada                | ~1,5 s |
| Tocaste un solo `.cpp`        | ~2,5 s |

Osea que a partir de la segunda corrida ya casi no esperas.

## Medir tiempos (-O2)

```bash
OPT=1 ./correr.sh 8 50 20 5 7 10 40
```

Compila optimizado en `build/release/` (el debug vive aparte en
`build/debug/`, asi no se pisan y no hay que recompilar al cambiar de modo).
Con esa misma instancia el solver baja de 1,4 s a 0,31 s, que son los numeros
que deberias reportar en la tesis.

## Compilar sin correr

```bash
make -j              # debug
make -j OPT=1        # optimizado
make -j experimentos # el pipeline de experimentos (ver mas abajo)
make clean           # borrar todo y empezar de cero
```

A mano, sin `make`, seria:

```bash
clang++ -std=c++17 -g solver/*.cpp -o solver/main
```

Dos cosas que importan: **`clang++`**, no `clang` (si no, no se enlaza la
libreria estandar de C++), y **`-std=c++17`** como minimo, porque el codigo usa
`std::optional`.

## Registrar un constructor nuevo

La interfaz comun, la configuracion, el registro y el validador estan en
`solver/registro_constructores.hpp`. Para agregar, por ejemplo,
`constructor4`:

1. implementar `Constructor::nombre()` y `Constructor::construir()` en un
   adaptador; el adaptador puede llamar a la firma propia del algoritmo sin
   duplicar su logica;
2. agregar una factory con `registro.registrar("constructor4", factory)` en
   `crear_registro_constructores_estandar()`;
3. incluir sus fuentes en el Makefile.

No hay que modificar `solver/main.cpp`, `instancias/main.cpp` ni
`instancias/experimentador.cpp`. Para pruebas se puede crear un
`RegistroConstructores` local y registrar una factory ficticia, sin estado
global mutable. La configuracion comun admite nombre, semilla, limites de
retrocesos/reinicios/tiempo, modo determinista y nivel de logging; cada
adaptador ignora de forma segura lo que no utiliza.

# Correr experimentos (muchas instancias)

Lo de arriba corre **una** instancia. Esto corre **muchas seeds seguidas**,
analiza si cada solucion es optima y arma un resumen grafico. Es la traduccion
a C++ de la carpeta `instancias/` de la version en Python.

## Compilar

```bash
make -j experimentos
```

No entra en `make` a secas a proposito: `correr.sh` llama a `make` en cada
corrida y no vale la pena pagar esa compilacion para correr una sola
instancia.

## Correr

```bash
./instancias/main <amarras> <barcos> <mareas> <factor> --pruebas <N>
```

| Parametro         | Default  | Que es                                            |
|-------------------|----------|---------------------------------------------------|
| `amarras`         | pregunta | cantidad de amarras del puerto                    |
| `barcos`          | pregunta | cantidad de barcos                                |
| `mareas`          | pregunta | cantidad de mareas                                |
| `factor`          | pregunta | escala la duracion de cada marea                  |
| `duracion_minima` | 5        | tiempo de servicio minimo de un barco             |
| `duracion_maxima` | 24       | tiempo de servicio maximo de un barco             |
| `periodo_minimo`  | sin limite | horas minimas entre el inicio de una marea y el de la siguiente |
| `periodo_maximo`  | sin limite | horas maximas entre el inicio de una marea y el de la siguiente |
| `--pruebas N`     | pregunta | cantidad de seeds a correr (alias `--instancias`) |
| `--mostrar`       | no       | abre el grafico al terminar, ademas de guardarlo  |
| `--constructor NOMBRE` | `constructor1` | constructor registrado que se usa en todas las seeds |
| `--list-constructors` | — | lista los nombres disponibles y termina |

Las seeds van de 1 a N, asi que dos corridas con los mismos parametros dan las
mismas instancias.

Lo que no se pase por linea de comandos se pregunta por consola, asi que esto
tambien anda:

```bash
./instancias/main
```

Las dos duraciones van juntas: o se pasan las dos o ninguna. Ejemplos:

```bash
./instancias/main 4 20 60 1.5 --pruebas 25
```

La misma corrida con cada constructor se selecciona asi:

```bash
./instancias/main 4 20 60 1.5 --pruebas 25 --constructor constructor1
./instancias/main 4 20 60 1.5 --pruebas 25 --constructor constructor2
./instancias/main 4 20 60 1.5 --pruebas 25 --constructor constructor3
```

El archivo de resultados incluye las columnas `constructor`,
`tiempo_constructor`, `tiempo_relocate`, `tiempo_swap` y
`tiempo_resolucion`. La solucion se valida contra la instancia antes de
ejecutar `relocate` o `swap`.

```bash
./instancias/main 4 20 60 1.5 10 40 --pruebas 25 --mostrar
```

El periodo entre mareas (lo mismo que explica
[El periodo entre mareas](#el-periodo-entre-mareas) para el solver) va al
final, tambien de a dos:

```bash
./instancias/main 4 20 60 1.5 5 24 30 36 --pruebas 25
```

Queda guardado en las columnas `periodo_marea_min` y `periodo_marea_max` del
`.dat`, pasa al analisis y aparece en el titulo del grafico. Sin el, esas dos
columnas quedan vacias y el titulo sale igual que siempre.

A diferencia del resto, el periodo **no se pregunta por consola**: es solo por
linea de comandos, justamente para que el modo interactivo quede igual que
antes.

El binario anda desde cualquier carpeta: busca la raiz del proyecto subiendo
desde donde lo llamaste y, si no la encuentra, desde donde esta el ejecutable.
Para forzarla: `TESIS_RAIZ=/ruta/al/proyecto ./instancias/main ...`.

## Las tres etapas y los archivos que quedan

| Etapa            | Archivo                                                             |
|------------------|---------------------------------------------------------------------|
| 1. Experimento   | `instancias/experimento/resultado_<amarras>_<barcos>_<pruebas>.dat` |
| 2. Analisis      | `instancias/analisis/analizado_<amarras>_<barcos>_<pruebas>.dat`    |
| 3. Visualizacion | `instancias/visualizacion/grafico_<amarras>_<barcos>_<pruebas>.svg` |

A diferencia de `ships.dat` y `tides.dat`, estos **no se sobrescriben**: si el
nombre ya existe se le agrega `_2`, `_3`, etc. Los `.dat` son texto separado
por tabulaciones, con encabezado, listos para abrir en una planilla o leer con
`csv.DictReader`.

El `.dat` del experimento guarda, por cada seed, los tiempos y el desperdicio
del constructor, de relocate y de relocate + swap, los tiempos de ejecucion, y
ademas la instancia entera y los tres puertos serializados en JSON. Con eso se
puede reconstruir cualquier corrida sin volver a generarla.

Una seed que falla no corta el experimento: queda la fila con `estado = ERROR`
y el motivo en la columna `error`, y la corrida sigue con la siguiente.

## Que dice el analisis

Por cada seed, la columna `resultado`:

| Valor                | Que significa                                      |
|----------------------|-----------------------------------------------------|
| `OPTIMO_GARANTIZADO` | el Tmax coincide con la cota ajustada a las mareas  |
| `NO_GARANTIZADO`     | el Tmax es mayor que esa cota: puede ser optimo igual, pero no esta demostrado |
| `NO_EVALUABLE`       | no se pudo comparar (ver la columna `observacion`)  |

La cota se ajusta a las mareas antes de comparar: un barco solo puede salir
durante una marea, asi que la cota "cruda" se corre hasta la primera marea en
la que podria terminar. Las columnas `brecha_horas` y `brecha_mareas` dicen
cuanto falta para llegar a esa cota, en horas y en cantidad de mareas.

El caso tipico de `NO_EVALUABLE` es "No se pudo identificar una marea valida":
pasa cuando la cota cae despues de la ultima marea, o sea que faltan mareas
para que la instancia sea comparable. Si aparece seguido, hay que subir la
cantidad de mareas.

## Las cotas

Se elige en una sola linea de `instancias/analizador.cpp`:

```cpp
const std::string COTA_SELECCIONADA = "MAXIMO";
```

| Cota       | Que calcula                                           | Necesita |
|------------|-------------------------------------------------------|----------|
| `PROMEDIO` | la carga promedio por amarra, sin mirar las mareas    | nada     |
| `PACKING`  | el minimo Tmax posible repartiendo la carga, con un MIP | SCIP   |
| `MAREAS`   | cuantas mareas consume como minimo cada barco          | nada (mejora con SCIP) |
| `MAXIMO`   | la mas grande de las tres                              | nada     |

`PACKING` es mas ajustada que `PROMEDIO` pero mas cara: resuelve un modelo de
asignacion con SCIP. Solo devuelve un valor si SCIP **demuestra** optimalidad;
una solucion factible no alcanza para certificar una cota inferior.

### La cota por cantidad de mareas

Un barco solo puede salir durante una marea y una amarra nunca queda vacia (el
siguiente barco entra justo cuando sale el anterior). De ahi sale que cada
barco obliga a avanzar una cantidad minima de mareas, que depende solo de su
tiempo de servicio:

- si el barco dura mas que la marea mas larga, consume **al menos una**;
- si dura mas que el tramo mas largo que cubren dos mareas seguidas (del
  inicio de una al final de la siguiente), consume **al menos dos**; y asi.

Entonces, si los barcos de una amarra suman `A` mareas, su ultimo barco sale en
la marea numero `A` o despues, o sea no antes de que esa marea empiece. Se
reparten los barcos entre las amarras para minimizar ese maximo (el mismo
packing de siempre, pero con pesos enteros) y el indice que sale se traduce a
horas.

Ejemplo: 50 barcos y 5 amarras, con todos los barcos consumiendo una marea, dan
10 mareas por amarra, asi que el Tmax no puede ser menor que el inicio de la
marea 10. Con 51 barcos, 11 mareas.

Mide en mareas y no en horas, asi que es **incomparable** con las otras dos: a
veces es mucho mejor y a veces peor. Por eso conviene `MAXIMO`, que se queda
con la mas grande y siempre es valida porque todas lo son.

Donde mas rinde es con mareas regulares y espaciadas: con el periodo de 30 a
36 h del ejemplo de mas arriba, sube la cota de 58 a 129.8 h y pasa las
instancias de `NO_GARANTIZADO` a `OPTIMO_GARANTIZADO`, o sea que demuestra que
la solucion del solver era optima. Con mareas largas (factor grande) los barcos
entran y salen dentro de la misma marea, no consumen ninguna y la cota no
aporta nada.

Lo que necesita para ser valida, y que hoy el modelo cumple: que las amarras no
puedan quedar vacias, que el primer barco entre en t = 0 y que toda salida caiga
dentro de una marea. Las mareas que se tocan se fusionan antes de contar, que si
no se subestima cuanto dura una marea y la cota se podria pasar del optimo.

El `Makefile` busca SCIP solo en `/opt/scip`. Si esta en otro lado:

```bash
make -j experimentos SCIP=/ruta/a/scip
```

Sin SCIP todo compila igual y `PROMEDIO` anda normalmente; lo unico que cambia
es que `PACKING` no puede calcular nada y las filas salen `NO_EVALUABLE` con el
motivo en `observacion`.

## El grafico

Son cuatro paneles en un SVG: la torta con la calidad de las soluciones, el
histograma de la diferencia horaria contra la cota, las barras de la diferencia
en cantidad de mareas y el histograma de los tiempos de ejecucion.

```bash
open instancias/visualizacion/grafico_4_20_25.svg
```

Con `--mostrar` se abre solo al terminar.

## Ojo con los periodos cortos: el solver se puede colgar

Con mareas muy regulares y un periodo parecido a lo que tardan los barcos, la
busqueda local entra en un bucle infinito y la corrida se queda ahi para
siempre. Medido con `4 16 40 1.5`, 8 seeds, barcos de 5 a 24 h:

| Mareas                  | Terminan | Se cuelgan |
|-------------------------|----------|------------|
| sin periodo (como antes)| 8/8      | 0/8        |
| periodo 10 a 12 h       | 4/8      | 4/8        |
| periodo 30 a 36 h       | 8/8      | 0/8        |

**No es culpa del periodo**: es un problema que ya estaba en el algoritmo y que
las mareas regulares destapan, porque hacen que muchas amarras terminen justo
en el mismo instante. La version en Python se cuelga con la misma instancia.

El motivo exacto: la busqueda local compara la solucion actual contra la que
quedaria despues de un movimiento, y suma el desperdicio de dos maneras
distintas (`evaluar_solucion` usa la suma compensada que replica el `sum()` de
Python, y `evaluar_reemplazos` usa el `+=` ingenuo del original). Cuando todos
los tiempos empatan, el desempate queda en el desperdicio y esas dos sumas
difieren en el ultimo bit: el movimiento parece una mejora, se aplica, el
desperdicio se recalcula y vuelve al valor de antes. Y asi para siempre.

Mientras no se arregle, conviene usar periodos comodos respecto de la duracion
de los barcos (por ejemplo 30 a 36 h con barcos de 5 a 24 h).

## Que cambio respecto de la version en Python

El algoritmo y las cuentas son los mismos (verificado comparando los numeros
contra los modulos de Python). Lo que cambia es el entorno:

- el grafico sale en **SVG** y no en PNG, porque C++ no tiene matplotlib; es el
  mismo criterio que ya usaba `solver/visualizacion.cpp`;
- la cota de packing usa la **API de C de SCIP** en vez de `pyscipopt`, que es
  la misma libreria por debajo;
- no hace falta `pip install` de nada: alcanza con `make`.
