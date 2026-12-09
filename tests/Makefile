# Tests en el PC (no hace falta el ESP32):
#  - test_logic: batería, botones y diagnóstico del GPS
#  - test_sketch: el sketch entero con imitaciones de Arduino, SD, LovyanGFX y TinyGPS++
#  - check_sd_image: que sd/prueba.jpg existe y se puede dibujar
#  - test_gps: la lógica del firmware definitivo (gps/)
# Unity: https://github.com/ThrowTheSwitch/Unity (ruta configurable con UNITY=...)
UNITY ?= ../../vendor/Unity/src
SKETCH = ../gps_prueba
STUBS = sketch/stubs
CXXFLAGS = -std=gnu++17 -Wall -Wextra -Werror -I$(UNITY) -I$(SKETCH) -DUNITY_INCLUDE_DOUBLE
LOGIC = $(SKETCH)/battery.cpp $(SKETCH)/debouncer.cpp $(SKETCH)/gpsdiag.cpp $(SKETCH)/wiring.cpp $(SKETCH)/baudscan.cpp

GPS = ../gps
GPS_LOGIC = $(GPS)/geo.cpp $(GPS)/hora.cpp $(GPS)/nmea.cpp $(GPS)/grabacion.cpp $(GPS)/gpx.cpp \
            $(GPS)/ruta.cpp $(GPS)/ajustes.cpp $(GPS)/botones.cpp $(GPS)/interfaz.cpp $(GPS)/mapa.cpp

test: build/test_logic build/test_sketch build/test_gps
	./build/test_logic
	./build/test_sketch
	./build/test_gps
	python3 -I -m unittest discover -s . -p "test_*.py"
	$(MAKE) --no-print-directory sim
	python3 -I check_sd_image.py ../sd/prueba.jpg

build/unity.o: $(UNITY)/unity.c
	mkdir -p build
	gcc -c -I$(UNITY) -DUNITY_INCLUDE_DOUBLE $< -o $@

build/test_logic: test_logic.cpp $(LOGIC) $(wildcard $(SKETCH)/*.h) build/unity.o
	g++ $(CXXFLAGS) test_logic.cpp $(LOGIC) build/unity.o -o $@

build/test_sketch: sketch/test_sketch.cpp $(SKETCH)/gps_prueba.ino $(LOGIC) $(wildcard $(SKETCH)/*.h) $(wildcard $(STUBS)/*) build/unity.o
	g++ $(CXXFLAGS) -I$(STUBS) -Wno-format-truncation sketch/test_sketch.cpp $(LOGIC) build/unity.o -o $@

build/test_gps: test_gps.cpp $(GPS_LOGIC) $(wildcard $(GPS)/*.h) build/unity.o
	g++ -std=gnu++17 -Wall -Wextra -Werror -I$(UNITY) -I$(GPS) -DUNITY_INCLUDE_DOUBLE test_gps.cpp $(GPS_LOGIC) build/unity.o -o $@

# Simulador: el firmware de verdad (gps/app.cpp) con GPS, botones, SD y pantalla de mentira. Saca capturas.
TINYGPS ?= ../../vendor/TinyGPSPlus/src
SIM_FLAGS = -std=gnu++17 -O1 -DARDUINO=10800 -Isim/stubs -I$(GPS) -I$(TINYGPS)
GPS_TODO = $(GPS_LOGIC) $(GPS)/pantallas.cpp $(GPS)/battery.cpp

build/tinygps.o: $(TINYGPS)/TinyGPS++.cpp
	@mkdir -p build
	g++ $(SIM_FLAGS) -w -c $< -o $@

build/sim: sim/sim.cpp $(GPS)/app.cpp $(GPS_TODO) $(wildcard $(GPS)/*.h) $(wildcard sim/stubs/*) build/tinygps.o
	g++ $(SIM_FLAGS) -Wall -Wextra -Werror sim/sim.cpp $(GPS_TODO) build/tinygps.o -o $@

sim: build/sim
	python3 -I sim/preparar.py sd build/sim_sd
	rm -rf build/capturas && mkdir -p build/capturas
	./build/sim build/sim_sd build/capturas
	python3 -I sim/preparar.py png build/capturas
	python3 -I sim/preparar.py comprobar build/sim_sd

clean:
	rm -rf build

.PHONY: test sim clean
