#include <WiFi.h>
#include <PubSubClient.h>
#include <Stepper.h>

// --- КОНФИГУРАЦИЯ (Промени тези данни с твоите) ---
const char* ssid = "iPhone";
const char* password = "Gaga1234";
const char* mqtt_server = "172.20.10.2";

#define LDR_PIN 34
#define LED_PIN 26 // Пин D26 отдясно

const int stepsPerRevolution = 2048;
// Забележка: При този мотор последователността на пиновете в библиотеката трябва да е 1, 3, 2, 4
const int stepperPins[4] = {13, 14, 12, 27};
Stepper myStepper(stepsPerRevolution, 13, 14, 12, 27);

WiFiClient espClient;
PubSubClient client(espClient);
unsigned long lastMsg = 0;

// Помним дали щорите са отворени.
// ВАЖНО: При включване на тока приемаме, че са ЗАТВОРЕНИ
// (стартирай платката винаги със спуснати щори).
bool blindsOpen = false;

void setup_wifi() {
  delay(10);
  Serial.println("\nConnecting to WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nWiFi connected! IP: ");
  Serial.println(WiFi.localIP());
}

// Спира тока към бобините на мотора след движение.
// Иначе 28BYJ-48 стои постоянно под напрежение, грее и хаби ток.
void releaseStepper() {
  for (int i = 0; i < 4; i++) {
    digitalWrite(stepperPins[i], LOW);
  }
}

// Върти мотора на порции, като между тях поддържа MQTT връзката жива.
// Иначе 6 секунди блокиращо въртене може да "убие" връзката по средата.
void moveStepper(int totalSteps) {
  int direction = (totalSteps > 0) ? 1 : -1;
  int remaining = abs(totalSteps);
  while (remaining > 0) {
    int chunk = min(remaining, 128);
    myStepper.step(direction * chunk);
    remaining -= chunk;
    client.loop(); // Поддържаме MQTT жив по време на въртенето
  }
  releaseStepper();
}

void callback(char* topic, byte* payload, unsigned int length) {
  String messageTemp;
  for (int i = 0; i < length; i++) {
    messageTemp += (char)payload[i];
  }

  Serial.print("\n>>> Получена команда по топик [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(messageTemp);

  // 1. Управление на LED светодиода
  if (String(topic) == "home/livingroom/led/set") {
    if (messageTemp == "ON") {
      digitalWrite(LED_PIN, HIGH);
    } else if (messageTemp == "OFF") {
      digitalWrite(LED_PIN, LOW);
    }
  }

  // 2. Управление на Щората (Мотора)
  if (String(topic) == "home/livingroom/blinds/set") {
    if (messageTemp == "OPEN" && !blindsOpen) {
      Serial.println("Отваряне на щората... (Въртене напред)");
      moveStepper(stepsPerRevolution); // Един пълен оборот напред
      blindsOpen = true;
      // retain = true: брокерът помни състоянието и след рестарт на HA
      client.publish("home/livingroom/blinds/state", "open", true);
    }
    else if (messageTemp == "CLOSE" && blindsOpen) {
      Serial.println("Затваряне на щората... (Въртене назад)");
      moveStepper(-stepsPerRevolution); // Минус за обратна посока
      blindsOpen = false;
      client.publish("home/livingroom/blinds/state", "closed", true);
    }
    else {
      Serial.println("Щората вече е в това положение. Игнорирам.");
    }
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect("ESP32_SmartHome")) {
      Serial.println("CONNECTED!");
      client.subscribe("home/livingroom/led/set");
      client.subscribe("home/livingroom/blinds/set"); // Абонираме се за щората

      // Съобщаваме текущото състояние (retained), за да не остане
      // cover.smart_blinds в "unknown" - иначе Правило 1 никога не сработва!
      client.publish("home/livingroom/blinds/state", blindsOpen ? "open" : "closed", true);
    } else {
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(LDR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  myStepper.setSpeed(10); // Скорост на въртене (RPM)
  releaseStepper();       // Без ток през бобините, докато не се движим

  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  unsigned long now = millis();
  if (now - lastMsg > 3000) {
    lastMsg = now;
    int ldrValue = analogRead(LDR_PIN);
    Serial.println(ldrValue);
    char msg[50];
    snprintf(msg, 50, "%d", ldrValue);
    client.publish("home/livingroom/light", msg);
  }
}
