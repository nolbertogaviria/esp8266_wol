// ============================================================
//  Wake On LAN con ESP8266 NodeMCU + Blynk + Ping monitor
//  Placa: ESP8266 NodeMCU
// ============================================================

#define BLYNK_TEMPLATE_ID   "TMPL2KB5sNR7f"
#define BLYNK_TEMPLATE_NAME "PC POWER"
#define BLYNK_AUTH_TOKEN    "96JcnMXM3fRzVk35EkjOvArAUbH1c2EH"

#define BLYNK_PRINT Serial

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <WiFiUdp.h>
#include <ESP8266Ping.h>

// ── Credenciales WiFi ────────────────────────────────────────
const char* ssid     = "AREA51";
const char* password = "juno2511";

// ── Configuración WOL ───────────────────────────────────────
const byte  MAC_ADDR[6]      = { 0x08, 0xBF, 0xB8, 0xA5, 0x0C, 0xE6 };
const IPAddress BROADCAST_IP = IPAddress(192, 168, 40, 255);
const uint16_t  WOL_PORT     = 9;

// ── Configuración Ping ───────────────────────────────────────
const IPAddress PC_IP          = IPAddress(192, 168, 40, 250);
const int       PING_INTERVAL  = 30000;  // Cada 30 segundos

// ── LED indicador ────────────────────────────────────────────
#define LED_PIN 16   // GPIO16 = D0 en NodeMCU

// ── Timer ────────────────────────────────────────────────────
BlynkTimer timer;

// ── Objeto UDP ───────────────────────────────────────────────
WiFiUDP udp;

// ── Función: 2 flashes de 200ms en el LED ───────────────────
void ledDoubleFlash() {
  for (int i = 0; i < 2; i++) {
    digitalWrite(LED_PIN, LOW);   // Enciende (activo en LOW para GPIO16)
    delay(200);
    digitalWrite(LED_PIN, HIGH);  // Apaga
    delay(200);
  }
}

// ── Función: construir y enviar Magic Packet ─────────────────
void sendWakeOnLan() {
  byte magicPacket[102];
  int  idx = 0;

  for (int i = 0; i < 6; i++) {
    magicPacket[idx++] = 0xFF;
  }

  for (int rep = 0; rep < 16; rep++) {
    for (int j = 0; j < 6; j++) {
      magicPacket[idx++] = MAC_ADDR[j];
    }
  }

  udp.beginPacket(BROADCAST_IP, WOL_PORT);
  udp.write(magicPacket, sizeof(magicPacket));
  udp.endPacket();

  Serial.println("[WOL] Magic Packet enviado a: 08:BF:B8:A5:0C:E6");
}

// ── Función: ping independiente cada 30s ─────────────────────
void checkPCOnline() {
  Serial.print("[PING] Verificando PC 192.168.40.250 → ");

  // 2 flashes antes del ping
  ledDoubleFlash();

  bool alive = Ping.ping(PC_IP, 3);  // 3 pings por verificación

  if (alive) {
    Serial.println("✅ PC ONLINE");
    Blynk.virtualWrite(V2, 1);
  } else {
    Serial.println("❌ PC OFFLINE");
    Blynk.virtualWrite(V2, 0);
  }
}

// ── Botón Blynk en Virtual Pin V1 ───────────────────────────
BLYNK_WRITE(V1) {
  int value = param.asInt();

  if (value == 1) {
    Serial.println("[BLYNK] Señal recibida → Enviando WOL...");

    // Secuencia LED + WOL
    sendWakeOnLan();
    digitalWrite(LED_PIN, LOW);
    delay(1000);
    digitalWrite(LED_PIN, HIGH);
  }

  if (value > 1) {
    Serial.println("[DEBUG] Valor inesperado recibido: ");
    Serial.println(value);
  }
}

// ── Setup ────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);

  Serial.println("\n[BOOT] Iniciando ESP8266...");

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, password);
  udp.begin(WOL_PORT);

  // Estado inicial offline en Blynk
  Blynk.virtualWrite(V2, 0);

  // Monitor de ping cada 30 segundos de forma independiente
  timer.setInterval(PING_INTERVAL, checkPCOnline);

  Serial.println("[BOOT] Listo. Monitor de ping activo cada 30s.");
}

// ── Loop ─────────────────────────────────────────────────────
void loop() {
  Blynk.run();
  timer.run();
}
