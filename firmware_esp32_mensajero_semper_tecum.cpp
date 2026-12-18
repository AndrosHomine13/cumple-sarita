/*
 * ============================================================================
 * MENSAJERO DE ESCRITORIO IOT — "SEMPER TECUM" (MICKEY -> MINNIE)
 * Hardware: ESP32 DevKitC (ESP32-U) + OLED 0.96" SSD1306 (I2C) + Anillo 8x WS2812B
 * ============================================================================
 * Conexiones:
 *   - OLED VCC  -> 3V3   | OLED GND -> GND
 *   - OLED SCL  -> GPIO 22 | OLED SDA -> GPIO 21
 *   - WS2812B 5V -> 5V   | WS2812B GND -> GND | WS2812B DIN -> GPIO 18 (con R 330 Ohm)
 *   - Pulsador   -> GPIO 25 y GND (usa INPUT_PULLUP interno)
 * ============================================================================
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Adafruit_NeoPixel.h>
#include <ArduinoJson.h>
#include <time.h>

// ============================================================================
// 1. CONFIGURACIÓN DE RED Y FIREBASE (EDITA ESTOS 3 VALORES)
// ============================================================================
const char* WIFI_SSID     = "NOMBRE_DEL_WIFI_DE_ELLA";
const char* WIFI_PASSWORD = "CLAVE_DEL_WIFI_DE_ELLA";

// Pega la URL de tu Firebase Realtime Database SIN barra al final.
// Ejemplo: "https://semper-tecum-default-rtdb.firebaseio.com"
const String FIREBASE_DB_URL = "https://TU-PROYECTO-default-rtdb.firebaseio.com";
const String FIREBASE_NODE   = "/mensajero_semper_tecum_2302.json";

// ============================================================================
// 2. DEFINICIÓN DE PINES Y CONSTANTES DE HARDWARE
// ============================================================================
#define SCREEN_WIDTH     128
#define SCREEN_HEIGHT     64
#define OLED_RESET        -1
#define OLED_I2C_ADDR   0x3C  // Si no da imagen, prueba con 0x3D

#define LED_PIN           18
#define LED_COUNT          8
#define LED_BRIGHTNESS    65  // Brillo seguro (0-255) para alimentar desde 5V USB

#define BUTTON_PIN        25

// Fecha de aniversario: 23 de Febrero de 2024 (Unix Timestamp UTC-5 Colombia)
const time_t ANNIVERSARY_EPOCH = 1708664400; // 2024-02-23 00:00:00 COT

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
Adafruit_NeoPixel ring(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// ============================================================================
// 3. BITMAPS PIXEL ART (16x16 px) PARA LA PANTALLA OLED
// ============================================================================
// Corazón (Minnie & Mickey)
const unsigned char PROGMEM ICON_CORAZON[] = {
  0x00, 0x00, 0x1C, 0x38, 0x3E, 0x7C, 0x7F, 0xFE,
  0x7F, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0xFE,
  0x7F, 0xFE, 0x3F, 0xFC, 0x1F, 0xF8, 0x0F, 0xF0,
  0x07, 0xE0, 0x03, 0xC0, 0x01, 0x80, 0x00, 0x00
};

// Gatito con orejitas (Pirulo y Michus)
const unsigned char PROGMEM ICON_GATO[] = {
  0x20, 0x04, 0x70, 0x0E, 0xF8, 0x1F, 0xFC, 0x3F,
  0xFF, 0xFF, 0xFF, 0xFF, 0xE7, 0xE7, 0xE7, 0xE7,
  0xFF, 0xFF, 0xFE, 0x7F, 0x7F, 0xFE, 0x3F, 0xFC,
  0x1F, 0xF8, 0x0F, 0xF0, 0x00, 0x00, 0x00, 0x00
};

// Reactor Arc (Iron Man - "Te amo 3000")
const unsigned char PROGMEM ICON_IRONMAN[] = {
  0x07, 0xE0, 0x18, 0x18, 0x23, 0xC4, 0x4C, 0x32,
  0x53, 0xCA, 0x94, 0x29, 0x99, 0x99, 0x99, 0x99,
  0x99, 0x99, 0x94, 0x29, 0x53, 0xCA, 0x4C, 0x32,
  0x23, 0xC4, 0x18, 0x18, 0x07, 0xE0, 0x00, 0x00
};

// Antojo / Comida (Dulce Paladar / Donde el Vecino)
const unsigned char PROGMEM ICON_COMIDA[] = {
  0x01, 0x80, 0x03, 0xC0, 0x07, 0xE0, 0x0F, 0xF0,
  0x1F, 0xF8, 0x3F, 0xFC, 0x3F, 0xFC, 0x7F, 0xFE,
  0x1F, 0xF8, 0x1F, 0xF8, 0x0F, 0xF0, 0x0F, 0xF0,
  0x07, 0xE0, 0x07, 0xE0, 0x03, 0xC0, 0x00, 0x00
};

// Estrella Guía (Pepa)
const unsigned char PROGMEM ICON_ESTRELLA[] = {
  0x01, 0x80, 0x01, 0x80, 0x03, 0xC0, 0x03, 0xC0,
  0xFF, 0xFF, 0x7F, 0xFE, 0x3F, 0xFC, 0x1F, 0xF8,
  0x1F, 0xF8, 0x3E, 0x7C, 0x38, 0x1C, 0x70, 0x0E,
  0x60, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

// Símbolo Infinito (Semper Tecum)
const unsigned char PROGMEM ICON_SEMPER[] = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x3C, 0x3C, 0x66, 0x66, 0xC3, 0xC3, 0xC1, 0x83,
  0xC3, 0xC3, 0x66, 0x66, 0x3C, 0x3C, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

// Sobre cerrado para notificación de mensaje nuevo
const unsigned char PROGMEM ICON_SOBRE[] = {
  0x00, 0x00, 0xFF, 0xFF, 0xC0, 0x03, 0xA0, 0x05,
  0x90, 0x09, 0x88, 0x11, 0x84, 0x21, 0x82, 0x41,
  0x81, 0x81, 0x80, 0x01, 0x80, 0x01, 0x80, 0x01,
  0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

// ============================================================================
// 4. VARIABLES DE ESTADO DEL SISTEMA
// ============================================================================
enum SystemState {
  STATE_IDLE,         // Reposo: alterna contador aniversario y frases Semper Tecum
  STATE_NEW_ALERT,    // Mensaje sin leer: anillo LED animado + sobre vibrando
  STATE_READING_MSG   // Mensaje leído y visible en pantalla
};

SystemState currentState = STATE_IDLE;

String msgText       = "Semper Tecum";
String msgIcon       = "corazon";
String msgEffect     = "rojo_verde";
bool   msgRead       = true;
long   lastMsgId     = 0;

unsigned long lastPollMillis     = 0;
unsigned long lastAnimMillis     = 0;
unsigned long lastIdleFlipMillis = 0;
unsigned long readStartMillis    = 0;

const unsigned long POLL_INTERVAL_MS      = 3500;  // Consulta Firebase cada 3.5 s
const unsigned long READ_DISPLAY_TIME_MS  = 30000; // Mantiene el mensaje 30 s tras leerlo
int idlePage = 0;
int animStep = 0;

// Antirrebote del botón físico
int lastButtonReading = HIGH;
int buttonState       = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long DEBOUNCE_DELAY = 50;

// ============================================================================
// 5. FUNCIONES AUXILIARES DE PANTALLA OLED
// ============================================================================
// Elimina tildes básicas para que la fuente estándar de Adafruit_GFX no muestre símbolos raros
String sanitizeSpanishText(String input) {
  input.replace("á", "a"); input.replace("é", "e"); input.replace("í", "i");
  input.replace("ó", "o"); input.replace("ú", "u"); input.replace("ñ", "n");
  input.replace("Á", "A"); input.replace("É", "E"); input.replace("Í", "I");
  input.replace("Ó", "O"); input.replace("Ú", "U"); input.replace("Ñ", "N");
  input.replace("¿", "");  input.replace("¡", "");
  return input;
}

const unsigned char* getBitmapForIcon(const String& iconName) {
  if (iconName == "gato")     return ICON_GATO;
  if (iconName == "comida")   return ICON_COMIDA;
  if (iconName == "estrella") return ICON_ESTRELLA;
  if (iconName == "semper")   return ICON_SEMPER;
  return ICON_CORAZON;
}

void drawCenteredText(const String& text, int y, int textSize) {
  display.setFont(NULL);
  display.setTextSize(textSize);
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
  int x = max(0, (SCREEN_WIDTH - (int)w) / 2);
  display.setCursor(x, y);
  display.println(text);
}

// Dibuja texto con tipografía suave proporcional FreeSans9pt7b y salto de línea por palabras
void drawWrappedMessage(const String& rawText, int startX, int baselineY, int maxWidth) {
  String clean = sanitizeSpanishText(rawText);
  display.setFont(&FreeSans9pt7b);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  int cursorX = startX;
  int cursorY = baselineY;
  const int lineHeight = 14;

  int idx = 0;
  while (idx < (int)clean.length()) {
    int nextSpace = clean.indexOf(' ', idx);
    String word = (nextSpace == -1) ? clean.substring(idx) : clean.substring(idx, nextSpace);

    int16_t x1, y1;
    uint16_t wordW, wordH;
    display.getTextBounds(word, 0, cursorY, &x1, &y1, &wordW, &wordH);

    if (cursorX + (int)wordW > maxWidth && cursorX > startX) {
      cursorX = startX;
      cursorY += lineHeight;
    }
    if (cursorY > 62) break;

    display.setCursor(cursorX, cursorY);
    display.print(word);
    cursorX += (int)wordW + 4;

    if (nextSpace == -1) break;
    idx = nextSpace + 1;
  }

  // Restaurar fuente estándar para otros elementos
  display.setFont(NULL);
}

void renderIdleScreen() {
  display.clearDisplay();
  display.setFont(NULL);
  display.setTextColor(SSD1306_WHITE);

  // Barra superior decorativa
  display.drawBitmap(4, 1, ICON_CORAZON, 16, 16, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(25, 5);
  display.print("SEMPER TECUM");
  display.drawLine(0, 18, 127, 18, SSD1306_WHITE);

  if (idlePage == 0) {
    // Página 0: Contador real desde el 23 de Febrero de 2024
    time_t now;
    time(&now);
    long daysTogether = 0;
    if (now > ANNIVERSARY_EPOCH) {
      daysTogether = (now - ANNIVERSARY_EPOCH) / 86400L;
    }

    drawCenteredText("JUNTOS DESDE 23/02/24", 24, 1);
    if (daysTogether > 0) {
      drawCenteredText(String(daysTogether) + " DIAS", 39, 2);
    } else {
      drawCenteredText("MICKEY & MINNIE", 41, 1);
    }
  } else if (idlePage == 1) {
    // Página 1: Último mensaje recibido con fuente suave
    drawWrappedMessage(msgText, 3, 33, 125);
  } else {
    // Página 2: Dedicatoria gatuna
    display.drawBitmap(10, 30, ICON_GATO, 16, 16, SSD1306_WHITE);
    display.drawBitmap(102, 30, ICON_ESTRELLA, 16, 16, SSD1306_WHITE);
    drawCenteredText("Pirulo & Michus", 28, 1);
    drawCenteredText("Estrella Pepa *", 43, 1);
  }

  display.display();
}

void renderNewAlertScreen(int shakeOffset) {
  display.clearDisplay();
  display.setFont(NULL);
  display.drawRoundRect(2, 2, 124, 60, 6, SSD1306_WHITE);

  // Sobre animado en el centro superior
  display.drawBitmap(56 + shakeOffset, 10, ICON_SOBRE, 16, 16, SSD1306_WHITE);

  drawCenteredText("NUEVO MENSAJE", 31, 1);
  drawCenteredText("DE MICKEY!", 42, 1);
  drawCenteredText("[Presiona el boton]", 53, 1);
  display.display();
}

void renderReadingScreen() {
  display.clearDisplay();
  display.setFont(NULL);

  // Cabecera con el ícono seleccionado por Mickey
  display.drawBitmap(4, 1, getBitmapForIcon(msgIcon), 16, 16, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(25, 5);
  display.print("DE: MICKEY");
  display.drawLine(0, 18, 127, 18, SSD1306_WHITE);

  // Cuerpo del mensaje con fuente suave FreeSans9pt7b
  drawWrappedMessage(msgText, 3, 33, 125);

  display.display();
}

// ============================================================================
// 6. ANIMACIONES DEL ANILLO DE 8 LEDs WS2812B
// ============================================================================
void updateLedRing() {
  uint32_t colRed     = ring.Color(235, 15, 45);   // Rojo favorito de ella
  uint32_t colEmerald = ring.Color(16, 185, 129);  // Verde de su relación
  uint32_t colOff     = ring.Color(0, 0, 0);

  if (currentState == STATE_IDLE) {
    // Luz ambiental muy tenue en verde esmeralda (1 solo LED respirando suave)
    ring.clear();
    uint8_t breath = (uint8_t)(12 + 18 * sin(animStep * 0.08));
    ring.setPixelColor(0, ring.Color(0, breath, breath / 2));
    ring.show();
    return;
  }

  if (currentState == STATE_READING_MSG) {
    // Confirmación de lectura: todos los LEDs fijos en verde esmeralda suave
    for (int i = 0; i < LED_COUNT; i++) {
      ring.setPixelColor(i, ring.Color(10, 95, 60));
    }
    ring.show();
    return;
  }

  // STATE_NEW_ALERT: Ejecuta el efecto seleccionado desde la web
  if (msgEffect == "corazon_rojo") {
    // Pulso rojo intenso estilo Minnie
    float wave = pow(sin((animStep % 14) * PI / 14.0), 2);
    uint8_t r = (uint8_t)(25 + wave * 225);
    for (int i = 0; i < LED_COUNT; i++) ring.setPixelColor(i, ring.Color(r, 0, r / 8));

  } else if (msgEffect == "verde_fijo") {
    // Verde esmeralda Semper Tecum con respiración suave
    float wave = 0.5 + 0.5 * sin(animStep * 0.2);
    uint8_t g = (uint8_t)(40 + wave * 180);
    for (int i = 0; i < LED_COUNT; i++) ring.setPixelColor(i, ring.Color(0, g, g / 2));

  } else if (msgEffect == "arcoiris") {
    // Rueda arcoíris festiva
    for (int i = 0; i < LED_COUNT; i++) {
      uint16_t hue = (animStep * 900 + i * (65536L / LED_COUNT)) & 0xFFFF;
      ring.setPixelColor(i, ring.gamma32(ring.ColorHSV(hue, 255, 180)));
    }

  } else {
    // Por defecto ("rojo_verde"): Latido alternado Rojo y Verde
    bool isRedTurn = ((animStep / 12) % 2 == 0);
    float wave = pow(sin((animStep % 12) * PI / 12.0), 2);
    uint8_t intensity = (uint8_t)(25 + wave * 220);
    uint32_t c = isRedTurn ? ring.Color(intensity, 0, intensity / 6)
                           : ring.Color(0, intensity, intensity / 2);
    for (int i = 0; i < LED_COUNT; i++) ring.setPixelColor(i, c);
  }

  ring.show();
}

// ============================================================================
// 7. COMUNICACIÓN CON FIREBASE REALTIME DATABASE (GET Y PATCH)
// ============================================================================
void fetchFirebaseMessage() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure(); // Evita problemas con certificados raíz en ESP32

  HTTPClient http;
  String url = FIREBASE_DB_URL + FIREBASE_NODE;

  if (http.begin(client, url)) {
    int httpCode = http.GET();
    if (httpCode == HTTP_CODE_OK) {
      String payload = http.getString();
      if (payload != "null" && payload.length() > 4) {
        StaticJsonDocument<512> doc;
        DeserializationError err = deserializeJson(doc, payload);
        if (!err) {
          String newMsg    = doc["mensaje"] | "Semper Tecum";
          String newIcon   = doc["icono"]   | "corazon";
          String newEffect = doc["efecto"]  | "rojo_verde";
          bool   isRead    = doc["leido"]   | true;
          long   newId     = doc["id"]      | 0L;

          msgText   = newMsg;
          msgIcon   = newIcon;
          msgEffect = newEffect;
          msgRead   = isRead;

          // Si llega un mensaje nuevo sin leer, activa la alerta visual
          if (!msgRead && newId != lastMsgId) {
            lastMsgId = newId;
            currentState = STATE_NEW_ALERT;
          } else if (!msgRead && currentState == STATE_IDLE) {
            currentState = STATE_NEW_ALERT;
          }
        }
      }
    }
    http.end();
  }
}

void markMessageAsReadInFirebase() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  String url = FIREBASE_DB_URL + FIREBASE_NODE;

  if (http.begin(client, url)) {
    http.addHeader("Content-Type", "application/json");
    http.PATCH("{\"leido\":true}");
    http.end();
  }
}

// ============================================================================
// 8. SETUP Y LOOP PRINCIPAL
// ============================================================================
void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Iniciar anillo WS2812B
  ring.begin();
  ring.setBrightness(LED_BRIGHTNESS);
  ring.clear();
  ring.show();

  // Iniciar OLED SSD1306
  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
    Serial.println(F("Error iniciando pantalla OLED SSD1306"));
    for (;;);
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  drawCenteredText("SEMPER TECUM", 18, 1);
  drawCenteredText("Conectando Wi-Fi...", 36, 1);
  display.display();

  // Conectar a Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int retryCount = 0;
  while (WiFi.status() != WL_CONNECTED && retryCount < 30) {
    ring.setPixelColor(retryCount % LED_COUNT, ring.Color(16, 185, 129));
    ring.show();
    delay(350);
    ring.clear();
    retryCount++;
  }

  // Sincronizar hora por NTP (UTC-5 Colombia) para el contador de días
  configTime(-5 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  display.clearDisplay();
  if (WiFi.status() == WL_CONNECTED) {
    drawCenteredText("Wi-Fi Conectado!", 22, 1);
    drawCenteredText("Listo para Minnie <3", 38, 1);
  } else {
    drawCenteredText("Sin Wi-Fi :(", 22, 1);
    drawCenteredText("Revisa clave/antena", 38, 1);
  }
  display.display();
  delay(1500);

  fetchFirebaseMessage();
  renderIdleScreen();
}

void loop() {
  unsigned long now = millis();

  // 1. Lectura del pulsador táctil con antirrebote
  int reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonReading) {
    lastDebounceTime = now;
  }

  if ((now - lastDebounceTime) > DEBOUNCE_DELAY) {
    if (reading != buttonState) {
      buttonState = reading;
      if (buttonState == LOW) {
        // Pulsación detectada
        if (currentState == STATE_NEW_ALERT) {
          currentState = STATE_READING_MSG;
          msgRead = true;
          readStartMillis = now;
          renderReadingScreen();
          updateLedRing();
          markMessageAsReadInFirebase();
        } else if (currentState == STATE_READING_MSG) {
          currentState = STATE_IDLE;
          renderIdleScreen();
        } else {
          // En reposo, el botón permite alternar manualmente entre las 3 pantallas
          idlePage = (idlePage + 1) % 3;
          renderIdleScreen();
        }
      }
    }
  }
  lastButtonReading = reading;

  // 2. Consultar Firebase periódicamente
  if (now - lastPollMillis >= POLL_INTERVAL_MS) {
    lastPollMillis = now;
    fetchFirebaseMessage();
  }

  // 3. Control de tiempos de pantalla según el estado
  if (currentState == STATE_READING_MSG && (now - readStartMillis >= READ_DISPLAY_TIME_MS)) {
    currentState = STATE_IDLE;
    renderIdleScreen();
  }

  if (currentState == STATE_IDLE && (now - lastIdleFlipMillis >= 8000)) {
    lastIdleFlipMillis = now;
    idlePage = (idlePage + 1) % 3;
    renderIdleScreen();
  }

  // 4. Actualizar animaciones del anillo WS2812B y del sobre en alerta
  if (now - lastAnimMillis >= 95) {
    lastAnimMillis = now;
    animStep++;
    updateLedRing();

    if (currentState == STATE_NEW_ALERT) {
      int shake = (animStep % 4 == 0) ? -2 : ((animStep % 4 == 2) ? 2 : 0);
      renderNewAlertScreen(shake);
    }
  }
}