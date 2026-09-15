# Constructor goloso por reducción de amarras

## `constructor_reduccion_amarras`

Es la función principal.

La idea es:

1. Crear inicialmente una amarra por cada barco.
2. Colocar un barco en cada amarra.
3. Ir eliminando amarras de a una hasta llegar a la cantidad objetivo.
4. Cada vez que se elimina una amarra, reubicar sus barcos en las restantes.

En cada paso se intenta mantener el menor desperdicio posible.

---

## `seleccionar_amarra_a_borrar`

Decide qué amarra conviene eliminar.

Para cada amarra candidata:

1. Hace una copia del puerto.
2. Simula borrar esa amarra.
3. Intenta reubicar todos sus barcos.
4. Calcula el desperdicio total del puerto resultante.

Se elige la amarra cuya eliminación deje el menor desperdicio total.

Si una amarra no puede eliminarse porque alguno de sus barcos no puede ser reubicado, esa candidata se descarta.

---

## `asignacion_de_barcos`

Se encarga de reubicar los barcos de una amarra eliminada.

No los coloca simplemente en el orden recibido.

Para cada barco calcula sus mejores alternativas y usa el criterio de **regret**:

```text
regret = segunda mejor opción - mejor opción
```

Se coloca primero el barco con mayor regret, porque es el que más pierde si no obtiene su mejor alternativa.

Si un barco tiene una única alternativa posible, recibe prioridad máxima.

Después de colocar un barco, se recalculan las alternativas de los restantes.

---

## `alternativas_para_barco`

Busca todas las formas posibles de insertar un barco.

Para cada amarra prueba todas las posiciones:

```text
amarra 1 -> posición 0, 1, 2, ...
amarra 2 -> posición 0, 1, 2, ...
...
```

Para cada combinación calcula cuánto desperdicio adicional produciría insertar el barco.

Las alternativas se ordenan de menor a mayor desperdicio.

Por lo tanto:

```text
alternativas[0] = mejor alternativa
alternativas[1] = segunda mejor alternativa
```

---

## `mejor_amarra_para_barco`

Es una función auxiliar que usa `alternativas_para_barco`.

Devuelve directamente la mejor alternativa disponible para un barco:

```text
amarra
posición
tiempo total resultante
desperdicio producido
```

---

# Idea general

El constructor funciona así:

```text
crear una amarra por barco
        ↓
elegir la mejor amarra para borrar
        ↓
simular completamente su eliminación
        ↓
reubicar sus barcos usando regret
        ↓
probar todas las posiciones posibles
        ↓
repetir hasta llegar a la cantidad objetivo
```

El criterio principal durante la construcción es intentar mantener bajo el **tiempo desperdiciado**.
