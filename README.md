# Asignación de barcos a amarras con restricciones de mareas

Proyecto individual de optimización combinatoria para planificar la atención de barcos en un puerto. El objetivo es **asignar y ordenar los barcos en una cantidad fija de amarras para minimizar el instante en que termina la última atención**, respetando que cada barco solo puede salir durante una ventana de marea.

El repositorio reúne el análisis del problema, tres heurísticas constructivas, una búsqueda local común, cotas inferiores para evaluar las soluciones y un sistema reproducible de experimentos. La implementación principal está en **C++17**; la versión en Python documenta la primera etapa del desarrollo.

## El problema

Cada barco tiene un tiempo de servicio conocido y debe ocupar exactamente una amarra. Todos los barcos están disponibles desde el inicio. El primero de cada amarra puede comenzar en `t = 0`; los siguientes ingresan cuando sale el barco anterior, sin tiempo de transición. Una vez completado su servicio, un barco permanece en la amarra hasta el primer instante de marea que permita su salida.

Si `a[i]` es el tiempo de servicio del barco `i`, `U` es la unión de las ventanas de marea y `sig(t)` es el primer instante de `U` no anterior a `t`, la terminación de una secuencia de barcos en una amarra se calcula así:

```text
C[0] = 0
C[r] = sig(C[r-1] + a[i])     para el barco i en la posición r
Tmax = máximo de los tiempos de terminación de todas las amarras
```

Si no queda ninguna oportunidad de salida dentro de las mareas disponibles, la secuencia no es factible. Por ejemplo, si un barco empieza en `t = 0`, necesita 7 horas y la próxima ventana habilitada empieza en `t = 10`, termina su servicio a las 7 pero desocupa la amarra a las 10. Esas 3 horas de espera son **desperdicio**; se usan como criterio auxiliar, mientras que el objetivo principal es minimizar `Tmax`.

El modelo estudia amarras equivalentes, servicios continuos, barcos disponibles desde el inicio y ventanas de marea conocidas. No incluye arribos individuales, diferencias entre amarras, incertidumbre ni límites compartidos de movimientos portuarios por ventana.

## Complejidad: ¿qué significa que sea NP-completo?

La afirmación formal se refiere a la **versión de decisión** del problema: dado un plazo `C`, ¿existe una asignación y un orden de los barcos que respeten las mareas y permitan que todos salgan antes de `C`?

- **Está en NP:** una asignación y el orden de los barcos en cada amarra constituyen un certificado. Se pueden calcular sus salidas más tempranas y comprobar el plazo en tiempo polinomial.
- **Es NP-difícil incluso con una sola amarra y dos ventanas:** el informe demuestra una reducción desde *Partición*. Para números que suman `2B`, se crean barcos con esas duraciones, dos ventanas `[0, B]` y `[3B, 4B]`, y un barco «puente» de duración `2B`. El puente debe atravesar el intervalo sin marea y obliga a colocar los demás barcos en dos grupos de carga `B`. Por eso existe un cronograma factible si y solo si existe la partición buscada.
- **La dificultad persiste con mareas regulares:** una reducción desde *3-Partición* prueba NP-completitud en sentido fuerte para el caso de una amarra con ventanas regulares de ancho positivo.

Por lo tanto, la versión de decisión es **NP-completa** y el problema de encontrar el menor `Tmax` es **NP-difícil**. Esto no significa que cada instancia sea difícil ni que no existan algoritmos exactos: el análisis incluye programación dinámica exponencial para una amarra, un algoritmo pseudopolinomial para dos ventanas con duraciones enteras y casos particulares de mareas instantáneas regulares resolubles en tiempo polinomial. Sí explica por qué este proyecto utiliza heurísticas para abordar conjuntos amplios de instancias sin prometer optimalidad en todos los casos.

## Método implementado

El proceso tiene dos etapas. Primero se construye una solución; después se aplica la misma búsqueda local, independientemente del constructor elegido. Cada solución inicial pasa por un verificador independiente antes de ser mejorada o incluida en las métricas de calidad.

| Constructor | Estrategia | Rasgo principal |
| --- | --- | --- |
| `constructor1` | Parte de una amarra por barco y elimina amarras mediante reinserciones factibles, priorizando el desperdicio. | Es el constructor predeterminado y puede producir un balance inicial desigual. |
| `constructor2` | También reduce amarras, pero evalúa las inserciones y eliminaciones según el balance lexicográfico de los tiempos de terminación. | Orienta la construcción hacia el objetivo `Tmax`. |
| `constructor3` | Asigna directamente sobre la cantidad objetivo de amarras y retrocede cuando una decisión bloquea la continuación. | Explora alternativas con un límite de retrocesos configurable en la implementación. |

La **búsqueda local** se concentra en las amarras que determinan el `Tmax`. Prueba primero movimientos `relocate` (mover un barco a otra amarra) y, cuando ya no encuentra mejoras de ese tipo, movimientos `swap` (intercambiar barcos entre amarras). Solo acepta movimientos factibles que mejoran estrictamente la evaluación lexicográfica: primero los tiempos de terminación, de mayor a menor, y luego el desperdicio total. El sistema experimental registra la solución construida, la obtenida tras `relocate` y la final tras `relocate` y `swap`.

### Cotas inferiores y certificación

Para saber cuánto margen de mejora queda, el análisis calcula tres referencias inferiores:

1. **Carga promedio:** suma de los tiempos de servicio dividida por la cantidad de amarras.
2. **Packing:** mejor distribución posible de las duraciones entre amarras, sin considerar las mareas. Se resuelve con SCIP y solo se usa si el solver certifica el óptimo del modelo auxiliar.
3. **Consumo de mareas:** mínimo avance entre ventanas que imponen las duraciones de los barcos; incorpora información temporal que las dos cotas de carga ignoran.

El análisis ajusta las cotas a los instantes de salida permitidos y utiliza la mayor de las disponibles. Cuando el `Tmax` de una solución factible coincide con esa cota, su **optimalidad queda certificada**. Una brecha positiva solo mide la distancia a una cota inferior: **no prueba que la solución sea subóptima**. SCIP es opcional; sin él, el sistema puede trabajar con las cotas que no lo requieren.

En el archivo analizado, `OPTIMO_GARANTIZADO` indica esa coincidencia certificada, `NO_GARANTIZADO` indica que la cota no alcanza para certificar y `NO_EVALUABLE` señala que faltaron datos suficientes para comparar. Si un constructor no logra armar una solución, ese fracaso por sí solo tampoco demuestra que la instancia sea infactible.

## Resultados experimentales

El estudio final cubrió cinco familias de experimentos: cantidad de barcos, cantidad de amarras, frecuencia de las mareas, irregularidad de las mareas y heterogeneidad de los tiempos de servicio. Se evaluaron **24 configuraciones**, con **200 semillas** y **tres constructores** por configuración: **14.400 ejecuciones** en total.

| Constructor | Soluciones válidas | Exceso inicial medio sobre la cota | Exceso final medio sobre la cota | Óptimos certificados | Tiempo medio de construcción |
| --- | ---: | ---: | ---: | ---: | ---: |
| `constructor1` | 4.800 | 155,55 % | 2,33 % | 2.336 | 2,106 s |
| `constructor2` | 4.782 | 3,49 % | 2,36 % | 2.336 | 0,830 s |
| `constructor3` | 4.793 | 3,51 % | 2,82 % | 2.159 | 0,047 s |

Los porcentajes son promedios de las brechas relativas calculadas **por instancia válida** respecto de la mejor cota inferior ajustada. No son errores medidos contra el óptimo real. La búsqueda local redujo gran parte de la diferencia entre constructores, aunque la calidad inicial siguió importando en algunas configuraciones, especialmente con 100 barcos. El constructor más conveniente depende de la estructura de la instancia y del tiempo disponible.

**Límite observado:** el verificador rechazó 25 ejecuciones porque registraban al menos una salida fuera de marea: 18 de `constructor2` y 7 de `constructor3`. Esas ejecuciones se excluyeron de los promedios de calidad. Los resultados publicados describen las instancias y los rangos estudiados; no constituyen una garantía de factibilidad ni de desempeño para cualquier entrada. Las salidas rechazadas son un punto concreto para depuración futura.

Los datos tabulados y gráficos de las campañas se encuentran en [`Experimentos TD8/`](<Experimentos TD8/>), agrupados por constructor y familia experimental.

## Estructura del repositorio

```text
.
├── Tesis TD8 c++/
│   ├── generator.cpp           # generador de barcos y ventanas de marea
│   ├── solver/                 # modelo, constructores, búsqueda local y SVG de una instancia
│   ├── constructor2/           # construcción por balance lexicográfico
│   ├── constructor3/           # construcción directa con retroceso
│   ├── cota_inferior/          # cotas promedio, packing y mareas
│   ├── instancias/             # experimentos, análisis y gráficos agregados
│   ├── tests/                  # pruebas de componentes
│   ├── Makefile
│   └── correr.sh               # compilación, generación y resolución de una instancia
├── Tesis TD8 python/           # implementación inicial y referencia
└── Experimentos TD8/           # resultados de las campañas experimentales
```

## Requisitos y ejecución

Para la implementación principal se necesita **C++17**, `clang++` y `make`. El script `correr.sh` usa `bash` y `sysctl -n hw.ncpu` para elegir el paralelismo de compilación, por lo que está preparado para macOS. En otros sistemas se pueden ejecutar los comandos manuales indicados abajo. **SCIP** solo es necesario para calcular la cota de *packing*; el solver heurístico y las demás cotas no dependen de él.

### Resolver una instancia

Desde la raíz del repositorio, en macOS:

```bash
cd "Tesis TD8 c++"
./correr.sh 5 20 100 5 123
```

Los parámetros son `amarras barcos mareas factor semilla`. Se pueden agregar, en ese orden, `duracion_minima duracion_maxima` y, después, `periodo_minimo periodo_maximo` para controlar las horas entre los **inicios** de ventanas consecutivas. Por ejemplo:

```bash
CONSTRUCTOR=constructor2 ./correr.sh 5 20 100 5 123 5 24 10 12
```

Para compilar y ejecutar sin el script:

```bash
cd "Tesis TD8 c++"          # omitir si ya estás en esa carpeta
make -j4
./generator 5 20 100 5 123 5 24
./solver/main --constructor constructor1
```

El generador escribe `ships.dat` (cantidad de amarras y pares `id/duración`) y `tides.dat` (ternas `id/inicio/fin`). El solver lee esos archivos desde el directorio actual y, si obtiene una solución válida, escribe `visualizacion.svg`. En ese SVG, cada fila representa una amarra, las barras representan barcos y las bandas verticales indican ventanas de marea. **Una nueva corrida sobrescribe** `ships.dat`, `tides.dat` y el SVG de una corrida exitosa; conviene guardar los casos que se quieran conservar.

Para elegir otro método, usar `--constructor constructor2` o `--constructor constructor3`. `./solver/main --list-constructors` muestra los nombres disponibles. La [guía de ejecución](<Tesis TD8 c++/correr.md>) documenta todos los parámetros, el formato de salida y los diagnósticos.

### Reproducir experimentos

```bash
cd "Tesis TD8 c++"          # omitir si ya estás en esa carpeta
make -j4 OPT=1 experimentos
./instancias/main 5 20 100 5 --pruebas 20 --constructor constructor2
```

El pipeline genera las semillas `1` a `N`, ejecuta el constructor y la búsqueda local, valida las soluciones, calcula las cotas y produce tres archivos:

| Etapa | Ruta generada |
| --- | --- |
| Resultados por semilla | `instancias/experimento/resultado_5_20_20.dat` |
| Análisis y certificación | `instancias/analisis/analizado_5_20_20.dat` |
| Gráficos agregados | `instancias/visualizacion/grafico_5_20_20.svg` |

Los `.dat` son archivos de texto tabulados con encabezados. Los resultados conservan la instancia y los estados de la solución serializados para facilitar la reproducción de cada caso. Si ya existe un archivo con el mismo nombre, el pipeline agrega un sufijo en lugar de sobrescribirlo. Para evaluar una ventana periódica, se pueden añadir `duracion_minima duracion_maxima periodo_minimo periodo_maximo` antes de `--pruebas`; `./instancias/main --help` muestra la interfaz completa. Para compilar con SCIP instalado fuera de `/opt/scip`, usar `make -j4 OPT=1 experimentos SCIP=/ruta/a/scip`.

Las pruebas de componentes C++ se ejecutan desde `Tesis TD8 c++/` con `make test`.
