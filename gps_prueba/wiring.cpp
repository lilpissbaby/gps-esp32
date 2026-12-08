#include "wiring.h"

static bool mostly(uint32_t count, uint32_t samples) { return count * 100 >= samples * 97; }
static bool rarely(uint32_t count, uint32_t samples) { return count * 100 <= samples * 3; }

Line classifyLine(uint32_t highsPullUp, uint32_t highsPullDown, uint32_t samples) {
  const bool upHigh = mostly(highsPullUp, samples), upLow = rarely(highsPullUp, samples);
  const bool downHigh = mostly(highsPullDown, samples), downLow = rarely(highsPullDown, samples);
  if (upHigh && downLow) return Line::Floating;
  if (upHigh && downHigh) return Line::High;
  if (upLow && downLow) return Line::Low;
  return Line::Active;
}

const char* lineName(Line line) {
  switch (line) {
    case Line::Floating: return "al aire";
    case Line::High:     return "a 3,3 V";
    case Line::Low:      return "a 0 V";
    case Line::Active:   return "con datos";
  }
  return "?";
}

GpsWiring gpsWiring(Line rxPin, Line txPin) {
  if (rxPin == Line::Active) return GpsWiring::Ok;
  if (txPin == Line::Active) return GpsWiring::Swapped;
  if (rxPin == Line::High) return GpsWiring::Silent;
  if (rxPin == Line::Low) return GpsWiring::RxLow;
  if (txPin == Line::High) return GpsWiring::NoTxSignal;
  return GpsWiring::NoPower;
}

const char* gpsWiringAdvice(GpsWiring verdict) {
  switch (verdict) {
    case GpsWiring::Ok:
      return "[OK] Llega señal del GPS a D16: su TX, su corriente y el D16 están bien.";
    case GpsWiring::Swapped:
      return "[MAL] Los datos del GPS llegan a D17 en vez de a D16: tienes TX y RX cruzados al "
             "revés. Intercambia esos dos cables (pines 4 y 5 del L76K).";
    case GpsWiring::Silent:
      return "[MAL] El GPS tiene corriente y su cable llega a D16, pero no manda nada: está "
             "dormido o reiniciándose. En el L76K conecta WAKE_UP (pin 3) y RST_GPS (pin 1) a "
             "3V3. (También pasaría si el cable de D16 fuera a 3V3 por error.)";
    case GpsWiring::NoTxSignal:
      return "[MAL] D16 está al aire: el cable del TX del GPS (pin 4 RX_GPS del L76K) no llega a "
             "D16. En D17 sí hay tensión, así que el GPS tiene corriente.";
    case GpsWiring::NoPower:
      return "[MAL] Ni D16 ni D17 ven tensión: el GPS no tiene corriente (revisa 3V3 y GND: "
             "pines 6, 7 y 8 del L76K, y que el conector no esté al revés) o sus dos cables de "
             "datos están sueltos.";
    case GpsWiring::RxLow:
      return "[MAL] D16 está a 0 V: el GPS no tiene corriente (su TX tira a 0 V) o ese cable va "
             "a GND por error.";
  }
  return "?";
}

BatteryWiring batteryWiring(uint32_t minMv, uint32_t maxMv) {
  if (maxMv - minMv > 200) return BatteryWiring::Floating;
  const uint32_t avg = (minMv + maxMv) / 2;
  if (avg < 400) return BatteryWiring::NoBattery;  // el ADC no baja de ~0,15 V
  if (avg < 1500) return BatteryWiring::Floating;  // una LiPo nunca da tan poco: no es real
  if (avg <= 2250) return BatteryWiring::Battery;
  return BatteryWiring::TooHigh;
}

const char* batteryWiringAdvice(BatteryWiring verdict) {
  switch (verdict) {
    case BatteryWiring::NoBattery:
      return "[OK] Resistencia de abajo puesta y sin batería (0 V). Ojo: un pin al aire también "
             "podría marcar 0 V; compruébala a ojo.";
    case BatteryWiring::Battery:
      return "[OK] Batería conectada y divisor bien.";
    case BatteryWiring::Floating:
      return "[MAL] D35 está al aire (lecturas que bailan o imposibles): falta la resistencia de "
             "abajo, de D35 a GND.";
    case BatteryWiring::TooHigh:
      return "[MAL] D35 marca demasiado: falta la resistencia de abajo o la de arriba no va al + "
             "de la batería.";
  }
  return "?";
}

bool buttonStuck(uint32_t lowSamples, uint32_t samples) { return mostly(lowSamples, samples); }

void hexDump(const uint8_t* data, size_t n, char* out, size_t cap) {
  static const char kHex[] = "0123456789ABCDEF";
  if (cap == 0) return;
  // Cada byte ocupa 3 caracteres en hex y 1 en texto; más " | " y el final.
  size_t fit = cap > 4 ? (cap - 4) / 4 : 0;
  if (n > fit) n = fit;
  size_t pos = 0;
  for (size_t i = 0; i < n; i++) {
    if (i > 0) out[pos++] = ' ';
    out[pos++] = kHex[data[i] >> 4];
    out[pos++] = kHex[data[i] & 0x0F];
  }
  out[pos++] = ' ';
  out[pos++] = '|';
  out[pos++] = ' ';
  for (size_t i = 0; i < n; i++) out[pos++] = (data[i] >= 32 && data[i] < 127) ? (char)data[i] : '.';
  out[pos] = 0;
}
