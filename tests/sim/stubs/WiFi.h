#pragma once
#define WIFI_OFF 0
#define WIFI_STA 1
struct WiFiClass {
  int modo = WIFI_STA;  // en el ESP32 real, el WiFi está listo para encenderse
  bool mode(int m) { modo = m; return true; }
};
extern WiFiClass WiFi;
