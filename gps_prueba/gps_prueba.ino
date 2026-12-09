// Programa de prueba del GPS portátil: comprueba pantalla, microSD, GPS, botones y batería
// montados en la protoboard. Todo lo que ve la pantalla sale también por el Monitor Serie
// a 115200 baudios. Al arrancar, el Monitor Serie muestra además una comprobación de cables:
// cada pin de cada pieza con su pin del ESP32 y si llega bien. Escribe «c» para repetirla.
//
// Librerías (Gestor de librerías del IDE de Arduino): LovyanGFX y TinyGPSPlus.
// Placa: "ESP32 Dev Module".

#include "lgfx_config.h"
#include <TinyGPS++.h>

#include "battery.h"
#include "debouncer.h"
#include "gpsdiag.h"
#include "wiring.h"
#include "baudscan.h"
#include "pins.h"

LGFX lcd;
TinyGPSPlus gps;

struct Button {
  const char* name;
  int pin;
  Debouncer debouncer;
  uint32_t count;
  bool stuck;  // en la comprobación de cables estaba siempre pulsado
  bool armed;  // se ha visto suelto: a partir de ahí una pulsación es de verdad
};

Button buttons[] = {
    {"+", PIN_BTN_ZOOM_IN, Debouncer(30), 0, false, true},
    {"-", PIN_BTN_ZOOM_OUT, Debouncer(30), 0, false, true},
    {"OK", PIN_BTN_OK, Debouncer(30), 0, false, true},
    {"<-", PIN_BTN_BACK, Debouncer(30), 0, false, true},
};
const char* lastButton = "ninguno";

uint32_t gpsStartMs = 0;  // cuándo empezamos a escuchar al GPS
BaudScanner gpsBaud(GPS_BAUDS, sizeof(GPS_BAUDS) / sizeof(GPS_BAUDS[0]), 2500);
bool gpsBaudAnnounced = false;
uint32_t charsAtCycleStart = 0;  // caracteres al empezar cada vuelta de velocidades
uint8_t rawBytes[16];      // primeros bytes llegados desde la última línea del Monitor Serie
size_t rawCount = 0;

// Resultado de la comprobación de cables
Line wiringGpsRx = Line::Floating, wiringGpsTx = Line::Floating;
uint32_t wiringBatteryMinMv = 0, wiringBatteryMaxMv = 0;

enum class SdState { NotFound, WriteError, Ok };
SdState sdState = SdState::NotFound;
const char* jpgState = "sin tarjeta";

// ---------- Dibujo ----------

const int VALUE_X = 66;  // donde empieza la columna de valores

void drawLabel(const char* text, int y) {
  lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  lcd.drawString(text, 4, y);
}

void drawValue(const char* text, int y, uint16_t color) {  // uint16_t = RGB565 en LovyanGFX
  lcd.fillRect(VALUE_X, y, 240 - VALUE_X, 18, TFT_BLACK);
  lcd.setTextColor(color, TFT_BLACK);
  lcd.drawString(text, VALUE_X, y);
}

void showColorBars() {
  struct Bar { const char* name; uint16_t color; uint16_t text; };  // uint32_t seria RGB888
  const Bar bars[] = {
      {"ROJO", TFT_RED, TFT_WHITE},     {"VERDE", TFT_GREEN, TFT_BLACK},
      {"AZUL", TFT_BLUE, TFT_WHITE},    {"BLANCO", TFT_WHITE, TFT_BLACK},
      {"NEGRO", TFT_BLACK, TFT_WHITE},
  };
  const int h = 320 / 5;
  lcd.setFont(&fonts::Font4);
  lcd.setTextDatum(textdatum_t::middle_center);
  for (int i = 0; i < 5; i++) {
    lcd.fillRect(0, i * h, 240, h, bars[i].color);
    lcd.setTextColor(bars[i].text, bars[i].color);
    lcd.drawString(bars[i].name, 120, i * h + h / 2);
  }
  lcd.setFont(&fonts::Font2);
  lcd.setTextDatum(textdatum_t::top_left);
  lcd.setTextColor(TFT_WHITE, TFT_RED);
  lcd.drawString("^ ARRIBA", 4, 4);
  Serial.println("Pantalla: barras ROJO, VERDE, AZUL, BLANCO, NEGRO (de arriba abajo)");
}

void drawLayout() {
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextDatum(textdatum_t::top_left);
  lcd.setFont(&fonts::Font4);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.drawString("Prueba GPS", 4, 4);
  lcd.setFont(&fonts::Font2);
  drawLabel("Pantalla", 36);
  drawValue("OK si lees esto", 36, TFT_GREEN);
  drawLabel("SD", 58);
  drawLabel("JPG", 80);
  drawLabel("GPS", 108);
  drawLabel("Datos", 128);
  drawLabel("Lat", 148);
  drawLabel("Lon", 168);
  drawLabel("Botones", 196);
  drawLabel("Ultimo", 216);
  drawLabel("Bateria", 244);
  drawLabel("Tiempo", 272);
}

// ---------- Pruebas ----------

void testSd() {
  if (!SD.begin(PIN_SD_CS, SPI, 4000000)) {
    sdState = SdState::NotFound;
    jpgState = "sin tarjeta";
    Serial.println("SD: no detectada");
    return;
  }
  const char* kText = "GPS ESP32 OK";
  bool ok = false;
  File f = SD.open("/prueba.txt", FILE_WRITE);
  if (f) {
    f.print(kText);
    f.close();
    f = SD.open("/prueba.txt", FILE_READ);
    if (f) {
      ok = f.readString() == kText;
      f.close();
    }
  }
  sdState = ok ? SdState::Ok : SdState::WriteError;
  Serial.println(ok ? "SD: OK (escribe y lee)" : "SD: detectada pero falla al escribir/leer");

  if (!SD.exists("/prueba.jpg")) {
    jpgState = "no hay prueba.jpg";
    return;
  }
  lcd.fillScreen(TFT_BLACK);
  bool drawn = lcd.drawJpgFile(SD, "/prueba.jpg", 0, 0);
  jpgState = drawn ? "dibujado" : "no se pudo dibujar";
  Serial.printf("JPG: %s\n", jpgState);
  delay(3000);
}

void drawSdValues() {
  switch (sdState) {
    case SdState::Ok:         drawValue("OK", 58, TFT_GREEN); break;
    case SdState::WriteError: drawValue("Falla al escribir", 58, TFT_ORANGE); break;
    case SdState::NotFound:   drawValue("No detectada", 58, TFT_RED); break;
  }
  drawValue(jpgState, 80, strcmp(jpgState, "dibujado") == 0 ? TFT_GREEN : TFT_LIGHTGREY);
}

void drawGps(uint32_t now) {
  char buf[40];
  switch (gpsState(gps.charsProcessed(), gps.location.isValid(), now - gpsStartMs)) {
    case GpsState::Waiting: drawValue("Esperando datos...", 108, TFT_YELLOW); break;
    case GpsState::NoData:  drawValue("Sin datos: revisa TX/RX", 108, TFT_RED); break;
    case GpsState::NoFix:   drawValue("Sin posicion todavia", 108, TFT_YELLOW); break;
    case GpsState::Fix:     drawValue("Posicion OK", 108, TFT_GREEN); break;
  }
  snprintf(buf, sizeof(buf), "%lu car.  %lu sat.", (unsigned long)gps.charsProcessed(),
           (unsigned long)(gps.satellites.isValid() ? gps.satellites.value() : 0));
  drawValue(buf, 128, TFT_WHITE);
  if (gps.location.isValid()) {
    snprintf(buf, sizeof(buf), "%.6f", gps.location.lat());
    drawValue(buf, 148, TFT_WHITE);
    snprintf(buf, sizeof(buf), "%.6f", gps.location.lng());
    drawValue(buf, 168, TFT_WHITE);
  } else {
    drawValue("-", 148, TFT_DARKGREY);
    drawValue("-", 168, TFT_DARKGREY);
  }
}

void drawButtons() {
  char buf[40];
  snprintf(buf, sizeof(buf), "+%lu -%lu OK%lu <-%lu", (unsigned long)buttons[0].count,
           (unsigned long)buttons[1].count, (unsigned long)buttons[2].count,
           (unsigned long)buttons[3].count);
  drawValue(buf, 196, TFT_WHITE);
  drawValue(lastButton, 216, TFT_CYAN);
}

void drawBattery() {
  char buf[40];
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(PIN_BATTERY);  // media de 16 lecturas
  float volts = batteryVolts(mv / 16, BATTERY_DIVIDER_RATIO);
  int percent = batteryPercent(volts);
  if (percent < 0) {
    drawValue("sin medir", 244, TFT_DARKGREY);
  } else {
    snprintf(buf, sizeof(buf), "%.2f V  %d %%", volts, percent);
    drawValue(buf, 244, percent > 20 ? TFT_GREEN : TFT_ORANGE);
  }
}

void logToSerial(uint32_t now) {
  // car/s: un GPS bien conectado manda cientos por segundo; frases: las que llegan completas
  // y con la suma de control bien. Si hay caracteres pero 0 frases, llega basura o ruido.
  static uint32_t lastChars = 0, lastMs = 0;
  const uint32_t chars = gps.charsProcessed();
  const uint32_t perSecond = now > lastMs ? (chars - lastChars) * 1000UL / (now - lastMs) : 0;
  lastChars = chars;
  lastMs = now;
  Serial.printf("t=%lus GPS %lu baud%s car=%lu (%lu/s) frases=%lu malas=%lu sat=%lu fix=%d lat=%.6f lon=%.6f | botones +%lu -%lu OK%lu <-%lu\n",
                (unsigned long)(now / 1000), (unsigned long)gpsBaud.baud(),
                gpsBaud.locked() ? "" : " (probando)", (unsigned long)chars, (unsigned long)perSecond,
                (unsigned long)gps.passedChecksum(), (unsigned long)gps.failedChecksum(),
                (unsigned long)(gps.satellites.isValid() ? gps.satellites.value() : 0),
                gps.location.isValid(), gps.location.lat(), gps.location.lng(),
                (unsigned long)buttons[0].count, (unsigned long)buttons[1].count,
                (unsigned long)buttons[2].count, (unsigned long)buttons[3].count);
  // Sin ninguna frase válida todavía: enseña lo que llega tal cual, para ver si es basura.
  if (gps.passedChecksum() == 0 && rawCount > 0) {
    char dump[80];
    hexDump(rawBytes, rawCount, dump, sizeof(dump));
    Serial.printf("  bytes: %s\n", dump);
  }
  rawCount = 0;
}

// ---------- Comprobación de cables ----------

// ~1 s de lecturas con cada resistencia interna: el GPS manda datos una vez por segundo.
const uint32_t PROBE_SAMPLES = 2000;

Line probeLine(int pin) {
  uint32_t highsUp = 0, highsDown = 0;
  pinMode(pin, INPUT_PULLUP);
  delay(2);
  for (uint32_t i = 0; i < PROBE_SAMPLES; i++) {
    highsUp += digitalRead(pin) == HIGH;
    delayMicroseconds(500);
  }
  pinMode(pin, INPUT_PULLDOWN);
  delay(2);
  for (uint32_t i = 0; i < PROBE_SAMPLES; i++) {
    highsDown += digitalRead(pin) == HIGH;
    delayMicroseconds(500);
  }
  pinMode(pin, INPUT_PULLUP);  // reposo normal de un puerto serie: sin cable, lee 1 y no basura
  return classifyLine(highsUp, highsDown, PROBE_SAMPLES);
}

// Mide todo lo que se puede medir desde el ESP32. Tarda unos 5 s. El GPS no debe estar
// escuchándose (Serial2 apagado), porque se usan sus pines.
void probeWiring() {
  wiringGpsRx = probeLine(PIN_GPS_RX);
  wiringGpsTx = probeLine(PIN_GPS_TX);
  for (auto& b : buttons) {
    pinMode(b.pin, INPUT_PULLUP);
    uint32_t lows = 0;
    for (int i = 0; i < 200; i++) {
      lows += digitalRead(b.pin) == LOW;
      delay(1);
    }
    b.stuck = buttonStuck(lows, 200);
    b.armed = !b.stuck;
  }
  wiringBatteryMinMv = UINT32_MAX;
  wiringBatteryMaxMv = 0;
  for (int i = 0; i < 64; i++) {
    const uint32_t mv = analogReadMilliVolts(PIN_BATTERY);
    if (mv < wiringBatteryMinMv) wiringBatteryMinMv = mv;
    if (mv > wiringBatteryMaxMv) wiringBatteryMaxMv = mv;
  }
}

void printWiringReport() {
  Serial.println("\n================ Comprobación de conexiones ================");

  Serial.println("Pantalla   VCC->3V3  GND->GND  SCL->D18  SDA->D23  RST->D4  DC->D2  CS->D15");
  Serial.println("  [?] No se puede medir desde el ESP32. Si al arrancar viste las 5 barras (ROJO,");
  Serial.println("      VERDE, AZUL, BLANCO, NEGRO) y ahora lees la pantalla de prueba, sus 7 cables");
  Serial.println("      están bien. En blanco: revisa SCL, SDA, CS, DC y RST. Negra: VCC, GND o RST.");

  Serial.println("Lector SD  3v3->3V3  GND->GND  CLK->D18  MOSI->D23  MISO->D19  CS->D5");
  switch (sdState) {
    case SdState::Ok:
      Serial.println("  [OK] Responde y escribe: sus 6 cables están bien.");
      break;
    case SdState::WriteError:
      Serial.println("  [MAL] Responde pero no puede escribir: tarjeta llena, protegida o sin formato");
      Serial.println("        FAT32. Los cables están bien.");
      break;
    case SdState::NotFound:
      Serial.println("  [MAL] No responde: mete la tarjeta (FAT32, hasta el fondo) y revisa CS->D5,");
      Serial.println("        MISO->D19, CLK->D18, MOSI->D23, 3V3 y GND.");
      break;
  }

  Serial.printf("GPS        TX del GPS (pin 4 RX_GPS del L76K)->D%d   RX del GPS (pin 5 TX_GPS)->D%d\n",
                PIN_GPS_RX, PIN_GPS_TX);
  Serial.println("           VDD_3V3 y Ve_3V3 (pines 6 y 7)->3V3   GND (pin 8)->GND");
  Serial.printf("  D%d ve: %s   D%d ve: %s\n", PIN_GPS_RX, lineName(wiringGpsRx), PIN_GPS_TX,
                lineName(wiringGpsTx));
  Serial.printf("  %s\n", gpsWiringAdvice(gpsWiring(wiringGpsRx, wiringGpsTx)));

  for (auto& b : buttons) {
    Serial.printf("Botón %-4s una pata->D%d, la otra (en diagonal)->GND\n", b.name, b.pin);
    if (b.stuck) {
      Serial.println("  [MAL] Siempre pulsado: tiene las dos patas del mismo lado o el cable va a GND.");
      Serial.println("        Usa dos patas en diagonal.");
    } else {
      Serial.printf("  [OK?] Suelto. Púlsalo una vez y saldrá «Botón %s (D%d) pulsado: cable bien».\n",
                    b.name, b.pin);
    }
  }

  Serial.printf("Batería    punto medio del divisor->D%d, resistencia de abajo de D%d a GND\n",
                PIN_BATTERY, PIN_BATTERY);
  Serial.printf("  D%d marca entre %lu y %lu mV\n", PIN_BATTERY, (unsigned long)wiringBatteryMinMv,
                (unsigned long)wiringBatteryMaxMv);
  Serial.printf("  %s\n", batteryWiringAdvice(batteryWiring(wiringBatteryMinMv, wiringBatteryMaxMv)));

  Serial.println("Escribe c en el Monitor Serie y pulsa Enter para repetir esta comprobación.");
  Serial.println("============================================================\n");
}

// ---------- Arduino ----------

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== Prueba GPS ESP32 ===");

  for (auto& b : buttons) pinMode(b.pin, INPUT_PULLUP);

  lcd.init();
  lcd.setRotation(PANTALLA_ROTACION);
  showColorBars();
  probeWiring();  // unos 5 s, mientras se ven las barras

  testSd();
  printWiringReport();
  gpsStartMs = millis();
  gpsBaudAnnounced = false;
  charsAtCycleStart = gps.charsProcessed();
  gpsBaud.start(gpsStartMs, gps.passedChecksum(), gps.failedChecksum());
  Serial2.begin(gpsBaud.baud(), SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);

  drawLayout();
  drawSdValues();
}

void loop() {
  static uint32_t lastDraw = 0;
  static uint32_t lastLog = 0;

  while (Serial2.available()) {
    const int c = Serial2.read();
    gps.encode((char)c);
    if (rawCount < sizeof(rawBytes)) rawBytes[rawCount++] = (uint8_t)c;
  }

  while (Serial.available()) {  // «c» en el Monitor Serie: repetir la comprobación de cables
    const int c = Serial.read();
    if (c == 'c' || c == 'C') {
      Serial2.end();
      probeWiring();
      printWiringReport();
      Serial2.begin(gpsBaud.baud(), SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);
    }
  }

  uint32_t now = millis();
  const uint32_t cyclesBefore = gpsBaud.fullCycles();
  if (gpsBaud.update(now, gps.passedChecksum(), gps.failedChecksum())) {
    Serial2.updateBaudRate(gpsBaud.baud());
    Serial.printf("GPS: a la velocidad anterior no llega ninguna frase válida; pruebo %lu baudios\n",
                  (unsigned long)gpsBaud.baud());
    if (gpsBaud.fullCycles() > cyclesBefore) {
      if (gps.charsProcessed() == charsAtCycleStart) {
        Serial.println("GPS: en una vuelta entera no ha llegado nada a D16. Escribe c para ver el informe");
        Serial.println("     de cables: puede que TX y RX estén cruzados o que el GPS no tenga corriente.");
      } else {
        Serial.println("GPS: ninguna velocidad funciona, así que el problema no es la velocidad: lo que");
        Serial.println("     llega a D16 es ruido o una señal rota (mal contacto, soldadura, GND). Prueba a");
        Serial.println("     quitar el cable de D16: si los car/s bajan a 0, la basura viene por ese cable.");
      }
      charsAtCycleStart = gps.charsProcessed();
    }
  }
  if (gpsBaud.locked() && !gpsBaudAnnounced) {
    gpsBaudAnnounced = true;
    Serial.printf("GPS: Velocidad del GPS detectada: %lu baudios\n", (unsigned long)gpsBaud.baud());
  }
  for (auto& b : buttons) {
    const bool raw = digitalRead(b.pin) == LOW;
    if (!raw) b.armed = true;
    if (b.debouncer.update(raw, now)) {
      if (b.armed) {
        b.count++;
        lastButton = b.name;
        Serial.printf("Botón %s (D%d) pulsado: cable bien\n", b.name, b.pin);
      } else {
        Serial.printf("Botón %s (D%d) sigue pulsado desde el arranque: no cuenta. Revisa sus patas.\n",
                      b.name, b.pin);
      }
    }
  }

  if (now - lastDraw >= 500) {
    lastDraw = now;
    drawGps(now);
    drawButtons();
    drawBattery();
    char buf[16];
    snprintf(buf, sizeof(buf), "%lu s", (unsigned long)(now / 1000));
    drawValue(buf, 272, TFT_LIGHTGREY);
  }
  if (now - lastLog >= 2000) {
    lastLog = now;
    logToSerial(now);
  }
}
