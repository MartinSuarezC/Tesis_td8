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

# instancias/main trae su propio main(), asi que se enlaza con todo el solver
# menos solver/main.cpp.
OBJETOS_SOLVER_SIN_MAIN = $(filter-out $(BUILD)/main.o,$(OBJETOS))

FUENTES_INSTANCIAS = $(wildcard instancias/*.cpp)
OBJETOS_INSTANCIAS = $(patsubst instancias/%.cpp,$(BUILD)/instancias/%.o,\
                               $(FUENTES_INSTANCIAS))

FUENTES_COTAS = $(wildcard cota_inferior/*.cpp)
OBJETOS_COTAS = $(patsubst cota_inferior/%.cpp,$(BUILD)/cota_inferior/%.o,\
                          $(FUENTES_COTAS))

.PHONY: all clean experimentos test test-cota-mareas
all: solver/main generator

experimentos: instancias/main generator

test: test-cota-mareas

test-cota-mareas: build/tests/cota_mareas_test
	./build/tests/cota_mareas_test

build/tests/cota_mareas_test: tests/cota_mareas_test.cpp \
                               cota_inferior/cota_mareas.cpp \
                               cota_inferior/cota_inferior.hpp
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) tests/cota_mareas_test.cpp \
	       cota_inferior/cota_mareas.cpp -o $@

solver/main: $(OBJETOS)
	$(CXX) $(CXXFLAGS) $^ -o $@

instancias/main: $(OBJETOS_INSTANCIAS) $(OBJETOS_COTAS) \
                 $(OBJETOS_SOLVER_SIN_MAIN)
	$(CXX) $(CXXFLAGS) $^ $(SCIP_LDFLAGS) -o $@

# -MMD -MP deja un .d al lado de cada .o con la lista de headers que ese
# archivo incluye, asi tocar un .hpp recompila solo lo que depende de el.
$(BUILD)/%.o: solver/%.cpp | $(BUILD)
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

-include $(wildcard $(BUILD)/*.d)
-include $(wildcard $(BUILD)/instancias/*.d)
-include $(wildcard $(BUILD)/cota_inferior/*.d)

clean:
	rm -rf build solver/main instancias/main generator solver/main.dSYM \
	       instancias/main.dSYM
