#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>
#include <ctype.h>

#include <MAX30105.h>
#include "spo2_algorithm.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ==========================================
// 1. CONFIGURACION
// ==========================================

const char* ssid = "Tec-IoT"; 
const char* password = "spotless.magnetic.bridge"; 

const char* URL_ACEL =
  "http://10.48.65.108/prueba/insertarAceleracion.php";

const char* URL_ALERTA =
  "http://10.48.65.108/prueba/insertarAlerta.php";

const char* URL_FRECUENCIA =
  "http://10.48.65.108/prueba/insertarFrecuencia.php";

const char* URL_OXIMETRIA =
  "http://10.48.65.108/prueba/insertarOximetria.php";

const char* URL_TEMP =
  "http://10.48.65.108/prueba/insertarTemperatura.php";
  
const char* DEVICE_ID = "eq01";
const int ID_WEARABLE = 1;
const int ID_SENSOR_ACEL = 2;
const int ID_SENSOR_VITALES = 1;
const int ID_SENSOR_TEMP = 3;

// ==========================================
// 2. INTERVALOS Y UMBRALES
// ==========================================

const float UMBRAL_IMPACTO = 6.0;
const float UMBRAL_REARME = 4.5;
const float UMBRAL_CAIDA_LIBRE = 0.5;

// NUEVOS UMBRALES PARA TEMPERATURA SUPERFICIAL (PIEL)
const float OFFSET_TEMP = 0.0; 
const float UMBRAL_HIPOTERMIA = 30.0; 
const float UMBRAL_FIEBRE = 38.0; 

const unsigned long INTERVALO_ACEL = 15000;
const unsigned long INTERVALO_BPM = 10000;
const unsigned long INTERVALO_SPO2 = 12000;
const unsigned long INTERVALO_TEMP = 30000; // Cámbialo a 5000 para la expo

const unsigned long ENFRIAMIENTO = 30000;

const int NUEVAS_MUESTRAS = 25;

// ==========================================
// 3. HARDWARE
// ==========================================

const byte MPU = 0x68;
const byte TEMP_ADDR = 0x48;

#define OLED_ADDR 0x3C
#define ANCHO 128
#define ALTO 64

MAX30105 particleSensor;
Adafruit_SSD1306 display(ANCHO, ALTO, &Wire, -1);

SemaphoreHandle_t mutexI2C;
QueueHandle_t colaEventos;

struct Evento {
  int tipo;
  float valor;
};

// ==========================================
// 4. VARIABLES
// ==========================================

volatile float aceleracionActual = 1.0;
volatile bool tieneAceleracion = false;
volatile bool pausaGlobal = false;
volatile bool impactoBloqueado = false;

float temperaturaAjustada = 0;
bool tieneTemperatura = false;
unsigned long ultimoPayload = 0;

uint32_t irBuffer[BUFFER_SIZE];
uint32_t redBuffer[BUFFER_SIZE];

int muestras = 0;
int muestrasNuevas = 0;

bool ventanaLista = false;
bool dedoDetectado = false;

int32_t spo2 = 0;
int32_t bpm = 0;

int8_t validSPO2 = 0;
int8_t validBPM = 0;

float bpmActual = 0;
float spo2Actual = 0;

bool tieneBPM = false;
bool tieneSpO2 = false;

bool bpmPendiente = false;
bool spo2Pendiente = false;
bool tempPendiente = false;

int anomaliasBPM = 0;
int anomaliasSpO2 = 0;

bool alertaBPMEnviada = false;
bool alertaSpO2Enviada = false;
bool alertaTempEnviada = false; // Hipotermia
bool alertaFiebreEnviada = false;

bool primerImpacto = false;

unsigned long ultimoImpacto = 0;
unsigned long ultimaAlertaBPM = 0;
unsigned long ultimaAlertaSpO2 = 0;
unsigned long ultimaAlertaTemp = 0;
unsigned long ultimaAlertaFiebre = 0;

unsigned long siguienteBPM = 0;
unsigned long siguienteSpO2 = 0;
unsigned long siguienteAcel = 0;
unsigned long siguienteTemp = 0;

unsigned long ultimaLecturaTemp = 0;
unsigned long ultimaPantalla = 0;

bool mostrarAlerta = false;
String mensajeAlerta = "";
unsigned long inicioAlertaVisual = 0;

int pantallaActual = 0;

// ==========================================
// 5. WIFI
// ==========================================

void conectarWiFi() {

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);

  WiFi.begin(ssid, password);

  Serial.print("CONECTANDO WIFI");

  unsigned long inicio = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - inicio < 15000) {

    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("\nWIFI CONECTADO");
    Serial.println(WiFi.localIP());
    configTime(0, 0, "pool.ntp.org", "time.google.com");

  } else {

    Serial.println("\nWIFI NO CONECTADO");
  }
}

void reconectarWiFi() {

  static unsigned long ultimoIntento = 0;

  if (WiFi.status() == WL_CONNECTED) return;

  if (millis() - ultimoIntento < 5000) return;

  ultimoIntento = millis();

  WiFi.reconnect();
}

// ==========================================
// 6. CODIFICAR URL
// ==========================================

String codificarURL(const String& texto) {

  String resultado;
  const char hex[] = "0123456789ABCDEF";

  for (int i = 0; i < texto.length(); i++) {

    unsigned char c = texto[i];

    if (isalnum(c) || c == '-' || c == '_' ||
        c == '.' || c == '~') {

      resultado += (char)c;

    } else {

      resultado += '%';
      resultado += hex[c >> 4];
      resultado += hex[c & 15];
    }
  }

  return resultado;
}

// ==========================================
// 7. PETICIONES GET
// ==========================================

int peticionGET(
  const String& url,
  String& respuesta,
  const char* nombre
) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.print(nombre);
    Serial.println(": WIFI DESCONECTADO");

    return -100;
  }

  WiFiClient cliente;
  HTTPClient http;

  http.setConnectTimeout(3000);
  http.setTimeout(7000);

  if (!http.begin(cliente, url)) return -1;

  delay(50);

  int codigo = http.GET();

  respuesta = "";

  if (codigo > 0) {

    respuesta = http.getString();

  } else {

    Serial.print(nombre);
    Serial.print(" ERROR: ");
    Serial.println(http.errorToString(codigo));
  }

  Serial.print(nombre);
  Serial.print(" HTTP: ");
  Serial.println(codigo);

  http.end();

  return codigo;
}

// ==========================================
// 8. MPU6050
// ==========================================

bool iniciarMPU() {

  Wire.beginTransmission(MPU);

  if (Wire.endTransmission() != 0)
    return false;

  Wire.beginTransmission(MPU);
  Wire.write(0x6B);
  Wire.write(0x00);

  if (Wire.endTransmission() != 0)
    return false;

  delay(100);

  Wire.beginTransmission(MPU);
  Wire.write(0x1A);
  Wire.write(0x03);
  Wire.endTransmission();

  Wire.beginTransmission(MPU);
  Wire.write(0x19);
  Wire.write(0x09);
  Wire.endTransmission();

  Wire.beginTransmission(MPU);
  Wire.write(0x1C);
  Wire.write(0x10);

  return Wire.endTransmission() == 0;
}

bool leerMPU(float &g) {

  if (xSemaphoreTake(mutexI2C, pdMS_TO_TICKS(5)) != pdTRUE)
    return false;

  Wire.beginTransmission(MPU);
  Wire.write(0x3B);

  if (Wire.endTransmission(false) != 0) {

    xSemaphoreGive(mutexI2C);
    return false;
  }

  if (Wire.requestFrom(MPU, (uint8_t)6) != 6) {

    xSemaphoreGive(mutexI2C);
    return false;
  }

  int16_t x = (Wire.read() << 8) | Wire.read();
  int16_t y = (Wire.read() << 8) | Wire.read();
  int16_t z = (Wire.read() << 8) | Wire.read();

  xSemaphoreGive(mutexI2C);

  float ax = x / 4096.0;
  float ay = y / 4096.0;
  float az = z / 4096.0;

  g = sqrtf(ax * ax + ay * ay + az * az);

  return true;
}

// ==========================================
// 9. TAREA MPU6050
// ==========================================

void tareaMPU(void *parameter) {

  unsigned long ultimaLectura = 0;
  unsigned long inicioCaida = 0;

  int estadoCaida = 0;

  while (true) {

    if (pausaGlobal) {

      vTaskDelay(1);
      continue;
    }

    unsigned long ahora = millis();

    if (ahora - ultimaLectura < 10) {

      vTaskDelay(1);
      continue;
    }

    ultimaLectura = ahora;

    float g;

    if (!leerMPU(g)) {

      vTaskDelay(1);
      continue;
    }

    aceleracionActual = g;
    tieneAceleracion = true;

    if (g < UMBRAL_REARME) {
      impactoBloqueado = false;
    }

    if (estadoCaida == 0 && g < UMBRAL_CAIDA_LIBRE) {

      estadoCaida = 1;
      inicioCaida = ahora;

    } else if (estadoCaida == 1 &&
               g >= UMBRAL_CAIDA_LIBRE) {

      if (ahora - inicioCaida >= 200)
        estadoCaida = 2;
      else
        estadoCaida = 0;

    } else if (estadoCaida == 2 &&
               ahora - inicioCaida > 1700) {

      estadoCaida = 0;
    }

    if (g >= UMBRAL_IMPACTO &&
        !impactoBloqueado) {

      bool enfriamiento =
        !primerImpacto ||
        ahora - ultimoImpacto >= ENFRIAMIENTO;

      impactoBloqueado = true;

      if (enfriamiento) {

        Evento evento;

        evento.tipo = estadoCaida == 2 ? 3 : 2;
        evento.valor = g;

        pausaGlobal = true;

        if (xQueueSendToFront(
          colaEventos, &evento, 0
        ) == pdTRUE) {

          ultimoImpacto = ahora;
          primerImpacto = true;

          Serial.println("IMPACTO DETECTADO");
          Serial.println("PAUSA GLOBAL");

        } else {

          pausaGlobal = false;

          Serial.println("ERROR EN COLA DE IMPACTO");
        }
      }

      estadoCaida = 0;
    }

    vTaskDelay(1);
  }
}

// ==========================================
// 10. GUARDAR ACELERACION
// ==========================================

bool guardarAceleracion(float valor) {

  String respuesta;

  String url = String(URL_ACEL) +
    "?valor=" + String(valor, 3) +
    "&sensor=" + String(ID_SENSOR_ACEL);

  int codigo = peticionGET(
    url, respuesta, "ACELERACION"
  );

  return codigo == 200 &&
    (respuesta.indexOf("Aceleracion guardada correctamente") >= 0 ||
     respuesta.indexOf("\"guardado\":true") >= 0);
}

// ==========================================
// 11. GUARDAR FRECUENCIA
// ==========================================

bool guardarFrecuencia(float valor) {

  String respuesta;

  String url = String(URL_FRECUENCIA) +
    "?valor=" + String(valor, 0) +
    "&sensor=" + String(ID_SENSOR_VITALES);

  int codigo = peticionGET(
    url, respuesta, "FRECUENCIA"
  );

  return codigo == 200 &&
    respuesta.indexOf("\"guardado\":true") >= 0;
}

// ==========================================
// 12. GUARDAR OXIMETRIA
// ==========================================

bool guardarOximetria(float valor) {

  String respuesta;

  String url = String(URL_OXIMETRIA) +
    "?valor=" + String(valor, 0) +
    "&sensor=" + String(ID_SENSOR_VITALES);

  int codigo = peticionGET(
    url, respuesta, "OXIMETRIA"
  );

  return codigo == 200 &&
    respuesta.indexOf("\"guardado\":true") >= 0;
}

// ==========================================
// 13. GUARDAR TEMPERATURA AJUSTADA
// ==========================================

bool guardarTemperatura(float valor) {

  String respuesta;

  String url = String(URL_TEMP) +
    "?valor=" + String(valor, 2) +
    "&sensor=" + String(ID_SENSOR_TEMP);

  int codigo = peticionGET(
    url, respuesta, "TEMPERATURA"
  );

  return codigo == 200 &&
    (respuesta.indexOf("Datos guardados correctamente") >= 0 ||
     respuesta.indexOf("\"guardado\":true") >= 0);
}

// ==========================================
// 14. ENVIAR ALERTA Y NOTIFY
// ==========================================

bool enviarAlerta(
  String causa,
  String mensaje,
  int prioridad
) {

  bool pausaAnterior = pausaGlobal;

  pausaGlobal = true;

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("ALERTA: WIFI DESCONECTADO");

    pausaGlobal = pausaAnterior;
    return false;
  }

  WiFiClient cliente;
  HTTPClient http;

  http.setConnectTimeout(3000);
  http.setTimeout(12000);

  if (!http.begin(cliente, URL_ALERTA)) {

    pausaGlobal = pausaAnterior;
    return false;
  }

  http.addHeader(
    "Content-Type",
    "application/x-www-form-urlencoded"
  );

  String datos =
    "idWearable=" + String(ID_WEARABLE) +
    "&causa=" + codificarURL(causa) +
    "&prioridad=" + String(prioridad) +
    "&mensaje=" + codificarURL(mensaje);

  Serial.println("ENVIANDO ALERTA...");

  int codigo = http.POST(datos);

  String respuesta = "";

  if (codigo > 0) {

    respuesta = http.getString();

    Serial.println("RESPUESTA PHP:");
    Serial.println(respuesta);

  } else {

    Serial.print("ERROR ALERTA: ");
    Serial.println(http.errorToString(codigo));
  }

  Serial.print("HTTP ALERTA: ");
  Serial.println(codigo);

  bool guardado =
    codigo == 200 &&
    respuesta.indexOf("\"guardado\":true") >= 0;

  if (guardado) {

    if (respuesta.indexOf("\"ntfy\":true") >= 0 ||
        respuesta.indexOf("\"notificado\":true") >= 0) {

      Serial.println("NTFY CONFIRMADO");

    } else {

      Serial.println("ALERTA GUARDADA; NTFY NO CONFIRMADO");
    }

  } else {

    Serial.println("ERROR GUARDANDO ALERTA");
  }

  http.end();

  pausaGlobal = pausaAnterior;

  return guardado;
}

// ==========================================
// 15. PROCESAR IMPACTO
// ==========================================

void procesarImpacto() {

  Evento evento;

  if (xQueueReceive(
    colaEventos, &evento, 0
  ) != pdTRUE) {

    pausaGlobal = false;
    return;
  }

  Serial.println("==============================");
  Serial.println("PROCESANDO IMPACTO");

  String causa =
    evento.tipo == 3 ? "Caida" : "Impacto";

  String mensaje =
    causa + " detectado: " +
    String(evento.valor, 2) + " g";

  Serial.print("EVENTO: ");
  Serial.println(mensaje);

  bool guardado = guardarAceleracion(evento.valor);

  Serial.println(
    guardado ? "IMPACTO REGISTRADO" :
               "ERROR REGISTRANDO IMPACTO"
  );
  
  vTaskDelay(pdMS_TO_TICKS(1000)); 
  
  bool alerta = enviarAlerta(
    causa,
    mensaje,
    evento.tipo == 3 ? 4 : 3
  );

  Serial.println(
    alerta ? "ALERTA REGISTRADA" :
             "ALERTA NO CONFIRMADA"
  );

  mostrarAlerta = true;

  mensajeAlerta =
    evento.tipo == 3 ? "CAIDA DETECTADA" :
                       "IMPACTO FUERTE";

  inicioAlertaVisual = millis();

  Serial.println("REANUDANDO MEDICIONES");
  Serial.println("==============================");

  pausaGlobal = false;
}

// ==========================================
// 16. TEMPERATURA
// ==========================================

bool leerTemperatura(float &temp) {

  if (xSemaphoreTake(
    mutexI2C, pdMS_TO_TICKS(50) 
  ) != pdTRUE) return false;

  Wire.beginTransmission(TEMP_ADDR);
  Wire.write(0x07); 

  if (Wire.endTransmission(false) != 0) {

    xSemaphoreGive(mutexI2C);
    return false;
  }

  if (Wire.requestFrom(
    TEMP_ADDR, (uint8_t)2
  ) != 2) {

    xSemaphoreGive(mutexI2C);
    return false;
  }

  uint8_t msb = Wire.read();
  uint8_t lsb = Wire.read();

  xSemaphoreGive(mutexI2C);

  int16_t raw = (int16_t)((msb << 8) | lsb);

  temp = ((raw * 0.02) - 273.15);

  return true;
}

void actualizarTemperatura() {

  unsigned long ahora = millis();

  if (ahora - ultimaLecturaTemp < INTERVALO_TEMP)
    return;

  ultimaLecturaTemp = ahora;

  float temperatura;

  if (!leerTemperatura(temperatura))
    return;

  temperaturaAjustada = temperatura + OFFSET_TEMP;
  tieneTemperatura = true;

  // IMPORTANTE: Dejamos marcado que hay un pendiente para guardar en la BD
  tempPendiente = true; 

  Serial.print("TEMPERATURA PIEL: ");
  Serial.println(temperaturaAjustada, 2);

  // ==========================================
  // FILTRO Y ALERTAS DE TEMPERATURA
  // ==========================================
  
  // Filtro: Si es menor a 25 grados, es el ambiente. No marcamos hipotermia.
  if (temperaturaAjustada < 25.0) {
    Serial.println("Temp ambiente detectada (sin contacto). Omitiendo alerta.");
    alertaTempEnviada = false;
    alertaFiebreEnviada = false;
    return; // Salimos de la función, pero el dato ya se guardará en la BD
  }

  // Hipotermia (entre 25.0 y 30.0 grados)
  if (temperaturaAjustada <= UMBRAL_HIPOTERMIA) {
    if (!alertaTempEnviada || ahora - ultimaAlertaTemp >= ENFRIAMIENTO) {
      ultimaAlertaTemp = ahora;
      alertaTempEnviada = true;
      
      enviarAlerta(
        "Hipotermia",
        "Temperatura baja: " + String(temperaturaAjustada, 1) + " C",
        4 
      );
    }
    alertaFiebreEnviada = false; 
    
  } 
  // Fiebre (38.0 grados o más)
  else if (temperaturaAjustada >= UMBRAL_FIEBRE) {
    if (!alertaFiebreEnviada || ahora - ultimaAlertaFiebre >= ENFRIAMIENTO) {
      ultimaAlertaFiebre = ahora;
      alertaFiebreEnviada = true;
      
      enviarAlerta(
        "Fiebre",
        "Temperatura alta: " + String(temperaturaAjustada, 1) + " C",
        5 
      );
    }
    alertaTempEnviada = false; 
    
  } 
  // Rango normal (30.1 a 37.9)
  else {
    alertaTempEnviada = false;
    alertaFiebreEnviada = false;
  }
}

// ==========================================
// 17. MAX30102: VENTANA MOVIL
// ==========================================

void calcularVitales() {

  maxim_heart_rate_and_oxygen_saturation(
    irBuffer,
    BUFFER_SIZE,
    redBuffer,
    &spo2,
    &validSPO2,
    &bpm,
    &validBPM
  );

  bool bpmValido =
    validBPM == 1 &&
    bpm >= 40 &&
    bpm <= 180;

  bool spo2Valido =
    validSPO2 == 1 &&
    spo2 >= 70 &&
    spo2 <= 100;

  Serial.println("------------------------------");

  if (bpmValido) {

    bpmActual = bpm;
    tieneBPM = true;
    bpmPendiente = true;

    Serial.print("FRECUENCIA: ");
    Serial.print(bpmActual);
    Serial.println(" BPM");

    if (bpmActual < 50 || bpmActual > 120) {

      anomaliasBPM++;

      Serial.print("ANOMALIAS BPM: ");
      Serial.println(anomaliasBPM);

      if (anomaliasBPM >= 2 &&
          (!alertaBPMEnviada ||
           millis() - ultimaAlertaBPM >= ENFRIAMIENTO)) {

        ultimaAlertaBPM = millis();
        alertaBPMEnviada = true;
        anomaliasBPM = 0;

        enviarAlerta(
          "Pulso",
          "Frecuencia cardiaca: " +
          String(bpmActual, 0) + " BPM",
          3
        );

        return;
      }

    } else {

      anomaliasBPM = 0;
      alertaBPMEnviada = false;
    }

  } else {

    Serial.println("FRECUENCIA: SIN LECTURA VALIDA");
    anomaliasBPM = 0;
  }

  if (spo2Valido) {

    spo2Actual = spo2;
    tieneSpO2 = true;
    spo2Pendiente = true;

    Serial.print("OXIMETRIA: ");
    Serial.print(spo2Actual);
    Serial.println(" %");

    if (spo2Actual < 95) {

      anomaliasSpO2++;

      Serial.print("ANOMALIAS SPO2: ");
      Serial.println(anomaliasSpO2);

      if (anomaliasSpO2 >= 2 &&
          (!alertaSpO2Enviada ||
           millis() - ultimaAlertaSpO2 >= ENFRIAMIENTO)) {

        ultimaAlertaSpO2 = millis();
        alertaSpO2Enviada = true;
        anomaliasSpO2 = 0;

        enviarAlerta(
          "SpO2",
          "Saturacion de oxigeno: " +
          String(spo2Actual, 0) + "%",
          4
        );

        return;
      }

    } else {

      anomaliasSpO2 = 0;
      alertaSpO2Enviada = false;
    }

  } else {

    Serial.println("OXIMETRIA: SIN LECTURA VALIDA");
    anomaliasSpO2 = 0;
  }

  Serial.println("------------------------------");
}

// ==========================================
// 18. RECOLECTAR MUESTRAS MAX30102
// ==========================================

void actualizarMAX() {

  if (pausaGlobal) return;

  if (xSemaphoreTake(
    mutexI2C, pdMS_TO_TICKS(10)
  ) != pdTRUE) return;

  particleSensor.check();

  bool calcular = false;

  while (particleSensor.available()) {

    uint32_t ir = particleSensor.getIR();
    uint32_t red = particleSensor.getRed();

    particleSensor.nextSample();

    if (ir < 30000) {

      muestras = 0;
      muestrasNuevas = 0;
      ventanaLista = false;

      if (dedoDetectado)
        Serial.println("DEDO RETIRADO");

      dedoDetectado = false;

      continue;
    }

    dedoDetectado = true;

    if (muestras < BUFFER_SIZE) {

      irBuffer[muestras] = ir;
      redBuffer[muestras] = red;

      muestras++;

      if (muestras == BUFFER_SIZE) {

        ventanaLista = true;
        muestrasNuevas = 0;
        calcular = true;
      }

    } else {

      memmove(
        irBuffer,
        irBuffer + 1,
        (BUFFER_SIZE - 1) * sizeof(uint32_t)
      );

      memmove(
        redBuffer,
        redBuffer + 1,
        (BUFFER_SIZE - 1) * sizeof(uint32_t)
      );

      irBuffer[BUFFER_SIZE - 1] = ir;
      redBuffer[BUFFER_SIZE - 1] = red;

      muestrasNuevas++;

      if (muestrasNuevas >= NUEVAS_MUESTRAS) {

        muestrasNuevas = 0;
        calcular = true;
      }
    }
  }

  xSemaphoreGive(mutexI2C);

  if (calcular && ventanaLista && !pausaGlobal) {

    calcularVitales();
  }
}

// ==========================================
// 19. ENVIAR SIGNOS VITALES POR SEPARADO
// ==========================================

void enviarVitalesPendientes() {

  unsigned long ahora = millis();

  if (bpmPendiente && ahora >= siguienteBPM) {

    Serial.println("GUARDANDO FRECUENCIA...");

    bool guardado = guardarFrecuencia(bpmActual);

    if (guardado) {

      bpmPendiente = false;
      Serial.println("FRECUENCIA GUARDADA");

    } else {

      Serial.println("FRECUENCIA PENDIENTE");
    }

    siguienteBPM = millis() + INTERVALO_BPM;

    return;
  }

  if (spo2Pendiente && ahora >= siguienteSpO2) {

    Serial.println("GUARDANDO OXIMETRIA...");

    bool guardado = guardarOximetria(spo2Actual);

    if (guardado) {

      spo2Pendiente = false;
      Serial.println("OXIMETRIA GUARDADA");

    } else {

      Serial.println("OXIMETRIA PENDIENTE");
    }

    siguienteSpO2 = millis() + INTERVALO_SPO2;

    return;
  }
}

// ==========================================
// 20. ENVIOS DE TEMPERATURA Y ACELERACION
// ==========================================

void enviarPendientes() {

  unsigned long ahora = millis();

  if (tempPendiente && ahora >= siguienteTemp) {

    Serial.println("GUARDANDO TEMPERATURA...");

    if (guardarTemperatura(temperaturaAjustada)) {

      tempPendiente = false;
      Serial.println("TEMPERATURA GUARDADA");

    } else {

      Serial.println("TEMPERATURA PENDIENTE");
    }

    siguienteTemp = millis() + INTERVALO_TEMP;

    return;
  }

  if (ahora >= siguienteAcel) {

    Serial.println("GUARDANDO ACELERACION PERIODICA...");

    if (guardarAceleracion(aceleracionActual)) {

      Serial.println("ACELERACION GUARDADA");

    } else {

      Serial.println("ERROR ACELERACION PERIODICA");
    }

    siguienteAcel = millis() + INTERVALO_ACEL;
  }
}

// ==========================================
// 21. OLED
// ==========================================

void mostrarPantalla() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);

  display.setCursor(25, 0);
  display.println("SANITAS");

  display.drawLine(0, 20, 127, 20, SSD1306_WHITE);

  if (mostrarAlerta) {

    display.setTextSize(1);
    display.setCursor(5, 35);
    display.println(mensajeAlerta);

    display.display();
    return;
  }

  display.setTextSize(1);

  if (pantallaActual == 0) {

    display.setCursor(0, 27);
    display.println("SIGNOS VITALES");

    display.setTextSize(2);
    display.setCursor(0, 38);

    if (tieneBPM)
      display.print(bpmActual, 0);
    else
      display.print("--");

    display.setTextSize(1);
    display.print(" BPM");

    display.setCursor(0, 55);
    display.print("SpO2: ");

    if (tieneSpO2)
      display.print(spo2Actual, 0);
    else
      display.print("--");

    display.print("%");

  } else if (pantallaActual == 1) {

    display.setCursor(0, 30);
    display.println("TEMPERATURA PIEL");

    display.setTextSize(2);
    display.setCursor(0, 42);

    display.print(temperaturaAjustada, 1);
    display.print(" C");

  } else {

    display.setCursor(0, 30);
    display.println("ACELERACION");

    display.setTextSize(2);
    display.setCursor(0, 42);

    display.print(aceleracionActual, 2);
    display.print(" g");
  }

  display.display();
}

// ==========================================
// 22. PRUEBA MANUAL NTFY
// ==========================================

void pruebaNotify() {

  if (!Serial.available()) return;

  char comando = Serial.read();

  if (comando == 'T' || comando == 't') {

    Serial.println("PRUEBA NOTIFY");

    enviarAlerta(
      "Prueba",
      "Notificacion de prueba SANITAS",
      2
    );
  }
}

// ==========================================
// PAYLOAD JSON CON LECTURAS REALES
// ==========================================

void imprimirPayload() {
  StaticJsonDocument<256> doc;
  doc["device_id"] = DEVICE_ID;
  doc["ts"] = (uint32_t)time(nullptr);

  if (tieneSpO2) doc["spo2"] = spo2Actual;
  else doc["spo2"] = nullptr;

  if (tieneBPM) doc["hr"] = (int)bpmActual;
  else doc["hr"] = nullptr;

  if (tieneTemperatura) doc["temp_c"] = temperaturaAjustada;
  else doc["temp_c"] = nullptr;

  float acel = aceleracionActual;
  if (tieneAceleracion) doc["accel_g"] = acel;
  else doc["accel_g"] = nullptr;

  doc["alarm"] =
    (tieneSpO2 && spo2Actual < 95) ||
    (tieneBPM && (bpmActual < 50 || bpmActual > 120)) ||
    (tieneTemperatura && (temperaturaAjustada >= UMBRAL_FIEBRE || temperaturaAjustada <= UMBRAL_HIPOTERMIA)) ||
    (tieneAceleracion && acel >= UMBRAL_IMPACTO);

  serializeJson(doc, Serial);
  Serial.println();
}

// ==========================================
// 23. SETUP
// ==========================================

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println("\n===== SANITAS =====");

  Wire.begin(21, 22);
  Wire.setClock(400000);

  mutexI2C = xSemaphoreCreateMutex();
  colaEventos = xQueueCreate(10, sizeof(Evento));

  if (mutexI2C == NULL || colaEventos == NULL) {

    Serial.println("ERROR CREANDO RECURSOS");

    while (true) delay(1000);
  }

  if (!iniciarMPU()) {

    Serial.println("ERROR MPU6050");

    while (true) delay(1000);
  }

  Serial.println("MPU6050 OK");

  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {

    Serial.println("ERROR MAX30102");

    while (true) delay(1000);
  }

  particleSensor.setup(0x1F, 4, 2, 100, 411, 4096);

  particleSensor.setPulseAmplitudeRed(0x1F);
  particleSensor.setPulseAmplitudeIR(0x1F);

  Serial.println("MAX30102 OK");

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {

    Serial.println("ERROR OLED");

    while (true) delay(1000);
  }

  Serial.println("OLED OK");

  conectarWiFi();

  BaseType_t resultado = xTaskCreatePinnedToCore(
    tareaMPU,
    "TareaMPU",
    4096,
    NULL,
    3,
    NULL,
    0
  );

  if (resultado != pdPASS) {

    Serial.println("ERROR TAREA MPU");

    while (true) delay(1000);
  }

  unsigned long ahora = millis();

  siguienteBPM = ahora + 10000;
  siguienteSpO2 = ahora + 12000;
  siguienteAcel = ahora + 15000;
  siguienteTemp = ahora + 30000;

  ultimaLecturaTemp = ahora;
  ultimaPantalla = ahora;

  mostrarPantalla();

  Serial.println("SANITAS INICIADO");
}

// ==========================================
// 24. LOOP
// ==========================================

void loop() {

  reconectarWiFi();

  // Si existe un impacto, procesarlo primero.

  if (pausaGlobal) {

    procesarImpacto();

    vTaskDelay(1 / portTICK_PERIOD_MS);
    return;
  }

  pruebaNotify();

  // MAX30102: adquisicion continua

  actualizarMAX();

  if (pausaGlobal) return;

  // Envio independiente de signos vitales

  enviarVitalesPendientes();

  if (pausaGlobal) return;

  // Temperatura: cada 30 segundos (o lo que tengas en INTERVALO_TEMP)

  actualizarTemperatura();

  if (pausaGlobal) return;

  // Guardar temperatura y aceleracion escalonadamente

  enviarPendientes();

  if (pausaGlobal) return;

  // JSON cada 10 segundos, sin modificar los envios HTTP

  if (millis() - ultimoPayload >= 10000) {
    ultimoPayload = millis();
    imprimirPayload();
  }

  // OLED

  if (millis() - ultimaPantalla >= 3000) {

    ultimaPantalla = millis();

    pantallaActual++;

    if (pantallaActual > 2)
      pantallaActual = 0;

    mostrarPantalla();
  }

  if (mostrarAlerta &&
      millis() - inicioAlertaVisual >= 3000) {

    mostrarAlerta = false;
    mostrarPantalla();
  }

  vTaskDelay(1 / portTICK_PERIOD_MS);
}