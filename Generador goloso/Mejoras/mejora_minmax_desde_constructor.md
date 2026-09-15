# Ideas para mejorar la solución a partir del constructor

## Idea general

El constructor goloso ya deja cada amarra con una secuencia de barcos bastante buena respecto del desperdicio.

Por eso, en la segunda etapa no conviene reconstruir todo desde cero.

La idea es separar el problema en dos niveles:

1. **Distribución global:** qué barcos pertenecen a cada amarra.
2. **Orden interno:** en qué orden conviene atender los barcos dentro de cada amarra.

El constructor ya resuelve razonablemente bien el segundo nivel.

La etapa siguiente debería concentrarse principalmente en mejorar el primero para minimizar:

```text
Tmax = max(tiempo_total de todas las amarras)
```

---

## Búsqueda local sobre la solución del constructor

La solución del constructor se usa como punto de partida.

Después se aplica una búsqueda local que intenta mover carga desde las amarras más cargadas hacia otras menos cargadas.

Ejemplo:

```text
A1 = 100   <- amarra crítica
A2 = 91
A3 = 65
A4 = 40

Tmax = 100
```

La búsqueda debería intentar movimientos que reduzcan ese `100`.

---

## Movimiento básico: relocate

El primer movimiento a implementar debería ser:

```text
mover un barco de una amarra a otra
```

Principalmente se prueban barcos de la amarra crítica.

Para cada barco:

1. Se simula sacarlo de la amarra origen.
2. Se prueba insertarlo en cada otra amarra.
3. En la amarra destino se prueban todas las posiciones posibles.
4. Se calcula cómo quedarían los tiempos.
5. Se obtiene el nuevo `Tmax`.
6. Se elige el movimiento que más reduzca `Tmax`.

El criterio principal deja de ser el desperdicio.

Ahora se busca:

```text
menor Tmax
```

Y, si dos movimientos producen el mismo `Tmax`, se usa como desempate:

```text
menor desperdicio
```

---

## Aprovechar que las amarras ya están bien ordenadas

Si una amarra tiene una secuencia de barcos casi óptima respecto del desperdicio, no hace falta reordenar todas las amarras después de cada movimiento.

Si se mueve:

```text
B7: A1 -> A4
```

solamente cambian:

```text
A1
A4
```

El resto de las amarras se mantiene exactamente igual.

Por lo tanto, para evaluar el movimiento solamente hace falta recalcular o reajustar las dos amarras afectadas.

Esto permite aprovechar directamente la calidad de la solución construida inicialmente.

---

## Versión rápida

Al mover un barco:

### Amarra origen

Se elimina el barco y se mantiene el orden relativo de los barcos restantes.

### Amarra destino

Se prueba insertar el nuevo barco en todas las posiciones posibles y se elige la mejor.

Esta versión aprovecha fuertemente que el constructor ya dejó buenas secuencias internas y debería ser la primera implementación.

---

## Versión más fuerte

Más adelante, después de un movimiento, se puede permitir una pequeña optimización interna solamente sobre las dos amarras modificadas.

Por ejemplo:

```text
A1 pierde B7
A4 recibe B7
```

Luego se intenta mejorar internamente:

```text
A1
A4
```

sin modificar las demás.

Esto puede encontrar órdenes mejores que simplemente mantener el orden previo.

---

## Evaluación de una solución

El criterio principal debe ser:

```text
Tmax
```

Pero para comparar mejor soluciones empatadas puede usarse el vector de tiempos ordenado de mayor a menor.

Ejemplo:

```text
Solución A:
[100, 100, 70, 50]

Solución B:
[100, 95, 72, 55]
```

Las dos tienen:

```text
Tmax = 100
```

pero la segunda está mejor preparada para seguir mejorando.

Se pueden comparar entonces:

```text
(100, 100, 70, 50)
(100, 95, 72, 55)
```

y elegir lexicográficamente la segunda.

Después del vector de tiempos, el desperdicio puede usarse como desempate final.

---

## Segundo movimiento: swap

Cuando ya no existan movimientos `relocate` que mejoren la solución, se puede probar:

```text
intercambiar un barco de una amarra con un barco de otra
```

Ejemplo:

```text
B7 de A1 <-> B4 de A4
```

Nuevamente, solamente deben recalcularse:

```text
A1
A4
```

Esto permite escapar de situaciones donde mover un único barco no mejora `Tmax`, pero intercambiar dos sí.

---

## Estructura propuesta

```text
FASE 1
Constructor goloso
    ↓
Solución factible
+ poco desperdicio
+ buenas secuencias internas


FASE 2
Búsqueda local para minimizar Tmax
    ↓
Relocate desde amarras críticas
    ↓
Swap si relocate se estanca
    ↓
Solución final
```

---

## Orden recomendado de implementación

1. Crear una consulta para simular mover un barco entre dos amarras sin modificar el puerto.
2. Implementar `relocate`.
3. Probar siempre primero movimientos desde la amarra de mayor `tiempo_total`.
4. Elegir el movimiento que produzca el menor nuevo `Tmax`.
5. Usar desperdicio solamente como desempate.
6. Cuando `relocate` se estanque, agregar `swap`.
7. Más adelante, si hace falta, agregar una pequeña optimización interna sobre las dos amarras afectadas.

La idea principal es aprovechar al máximo la buena estructura interna que ya genera el constructor y usar la segunda fase únicamente para corregir el desequilibrio global entre amarras.
