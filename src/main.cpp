// Projeto CanSat com ESP32 - Modo AP + RTOS (TaskScheduler)
// Sensores: BME280, GUVAS12SD, MQ135
// Armazenamento: LittleFS em CSV
// Comunicação: HTTP (modo AP) com endpoint /live para envio a cada 200ms

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <Adafruit_BME280.h>
#include <LittleFS.h>
#include <TaskScheduler.h>

#define SEALEVELPRESSURE_HPA (1013.25)
#define UV_PIN 34
#define MQ135_PIN 35
#define LED_PIN 2
#define I2C_SDA 21
#define I2C_SCL 22

Adafruit_BME280 bme;
WebServer server(80);
Scheduler ts;

// Variáveis globais
float temperature, humidity, pressure, uvIndex, airQuality, altitude;
String lastDataLine = "";
bool collecting = false;

// Buffer para escrita em lote
#define BUFFER_SIZE 10
String dataBuffer[BUFFER_SIZE];
int bufferIndex = 0;

// Prototipação de tarefas
void readSensorsCallback();
void saveToFSCallback();
void sendToAppCallback();
void blinkLEDFunc();

Task tReadSensors(0, TASK_FOREVER, &readSensorsCallback, &ts); // Coleta o mais rápido possível
Task tSaveToFS(0, TASK_FOREVER, &saveToFSCallback, &ts);
Task tSendToApp(500, TASK_FOREVER, &sendToAppCallback, &ts);
Task tBlinkLED(1000, TASK_FOREVER, &blinkLEDFunc, &ts);

// Setup da rede WiFi no modo AP
const char* ssid = "CanSat";
const char* password = "12345678";

// IP estático para o AP
IPAddress local_IP(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

void startAP() {
  WiFi.softAPConfig(local_IP, gateway, subnet);
  WiFi.softAP(ssid, password);
  IPAddress IP = WiFi.softAPIP();
  Serial.print("AP iniciado. IP: ");
  Serial.println(IP);
}

// Endpoints HTTP
void handleStart() {
  if (!collecting) {
    collecting = true;
    tReadSensors.enable();
    tSaveToFS.enable();
    tSendToApp.enable();
    server.send(200, "text/plain", "");
  } else {
    server.send(200, "text/plain", "");
  }
}

void handleStop() {
  if (collecting) {
    collecting = false;
    tReadSensors.disable();
    tSaveToFS.disable();
    tSendToApp.disable();
    // Envia último pacote zerado
    String payload = "0,0,0,0,0,0,0";
    server.send(200, "text/plain", ""); // resposta vazia para o request
    // Opcional: pode-se acionar um mecanismo para o app buscar o /live logo após o stop
  } else {
    server.send(200, "text/plain", "");
  }
}

void handleDownload() {
  File file = LittleFS.open("/data.csv", "r");
  if (!file) {
    server.send(500, "text/plain", "");
    return;
  }
  server.streamFile(file, "text/csv");
  file.close();
}

void handleLive() {
  String payload;
  if (collecting) {
    unsigned long seconds = millis() / 1000;
    payload = String(seconds) + "," +
             String(altitude, 2) + "," +
             String(temperature, 2) + "," +
             String(pressure, 2) + "," +
             String(humidity, 2) + "," +
             String(uvIndex, 2) + "," +
             String(airQuality, 2);
  } else {
    payload = "0,0,0,0,0,0,0";
  }
  server.send(200, "text/plain", payload);
}

void handleDelete() {
  if (LittleFS.remove("/data.csv")) {
    server.send(200, "text/plain", "");
  } else {
    server.send(500, "text/plain", "");
  }
}

void setupRoutes() {
  server.on("/start", handleStart);
  server.on("/stop", handleStop);
  server.on("/download", handleDownload);
  server.on("/live", handleLive);
  server.on("/delete", handleDelete);
  server.begin();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // Inicializa I2C e BME280
  Wire.begin(I2C_SDA, I2C_SCL);
  if (!bme.begin(0x76)) {
    //Serial.println("Erro ao iniciar BME280");
    while (1);
  }

  // Inicializa LittleFS
  if (!LittleFS.begin(true)) {
    //Serial.println("Erro ao montar LittleFS");
    while (1);
  }

  // Inicia rede WiFi em AP
  startAP();

  // Configura rotas HTTP
  setupRoutes();

  // Adiciona tarefas
  ts.addTask(tReadSensors);
  ts.addTask(tSaveToFS);
  ts.addTask(tSendToApp);
  ts.addTask(tBlinkLED);
  tBlinkLED.enable();
}

void loop() {
  ts.execute();
  server.handleClient();
}

// Tarefa: leitura dos sensores
void readSensorsCallback() {
  temperature = bme.readTemperature();
  humidity = bme.readHumidity();
  pressure = bme.readPressure() / 100.0F;
  altitude = bme.readAltitude(SEALEVELPRESSURE_HPA);

  int uvRaw = analogRead(UV_PIN);
  uvIndex = (uvRaw / 4095.0) * 15.0;

  int mqRaw = analogRead(MQ135_PIN);
  airQuality = mqRaw / 4095.0 * 100.0;

  lastDataLine = String(millis()) + "," +
                 String(altitude, 2) + "," +
                 String(temperature, 2) + "," +
                 String(humidity, 2) + "," +
                 String(pressure, 2) + "," +
                 String(uvIndex, 2) + "," +
                 String(airQuality, 2);

  // Adiciona ao buffer
  if (lastDataLine.length() > 0 && bufferIndex < BUFFER_SIZE) {
    dataBuffer[bufferIndex++] = lastDataLine;
  }
}

// Tarefa: salvar CSV
void saveToFSCallback() {
  static bool headerWritten = false;
  if (bufferIndex == 0) return; // Nada para salvar
  File file = LittleFS.open("/data.csv", FILE_APPEND);
  if (file) {
    if (!headerWritten && file.size() == 0) {
      file.println("millis,altitude,temperature,humidity,pressure,uvIndex,airQuality");
      headerWritten = true;
    }
    for (int i = 0; i < bufferIndex; i++) {
      file.println(dataBuffer[i]);
    }
    bufferIndex = 0; // Limpa o buffer
    file.close();
  }
}

// Tarefa: enviar para o app via polling HTTP
void sendToAppCallback() {
  
}

// Tarefa: piscar LED
void blinkLEDFunc() {
  digitalWrite(LED_PIN, !digitalRead(LED_PIN));
}
