# Compilacion incremental y en paralelo del solver.
#
#   make                 -> compila lo que haga falta (modo debug, -g)
#   make -j4             -> igual pero compilando 4 archivos a la vez
#   make OPT=1           -> modo release (-O2), para medir tiempos
#   make experimentos    -> compila instancias/main (el pipeline de
#                           experimento + analisis + visualizacion)
#   make experimentos SCIP=/otra/ruta
#                        -> idem, con SCIP en otra ruta (default /opt/scip)
#   make clean           -> borra los objetos y los binarios
#
# correr.sh ya llama a "make -j" por su cuenta. Por eso "make" a secas NO
# compila instancias/: asi correr una instancia sigue costando lo mismo que
# antes. El pipeline de experimentos se pide aparte con "make experimentos".

CXX      = clang++
CXXFLAGS = -std=c++17 -Wall

ifdef OPT
    CXXFLAGS += -O2
    BUILD    = build/release
else
    CXXFLAGS += -g
    BUILD    = build/debug
endif

# La cota de packing necesita SCIP. Si no esta, instancias/main igual compila
# y la cota PROMEDIO sigue andando; PACKING avisa que falta el solver en vez de
# inventar un numero.
SCIP ?= /opt/scip

ifneq ($(wildcard $(SCIP)/include/scip/scip.h),)
    SCIP_CPPFLAGS = -DHAY_SCIP -I$(SCIP)/include
    SCIP_LDFLAGS  = -L$(SCIP)/lib -lscip -Wl,-rpath,$(SCIP)/lib
else
    SCIP_CPPFLAGS =
    SCIP_LDFLAGS  =
endif

FUENTES = $(wildcard solver/*.cpp)
OBJETOS = $(patsubst solver/%.cpp,$(BUILD)/%.o,$(FUENTES))

FUENTES_CONSTRUCTOR2 = $(filter-out constructor2/tests_constructor2.cpp, \
                                $(wildcard constructor2/*.cpp))
OBJETOS_CONSTRUCTOR2 = $(patsubst constructor2/%.cpp, \
                                 $(BUILD)/constructor2/%.o, \
                                 $(FUENTES_CONSTRUCTOR2))

FUENTES_CONSTRUCTOR3 = $(filter-out constructor3/tests_constructor3.cpp, \
                                $(wildcard constructor3/*.cpp))
OBJETOS_CONSTRUCTOR3 = $(patsubst constructor3/%.cpp, \
                                 $(BUILD)/constructor3/%.o, \
                                 $(FUENTES_CONSTRUCTOR3))

OBJETOS_CONSTRUCTORES = $(OBJETOS_CONSTRUCTOR2) $(OBJETOS_CONSTRUCTOR3)

# instancias/main trae su propio main(), asi que se enlaza con todo el solver
# menos solver/main.cpp.
OBJETOS_SOLVER_SIN_MAIN = $(filter-out $(BUILD)/main.o,$(OBJETOS))

FUENTES_INSTANCIAS = $(wildcard instancias/*.cpp)
OBJETOS_INSTANCIAS = $(patsubst instancias/%.cpp,$(BUILD)/instancias/%.o,\
                               $(FUENTES_INSTANCIAS))

FUENTES_COTAS = $(wildcard cota_inferior/*.cpp)
OBJETOS_COTAS = $(patsubst cota_inferior/%.cpp,$(BUILD)/cota_inferior/%.o,\
                          $(FUENTES_COTAS))

.PHONY: all clean experimentos test test-cota-mareas test-constructor2 \
        test-constructor3 test-registro-constructores
all: solver/main generator

experimentos: instancias/main generator

test: test-cota-mareas test-constructor2 test-constructor3 \
      test-registro-constructores

test-cota-mareas: build/tests/cota_mareas_test
	./build/tests/cota_mareas_test

test-constructor2: build/tests/constructor2_test
	./build/tests/constructor2_test

test-constructor3: build/tests/constructor3_test
	./build/tests/constructor3_test

test-registro-constructores: build/tests/registro_constructores_test
	./build/tests/registro_constructores_test

build/tests/cota_mareas_test: tests/cota_mareas_test.cpp \
                               cota_inferior/cota_mareas.cpp \
                               cota_inferior/cota_inferior.hpp
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) tests/cota_mareas_test.cpp \
	       cota_inferior/cota_mareas.cpp -o $@

build/tests/constructor2_test: constructor2/tests_constructor2.cpp \
                               constructor2/constructor2.cpp \
                               constructor2/constructor2.hpp \
                               constructor2/evaluacion.cpp \
                               constructor2/evaluacion.hpp \
                               constructor2/simulacion.cpp \
                               constructor2/simulacion.hpp \
                               solver/constructor_reduccion_amarras.cpp \
                               solver/constructor_reduccion_amarras.hpp \
                               solver/objetos.cpp solver/objetos.hpp
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) constructor2/tests_constructor2.cpp \
	       constructor2/constructor2.cpp constructor2/evaluacion.cpp \
	       constructor2/simulacion.cpp solver/constructor_reduccion_amarras.cpp \
	       solver/objetos.cpp -o $@

build/tests/constructor3_test: constructor3/tests_constructor3.cpp \
                               constructor3/constructor3.cpp \
                               constructor3/constructor3.hpp \
                               constructor3/evaluacion.cpp \
                               constructor3/evaluacion.hpp \
                               constructor3/backtracking.cpp \
                               constructor3/backtracking.hpp \
                               constructor2/constructor2.cpp \
                               constructor2/constructor2.hpp \
                               constructor2/evaluacion.cpp \
                               constructor2/evaluacion.hpp \
                               constructor2/simulacion.cpp \
                               constructor2/simulacion.hpp \
                               solver/constructor_reduccion_amarras.cpp \
                               solver/constructor_reduccion_amarras.hpp \
                               solver/busqueda_local.cpp \
                               solver/busqueda_local.hpp \
                               solver/objetos.cpp solver/objetos.hpp
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) constructor3/tests_constructor3.cpp \
	       constructor3/constructor3.cpp constructor3/evaluacion.cpp \
	       constructor3/backtracking.cpp constructor2/constructor2.cpp \
	       constructor2/evaluacion.cpp constructor2/simulacion.cpp \
	       solver/constructor_reduccion_amarras.cpp \
	       solver/busqueda_local.cpp solver/objetos.cpp -o $@

build/tests/registro_constructores_test: tests/registro_constructores_test.cpp \
                                        solver/registro_constructores.cpp \
                                        solver/registro_constructores.hpp \
                                        solver/constructor_reduccion_amarras.cpp \
                                        solver/constructor_reduccion_amarras.hpp \
                                        solver/busqueda_local.cpp \
                                        solver/busqueda_local.hpp \
                                        solver/objetos.cpp solver/objetos.hpp \
                                        constructor2/constructor2.cpp \
                                        constructor2/evaluacion.cpp \
                                        constructor2/simulacion.cpp \
                                        constructor3/constructor3.cpp \
                                        constructor3/evaluacion.cpp \
                                        constructor3/backtracking.cpp
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) tests/registro_constructores_test.cpp \
	       solver/registro_constructores.cpp \
	       solver/constructor_reduccion_amarras.cpp \
	       solver/busqueda_local.cpp solver/objetos.cpp \
	       constructor2/constructor2.cpp constructor2/evaluacion.cpp \
	       constructor2/simulacion.cpp constructor3/constructor3.cpp \
	       constructor3/evaluacion.cpp constructor3/backtracking.cpp -o $@

solver/main: $(OBJETOS) $(OBJETOS_CONSTRUCTORES)
	$(CXX) $(CXXFLAGS) $^ -o $@

instancias/main: $(OBJETOS_INSTANCIAS) $(OBJETOS_COTAS) \
                 $(OBJETOS_SOLVER_SIN_MAIN) $(OBJETOS_CONSTRUCTORES)
	$(CXX) $(CXXFLAGS) $^ $(SCIP_LDFLAGS) -o $@

# -MMD -MP deja un .d al lado de cada .o con la lista de headers que ese
# archivo incluye, asi tocar un .hpp recompila solo lo que depende de el.
$(BUILD)/%.o: solver/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/constructor2/%.o: constructor2/%.cpp | $(BUILD)/constructor2
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/constructor3/%.o: constructor3/%.cpp | $(BUILD)/constructor3
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/instancias/%.o: instancias/%.cpp | $(BUILD)/instancias
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/cota_inferior/%.o: cota_inferior/%.cpp | $(BUILD)/cota_inferior
	$(CXX) $(CXXFLAGS) $(SCIP_CPPFLAGS) -MMD -MP -c $< -o $@

generator: generator.cpp
	$(CXX) -std=c++17 -O2 $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/instancias:
	mkdir -p $(BUILD)/instancias

$(BUILD)/cota_inferior:
	mkdir -p $(BUILD)/cota_inferior

$(BUILD)/constructor2:
	mkdir -p $(BUILD)/constructor2

$(BUILD)/constructor3:
	mkdir -p $(BUILD)/constructor3

-include $(wildcard $(BUILD)/*.d)
-include $(wildcard $(BUILD)/instancias/*.d)
-include $(wildcard $(BUILD)/cota_inferior/*.d)
-include $(wildcard $(BUILD)/constructor2/*.d)
-include $(wildcard $(BUILD)/constructor3/*.d)

clean:
	rm -rf build solver/main instancias/main generator solver/main.dSYM \
	       instancias/main.dSYM
