// ============================================================
//  Wake On LAN con ESP8266 NodeMCU + Blynk + Ping monitor
//  Placa: ESP8266 NodeMCU
//  Mejoras: sin delay() bloqueante, reconexión WiFi, WOL múltiple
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
const int       WOL_REPEATS  = 5;    // Veces que se envía el Magic Packet
const int       WOL_DELAY_MS = 100;  // Pausa entre cada envío (ms)

// ── Configuración Ping ───────────────────────────────────────
const IPAddress PC_IP         = IPAddress(192, 168, 40, 250);
const int       PING_INTERVAL = 30000;  // Cada 30 segundos

// ── Configuración WiFi ───────────────────────────────────────
const int       WIFI_CHECK_INTERVAL = 5000;   // Chequeo WiFi cada 5s
const int       WIFI_TIMEOUT        = 15000;  // Timeout reconexión WiFi

// ── LED indicador ────────────────────────────────────────────
#define LED_PIN 16   // GPIO16 = D0 en NodeMCU

// ── Estado LED no bloqueante ─────────────��───────────────────
int  ledFlashCount    = 0;   // Flashes pendientes
bool ledState         = false;
int  ledFlashTimerID  = -1;

// ── Timer ────────────────────────────────────────────────────
BlynkTimer timer;

// ── Objeto UDP ───────────────────────────────────────────────
WiFiUDP udp;

// ════════════════════════════════════════════════════════════
//  LED NO BLOQUEANTE
// ════════════════════════════════════════════════════════════

// Ejecuta un step del flash (llamado por timer cada 200ms)
void ledFlashStep() {
  if (ledFlashCount <= 0) {
    digitalWrite(LED_PIN, HIGH);  // Asegura que quede apagado
    if (ledFlashTimerID != -1) {
      timer.deleteTimer(ledFlashTimerID);
      ledFlashTimerID = -1;
    }
    return;
  }

  ledState = !ledState;
  digitalWrite(LED_PIN, ledState ? LOW : HIGH);

  // Cada ciclo ON+OFF cuenta como 1 flash
  if (!ledState) {
    ledFlashCount--;
  }
}

// Inicia N flashes de 200ms sin bloquear
void ledStartFlash(int flashes) {
  // Cancelar flash previo si hubiera
  if (ledFlashTimerID != -1) {
    timer.deleteTimer(ledFlashTimerID);
    ledFlashTimerID = -1;
  }
  ledFlashCount = flashes;
  ledState      = false;
  ledFlashTimerID = timer.setInterval(200L, ledFlashStep);
}

// ════════════════════════════════════════════════════════════
//  RECONEXIÓN WiFi AUTOMÁTICA
// ════════════════════════════════════════════════════════════
void checkWiFi() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] Conexión perdida. Reconectando...");

    WiFi.disconnect();
    WiFi.begin(ssid, password);

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED) {
      if (millis() - start >= WIFI_TIMEOUT) {
        Serial.println("[WiFi] ⚠️ Timeout de reconexión. Se reintentará en 5s.");
        return;
      }
      delay(500);
      Serial.print(".");
    }

    Serial.println();
    Serial.print("[WiFi] ✅ Reconectado. IP: ");
    Serial.println(WiFi.localIP());
  }
}

// ════════════════════════════════════════════════════════════
//  WAKE ON LAN
// ════════════════════════════════════════════════════════════
void sendMagicPacket() {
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
}

// Envía el Magic Packet WOL_REPEATS veces con pausa entre cada uno
void sendWakeOnLan() {
  Serial.print("[WOL] Enviando Magic Packet ");
  Serial.print(WOL_REPEATS);
  Serial.println(" veces...");

  for (int i = 0; i < WOL_REPEATS; i++) {
    sendMagicPacket();
    Serial.print("[WOL] Envío ");
    Serial.print(i + 1);
    Serial.print("/");
    Serial.println(WOL_REPEATS);
    delay(WOL_DELAY_MS);
  }

  Serial.println("[WOL] ✅ Magic Packet enviado a: 08:BF:B8:A5:0C:E6");
}

// ════════════════════════════════════════════════════════════
//  PING MONITOR
// ════════════════════════════════════════════════════════════
void checkPCOnline() {
  Serial.print("[PING] Verificando PC 192.168.40.250 → ");

  // 2 flashes no bloqueantes antes del ping
  ledStartFlash(2);

  bool alive = Ping.ping(PC_IP, 3);

  if (alive) {
    Serial.println("✅ PC ONLINE");
    Blynk.virtualWrite(V2, 1);
  } else {
    Serial.println("❌ PC OFFLINE");
    Blynk.virtualWrite(V2, 0);
  }
}

// ════════════════════════════════════════════════════════════
//  BLYNK - Virtual Pin V1 (Botón WOL)
// ════════════════════════════════════════════════════════════
BLYNK_WRITE(V1) {
  int value = param.asInt();

  if (value == 1) {
    Serial.println("[BLYNK] Señal recibida → Enviando WOL...");

    // Enviar Magic Packet múltiples veces
    sendWakeOnLan();

    // Flash LED 1 vez (1s) de forma no bloqueante
    ledStartFlash(1);
  }

  if (value > 1) {
    Serial.println("[DEBUG] Valor inesperado recibido: ");
    Serial.println(value);
  }
}

// ════════════════════════════════════════════════════════════
//  SETUP
// ════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(200);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);  // Apagado por defecto

  Serial.println("\n[BOOT] Iniciando ESP8266...");

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, password);
  udp.begin(WOL_PORT);

  // Estado inicial offline en Blynk
  Blynk.virtualWrite(V2, 0);

  // Monitor de ping cada 30 segundos
  timer.setInterval(PING_INTERVAL, checkPCOnline);

  // Chequeo de WiFi cada 5 segundos
  timer.setInterval(WIFI_CHECK_INTERVAL, checkWiFi);

  Serial.print("[WiFi] Conectado. IP: ");
  Serial.println(WiFi.localIP());
  Serial.println("[BOOT] Listo. Monitor de ping activo cada 30s.");
}

// ════════════════════════════════════════════════════════════
//  LOOP
// ════════════════════════════════════════════════════════════
void loop() {
  Blynk.run();
  timer.run();
}
