# Documentación de `objetos.py`

Este documento describe las clases definidas actualmente en `objetos.py`, sus atributos y el funcionamiento de cada método.

Las clases principales son:

- `Barco`
- `Marea`
- `Amarra`
- `Puerto`

---

# 1. Clase `Barco`

La clase `Barco` representa un barco que debe ser asignado a una amarra.

## Constructor

```python
Barco(id, tiempo_servicio)
```

### Atributos

#### `ID`

```python
self.ID
```

Identificador del barco.

Se recibe mediante el parámetro `id` del constructor.

Ejemplo:

```python
barco = Barco(5, 20)

print(barco.ID)
# 5
```

---

#### `tiempo_servicio`

```python
self.tiempo_servicio
```

Cantidad mínima de tiempo que el barco necesita permanecer en una amarra para completar su servicio.

No necesariamente coincide con el tiempo real durante el que terminará ocupando la amarra, porque la salida del barco debe respetar los intervalos de marea disponibles.

Ejemplo:

```python
barco = Barco(5, 20)

print(barco.tiempo_servicio)
# 20
```

## Métodos

Actualmente `Barco` no tiene métodos propios además de su constructor.

---

# 2. Clase `Marea`

La clase `Marea` representa un intervalo de tiempo durante el cual un barco puede salir.

## Constructor

```python
Marea(id, inicio, fin)
```

### Atributos

#### `ID`

```python
self.ID
```

Identificador de la marea.

---

#### `inicio`

```python
self.inicio
```

Momento en el que comienza el intervalo de marea.

---

#### `fin`

```python
self.fin
```

Momento en el que termina el intervalo de marea.

Por lo tanto, una marea representa el intervalo:

```text
[inicio, fin]
```

Por ejemplo:

```python
marea = Marea(1, 10, 20)
```

representa una marea válida desde el tiempo `10` hasta el tiempo `20`.

## Métodos

Actualmente `Marea` no tiene métodos propios además de su constructor.

---

# 3. Clase `Amarra`

La clase `Amarra` representa una amarra del puerto y mantiene el orden de los barcos asignados a ella, junto con todos sus tiempos.

## Constructor

```python
Amarra(id, mareas)
```

Recibe:

- `id`: identificador de la amarra.
- `mareas`: lista de objetos `Marea`.

---

## Atributos

### `ID`

```python
self.ID
```

Identificador de la amarra.

Dentro de `Puerto`, las amarras se numeran desde `1` hasta la cantidad de amarras existentes.

---

### `barcos`

```python
self.barcos
```

Lista de objetos `Barco` colocados en la amarra.

El orden de esta lista representa el orden en el que los barcos son atendidos.

Ejemplo conceptual:

```python
self.barcos = [barco_4, barco_8, barco_2]
```

significa que primero se atiende el barco `4`, luego el `8` y finalmente el `2`.

---

### `tiempo_barco`

```python
self.tiempo_barco
```

Lista que guarda la información temporal de cada barco colocado en la amarra.

Cada posición de `tiempo_barco` corresponde a la misma posición de `barcos`.

El formato de cada elemento es:

```python
[
    id_barco,
    tiempo_en_amarra,
    tiempo_perdido,
    hora_entrada
]
```

Es decir:

| Posición | Valor | Significado |
|---|---|---|
| `0` | `id_barco` | ID del barco |
| `1` | `tiempo_en_amarra` | Tiempo real que permanece ocupando la amarra |
| `2` | `tiempo_perdido` | Tiempo adicional causado por tener que esperar una marea válida |
| `3` | `hora_entrada` | Momento en el que el barco entra a la amarra |

### Ejemplo

```python
[8, 25, 5, 40]
```

significa:

- barco: `8`
- entró en el instante `40`
- ocupó la amarra durante `25`
- de esos `25`, `5` fueron tiempo desperdiciado

Por lo tanto, salió en:

```text
40 + 25 = 65
```

---

### `tiempo_total`

```python
self.tiempo_total
```

Momento en el que sale el último barco de la amarra.

Aunque el nombre sea `tiempo_total`, en la implementación funciona como el instante temporal final de la secuencia de barcos.

Si no hay barcos:

```python
self.tiempo_total = 0
```

---

### `tiempo_desperdiciado`

```python
self.tiempo_desperdiciado
```

Suma del tiempo desperdiciado por todos los barcos de la amarra.

El desperdicio aparece cuando un barco completa su `tiempo_servicio`, pero todavía no puede salir porque ese instante no pertenece a ninguna marea.

En ese caso debe esperar hasta el inicio de la próxima marea.

Conceptualmente:

```text
tiempo_desperdiciado_del_barco
=
momento_real_de_salida
-
momento_mínimo_de_salida
```

---

### `mareas`

```python
self.mareas
```

Lista simplificada de las mareas disponibles.

Tiene el formato:

```python
[
    [inicio_1, fin_1],
    [inicio_2, fin_2],
    ...
]
```

No guarda los objetos `Marea` completos.

Se construye mediante `setear_mareas()`.

---

# Métodos de `Amarra`

## `setear_mareas(mareas)`

```python
def setear_mareas(self, mareas)
```

### Objetivo

Transformar una lista de objetos `Marea` en una lista más simple de intervalos.

### Entrada

```python
mareas
```

Lista de objetos `Marea`.

### Retorno

Lista con este formato:

```python
[
    [marea.inicio, marea.fin],
    ...
]
```

### Ejemplo

Si las mareas son:

```python
Marea(1, 10, 20)
Marea(2, 40, 60)
```

el atributo interno queda:

```python
[
    [10, 20],
    [40, 60]
]
```

---

## `barco_entra(barco)`

```python
def barco_entra(self, barco)
```

### Objetivo

Consultar si un barco podría ser agregado al final de la amarra.

Este método **no modifica la amarra**.

Internamente llama a:

```python
self.calcular_entrada(barco)
```

Como no pasa una posición, `calcular_entrada()` intenta colocar el barco al final.

### Retorno

```python
True
```

si existe una forma válida de agregar el barco y todos los barcos pueden terminar saliendo en alguna marea.

```python
False
```

si no es posible.

### Ejemplo

```python
if amarra.barco_entra(barco):
    print("El barco puede entrar")
```

---

## `barco_sale(barco)`

```python
def barco_sale(self, barco)
```

### Objetivo

Consultar si un barco se encuentra actualmente dentro de la amarra.

Este método **no modifica la amarra**.

Compara los barcos por su `ID`.

### Retorno

- `True`: el barco está en la amarra.
- `False`: el barco no está en la amarra.

### Ejemplo

```python
if amarra.barco_sale(barco):
    print("El barco está en esta amarra")
```

---

## `calcular_entrada(barco, pos=None)`

```python
def calcular_entrada(self, barco, pos=None)
```

### Objetivo

Simular cómo quedarían los tiempos de la amarra si se insertara un barco en una determinada posición.

**No modifica ningún atributo de la amarra.**

Este es uno de los métodos centrales de la clase.

### Parámetros

#### `barco`

Objeto `Barco` que se quiere insertar.

#### `pos`

Posición en la que se quiere insertar.

Por defecto:

```python
pos = len(self.barcos)
```

por lo que el barco se agrega al final.

Ejemplos:

```python
amarra.calcular_entrada(barco)
```

simula agregarlo al final.

```python
amarra.calcular_entrada(barco, 0)
```

simula agregarlo primero.

```python
amarra.calcular_entrada(barco, 2)
```

simula insertarlo en la posición `2`.

### Posiciones válidas

```text
0 <= pos <= len(self.barcos)
```

Si la posición no es válida, devuelve:

```python
None
```

### Funcionamiento

El método conserva sin recalcular todos los barcos anteriores a `pos`.

Después:

1. determina el instante desde el cual debe empezar a recalcular;
2. coloca primero el nuevo barco;
3. después recalcula todos los barcos que quedaron desplazados;
4. para cada barco calcula su momento mínimo posible de salida;
5. busca la primera marea que permita esa salida;
6. calcula el desperdicio producido por esperar esa marea;
7. actualiza la simulación y continúa con el siguiente barco.

Para cada barco se calcula primero:

```python
tiempo_min = b.tiempo_servicio + tiempo_total
```

`tiempo_min` es el primer instante en el que el barco habría completado su servicio.

Después se busca una marea:

- si `tiempo_min` cae dentro de una marea, puede salir exactamente allí;
- si está antes del comienzo de la próxima marea, espera hasta ese comienzo;
- si ya no existe ninguna marea disponible, toda la inserción se considera imposible.

### Retorno exitoso

```python
(
    tiempo_total,
    tiempo_desperdiciado,
    tiempo_barco
)
```

donde:

- `tiempo_total`: instante de salida del último barco después de la inserción;
- `tiempo_desperdiciado`: desperdicio total de toda la amarra;
- `tiempo_barco`: nueva lista completa con la información temporal de los barcos.

### Retorno imposible

```python
None
```

Esto puede ocurrir si:

- `pos` es inválida;
- el nuevo orden provoca que algún barco ya no tenga una marea en la cual salir.

### Importante

Aunque se recalculen tiempos, la amarra real queda intacta.

Por eso este método sirve para evaluar una alternativa antes de decidir si aplicarla.

---

## `calcular_salida(barco)`

```python
def calcular_salida(self, barco)
```

### Objetivo

Simular cómo quedarían los barcos y los tiempos si se sacara un determinado barco de la amarra.

**No modifica ningún atributo de la amarra.**

### Parámetro

```python
barco
```

Objeto `Barco` que se quiere sacar.

La búsqueda se realiza utilizando su `ID`.

### Funcionamiento

Primero comprueba:

```python
self.barco_sale(barco)
```

Si el barco no está en la amarra:

```python
return None
```

Después busca su posición.

Los barcos anteriores al eliminado se mantienen tal como estaban y sus tiempos no se recalculan.

Solo se vuelven a calcular los barcos que estaban después del eliminado.

Esto evita realizar cálculos innecesarios.

### Retorno

```python
(
    barcos,
    tiempo_total,
    tiempo_desperdiciado,
    tiempo_barco
)
```

#### `barcos`

Nueva lista de objetos `Barco`, pero sin el barco eliminado.

#### `tiempo_total`

Nuevo instante de salida del último barco.

#### `tiempo_desperdiciado`

Nuevo desperdicio total de la amarra.

#### `tiempo_barco`

Nueva lista con la información temporal de cada barco.

### Retorno `None`

Devuelve:

```python
None
```

si:

- el barco no estaba en la amarra;
- al recalcular la secuencia restante, algún barco no puede salir en ninguna marea disponible.

---

## `borrar_barco(barco)`

```python
def borrar_barco(self, barco)
```

### Objetivo

Eliminar efectivamente un barco de la amarra.

A diferencia de `calcular_salida()`, este método **sí modifica el objeto**.

### Funcionamiento

Primero ejecuta:

```python
resultado = self.calcular_salida(barco)
```

Si la simulación no es válida:

```python
return False
```

Si es válida, reemplaza:

```python
self.barcos
self.tiempo_total
self.tiempo_desperdiciado
self.tiempo_barco
```

por los valores calculados.

### Retorno

- `True`: el barco fue eliminado correctamente.
- `False`: no se pudo eliminar.

### Ejemplo

```python
exito = amarra.borrar_barco(barco)

if exito:
    print("Barco eliminado")
```

---

## `agregar_barco(barco, pos=None)`

```python
def agregar_barco(self, barco, pos=None)
```

### Objetivo

Agregar efectivamente un barco a la amarra.

A diferencia de `calcular_entrada()`, este método **sí modifica el objeto**.

### Parámetros

#### `barco`

Objeto `Barco` que se quiere agregar.

#### `pos`

Posición de inserción.

Si no se especifica:

```python
pos = len(self.barcos)
```

por lo que se agrega al final.

### Funcionamiento

Primero simula la inserción:

```python
tiempos = self.calcular_entrada(barco, pos)
```

Si la simulación devuelve `None`:

```python
return False
```

Si es válida:

1. inserta el barco:

```python
self.barcos.insert(pos, barco)
```

2. actualiza:

```python
self.tiempo_total
self.tiempo_desperdiciado
self.tiempo_barco
```

### Retorno

- `True`: barco agregado correctamente.
- `False`: la inserción no era posible.

### Ejemplo

```python
amarra.agregar_barco(barco, 2)
```

inserta el barco en la posición `2` si la secuencia resultante es válida.

---

# 4. Clase `Puerto`

La clase `Puerto` agrupa el estado general del problema.

Contiene:

- todas las mareas;
- todas las amarras;
- todos los barcos;
- información sobre barcos colocados;
- información sobre las amarras de menor y mayor coste.

## Constructor

```python
Puerto(cantidad_amarras, barcos, mareas)
```

### Parámetros

#### `cantidad_amarras`

Cantidad inicial de amarras que debe crear el puerto.

#### `barcos`

Lista con formato:

```python
[
    [id_barco, tiempo_servicio],
    ...
]
```

o cualquier estructura iterable equivalente que permita:

```python
for id_barco, tiempo_servicio in barcos:
```

#### `mareas`

Lista con formato:

```python
[
    [id_marea, inicio, fin],
    ...
]
```

---

# Atributos de `Puerto`

## `mareas`

```python
self.mareas
```

Lista de objetos `Marea`.

Se crea a partir de los datos recibidos en el constructor mediante:

```python
self.settear_mareas(mareas)
```

---

## `amarras`

```python
self.amarras
```

Lista de objetos `Amarra`.

Los IDs se mantienen consecutivos:

```text
1, 2, 3, ..., cantidad_amarras
```

---

## `barcos`

```python
self.barcos
```

Lista de **todos los objetos `Barco` del problema**.

No representa únicamente los barcos colocados.

Que un barco esté o no colocado se determina mirando las amarras y mediante los contadores del puerto.

---

## `amarra_de_menor_coste`

```python
self.amarra_de_menor_coste
```

Tupla de dos objetos `Amarra`:

```python
(
    amarra_con_menor_tiempo_total,
    amarra_con_menor_tiempo_desperdiciado
)
```

La primera amarra minimiza:

```python
amarra.tiempo_total
```

La segunda minimiza:

```python
amarra.tiempo_desperdiciado
```

Pueden ser la misma amarra o dos distintas.

Si no existen amarras:

```python
(None, None)
```

### Ejemplo

```python
menor_total = puerto.amarra_de_menor_coste[0]
menor_desperdicio = puerto.amarra_de_menor_coste[1]

print(menor_total.ID)
print(menor_desperdicio.ID)
```

---

## `amarra_de_mayor_coste`

```python
self.amarra_de_mayor_coste
```

Tupla de dos objetos `Amarra`:

```python
(
    amarra_con_mayor_tiempo_total,
    amarra_con_mayor_tiempo_desperdiciado
)
```

Si no existen amarras:

```python
(None, None)
```

---

## `cantidad_barcos_colocados`

```python
self.cantidad_barcos_colocados
```

Cantidad de barcos que actualmente se encuentran asignados a alguna amarra.

Inicialmente:

```python
0
```

Se modifica cuando se agregan o eliminan barcos mediante los métodos de `Puerto`.

---

## `cantidad_barcos_no_colocados`

```python
self.cantidad_barcos_no_colocados
```

Cantidad de barcos que actualmente no están asignados a ninguna amarra.

Inicialmente:

```python
len(self.barcos)
```

---

# Métodos de `Puerto`

## `settear_mareas(mareas)`

```python
def settear_mareas(self, mareas)
```

### Objetivo

Crear los objetos `Marea` del puerto a partir de los datos de entrada.

### Entrada esperada

```python
[
    [id_marea, inicio, fin],
    ...
]
```

### Funcionamiento

Para cada elemento crea:

```python
Marea(id_marea, inicio, fin)
```

y lo agrega a:

```python
self.mareas
```

### Retorno

No devuelve ningún valor.

---

## `settear_amarras(cantidad_amarras)`

```python
def settear_amarras(self, cantidad_amarras)
```

### Objetivo

Crear todas las amarras iniciales del puerto.

### Funcionamiento

Crea:

```python
Amarra(1, self.mareas)
Amarra(2, self.mareas)
...
```

hasta alcanzar `cantidad_amarras`.

Después llama:

```python
self.actualizar_costes_amarras()
```

para actualizar las referencias de menor y mayor coste.

### Retorno

No devuelve ningún valor.

---

## `settear_barcos(barcos)`

```python
def settear_barcos(self, barcos)
```

### Objetivo

Crear los objetos `Barco` a partir de los datos de entrada.

### Entrada esperada

```python
[
    [id_barco, tiempo_servicio],
    ...
]
```

### Funcionamiento

Por cada entrada crea:

```python
Barco(id_barco, tiempo_servicio)
```

Después inicializa:

```python
self.cantidad_barcos_colocados = 0
self.cantidad_barcos_no_colocados = len(self.barcos)
```

### Retorno

No devuelve ningún valor.

---

## `actualizar_costes_amarras()`

```python
def actualizar_costes_amarras(self)
```

### Objetivo

Actualizar qué amarras tienen:

- menor `tiempo_total`;
- menor `tiempo_desperdiciado`;
- mayor `tiempo_total`;
- mayor `tiempo_desperdiciado`.

### Resultado

Actualiza:

```python
self.amarra_de_menor_coste
self.amarra_de_mayor_coste
```

### Caso sin amarras

Si:

```python
len(self.amarras) == 0
```

entonces deja:

```python
self.amarra_de_menor_coste = (None, None)
self.amarra_de_mayor_coste = (None, None)
```

### Retorno

No devuelve ningún valor.

### Cuándo se utiliza actualmente

El propio `Puerto` lo llama después de operaciones que pueden cambiar sus costes:

- creación de amarras;
- agregado de una amarra;
- borrado de una amarra;
- agregado de un barco;
- borrado de un barco.

---

## `agregar_amarra()`

```python
def agregar_amarra(self)
```

### Objetivo

Crear una nueva amarra vacía.

### ID asignado

```python
id = len(self.amarras) + 1
```

Por lo tanto, si existen 5 amarras, la nueva tendrá:

```text
ID = 6
```

### Funcionamiento

Crea:

```python
Amarra(id, self.mareas)
```

la agrega a:

```python
self.amarras
```

y finalmente actualiza los costes.

### Retorno

Actualmente no devuelve ningún valor.

---

## `borrar_amarra(amarra)`

```python
def borrar_amarra(self, amarra)
```

### Objetivo

Eliminar una amarra completa del puerto.

### Parámetro

```python
amarra
```

Debe ser un objeto `Amarra` perteneciente a:

```python
self.amarras
```

### Si la amarra no pertenece al puerto

Devuelve:

```python
None
```

### Funcionamiento

Antes de eliminarla copia sus barcos:

```python
barcos = amarra.barcos.copy()
```

Después elimina la amarra.

Luego renumera todas las amarras restantes para que sus IDs vuelvan a ser consecutivos:

```text
1, 2, 3, ..., len(self.amarras)
```

También recalcula:

```python
self.cantidad_barcos_colocados
self.cantidad_barcos_no_colocados
```

y actualiza los costes de las amarras.

### Retorno

Devuelve:

```python
barcos
```

es decir, la lista de objetos `Barco` que estaban dentro de la amarra eliminada.

Esto permite recuperar esos barcos para posteriormente intentar reubicarlos.

### Ejemplo

```python
barcos_a_reubicar = puerto.borrar_amarra(amarra)

if barcos_a_reubicar is not None:
    for barco in barcos_a_reubicar:
        print(barco.ID)
```

---

## `consulta_agregar_barco(amarra, barco, pos=None)`

```python
def consulta_agregar_barco(self, amarra, barco, pos=None)
```

### Objetivo

Consultar cómo quedarían los tiempos de una amarra si se agregara un barco.

**No modifica el puerto ni la amarra.**

### Parámetros

- `amarra`: objeto `Amarra` sobre el cual se quiere consultar.
- `barco`: objeto `Barco` que se quiere agregar.
- `pos`: posición en la que se quiere insertar. Por defecto se coloca al final.

### Funcionamiento

Primero comprueba que la amarra pertenezca al puerto.

Después llama:

```python
amarra.calcular_entrada(barco, pos)
```

### Retorno

Si la operación es válida:

```python
(
    tiempo_total,
    tiempo_desperdiciado
)
```

Estos son los valores que tendría **esa amarra** después de agregar el barco.

### Retorno `None`

Devuelve `None` si:

- la amarra no pertenece al puerto;
- la inserción no es posible.

### Importante

En la versión actual del código, este método solamente devuelve los tiempos proyectados de la amarra consultada.

No devuelve cómo quedarían proyectados `amarra_de_menor_coste` y `amarra_de_mayor_coste`.

---

## `consulta_borrar_barco(amarra, barco)`

```python
def consulta_borrar_barco(self, amarra, barco)
```

### Objetivo

Consultar cómo quedarían los tiempos de una amarra si se eliminara un barco.

**No modifica el puerto ni la amarra.**

### Funcionamiento

Primero verifica que `amarra` pertenezca al puerto.

Después ejecuta:

```python
amarra.calcular_salida(barco)
```

### Retorno

Si la operación es válida:

```python
(
    tiempo_total,
    tiempo_desperdiciado
)
```

representando cómo quedaría esa amarra luego del borrado.

### Retorno `None`

Devuelve `None` si:

- la amarra no pertenece al puerto;
- el barco no está en esa amarra;
- la operación simulada no es válida.

### Importante

En la versión actual, tampoco calcula cómo cambiarían de forma simulada las tuplas:

```python
amarra_de_menor_coste
amarra_de_mayor_coste
```

---

## `agregar_barco(amarra, barco, pos=None)`

```python
def agregar_barco(self, amarra, barco, pos=None)
```

### Objetivo

Agregar efectivamente un barco a una amarra y mantener actualizado el estado general del puerto.

### Parámetros

- `amarra`: amarra en la que se quiere insertar.
- `barco`: barco que se quiere insertar.
- `pos`: posición dentro de la amarra. Si es `None`, se agrega al final.

### Funcionamiento

Primero comprueba:

```python
amarra in self.amarras
```

Después delega la operación a:

```python
amarra.agregar_barco(barco, pos)
```

Si tiene éxito actualiza:

```python
self.cantidad_barcos_colocados += 1
self.cantidad_barcos_no_colocados -= 1
```

y vuelve a calcular:

```python
self.amarra_de_menor_coste
self.amarra_de_mayor_coste
```

mediante:

```python
self.actualizar_costes_amarras()
```

### Retorno

- `True`: barco agregado correctamente.
- `False`: no pudo agregarse.

### Ejemplo

```python
puerto.agregar_barco(
    puerto.amarras[0],
    puerto.barcos[5],
    2
)
```

intenta colocar el barco `puerto.barcos[5]` en la posición `2` de la primera amarra.

---

## `borrar_barco(amarra, barco)`

```python
def borrar_barco(self, amarra, barco)
```

### Objetivo

Eliminar efectivamente un barco de una amarra y mantener actualizado el estado general del puerto.

### Funcionamiento

Primero verifica que la amarra pertenezca al puerto.

Después llama:

```python
amarra.borrar_barco(barco)
```

Si el borrado es exitoso:

```python
self.cantidad_barcos_colocados -= 1
self.cantidad_barcos_no_colocados += 1
```

y actualiza los costes:

```python
self.actualizar_costes_amarras()
```

### Retorno

- `True`: barco eliminado correctamente.
- `False`: no se pudo eliminar.

---

# 5. Diferencia entre métodos de consulta y métodos que modifican el estado

Esta separación es importante en el diseño actual.

## En `Amarra`

### Solo consultan / simulan

```python
barco_entra()
barco_sale()
calcular_entrada()
calcular_salida()
```

No deben cambiar los atributos de la amarra.

### Modifican realmente la amarra

```python
agregar_barco()
borrar_barco()
```

---

## En `Puerto`

### Solo consultan / simulan

```python
consulta_agregar_barco()
consulta_borrar_barco()
```

### Modifican realmente el puerto

```python
agregar_amarra()
borrar_amarra()
agregar_barco()
borrar_barco()
```

---

# 6. Relación entre los objetos

La estructura general es:

```text
Puerto
│
├── mareas  ──────────> objetos Marea
│
├── barcos  ──────────> objetos Barco
│
└── amarras ──────────> objetos Amarra
                         │
                         ├── barcos
                         │    └── referencias a objetos Barco
                         │
                         ├── tiempo_barco
                         ├── tiempo_total
                         ├── tiempo_desperdiciado
                         │
                         └── mareas
                              └── [inicio, fin]
```

El `Puerto` es el objeto que mantiene la visión global del problema.

Cada `Amarra` se encarga de calcular internamente los tiempos de su propia secuencia de barcos.

---

# 7. Flujo típico de uso

Un ejemplo general sería:

```python
puerto = Puerto(
    cantidad_amarras,
    barcos,
    mareas
)
```

Elegir un barco y una amarra:

```python
barco = puerto.barcos[0]
amarra = puerto.amarras[0]
```

Primero consultar:

```python
resultado = puerto.consulta_agregar_barco(
    amarra,
    barco,
    0
)
```

Si existe una solución:

```python
if resultado is not None:
    tiempo_total, desperdicio = resultado
```

y después aplicar realmente el cambio:

```python
puerto.agregar_barco(
    amarra,
    barco,
    0
)
```

Después de esto quedan actualizados automáticamente:

```python
amarra.barcos
amarra.tiempo_barco
amarra.tiempo_total
amarra.tiempo_desperdiciado

puerto.cantidad_barcos_colocados
puerto.cantidad_barcos_no_colocados
puerto.amarra_de_menor_coste
puerto.amarra_de_mayor_coste
```

---

# 8. Resumen rápido

| Clase | Responsabilidad |
|---|---|
| `Barco` | Guarda el ID y el tiempo de servicio de un barco |
| `Marea` | Guarda un intervalo válido de salida |
| `Amarra` | Mantiene una secuencia de barcos y calcula sus tiempos |
| `Puerto` | Administra todas las amarras, barcos, mareas y estadísticas globales |

La lógica temporal principal se encuentra en:

```python
Amarra.calcular_entrada()
Amarra.calcular_salida()
```

Mientras que `Puerto` funciona como capa superior para realizar las operaciones y mantener actualizados los valores globales.
