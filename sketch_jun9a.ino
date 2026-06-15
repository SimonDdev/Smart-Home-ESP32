#include <WiFi.h>
#include <PubSubClient.h>
#include "DHT.h"

// --- КОНФИГУРАЦИЯ МРЕЖА ---
const char* ssid = "iPhone";
const char* password = "Gaga1234";
const char* mqtt_server = "172.20.10.2"; 

#define DHTPIN 32
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

#define PIR_PIN 33
#define RELAY1_PIN 25 // Реле 1 (Отопление)
#define RELAY2_PIN 26 // Реле 2 (Аларма/Вентилатор)

WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMsg = 0;
int lastPirState = LOW;

void setup_wifi() {
  delay(10);
  Serial.println("\nСвързване с WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nWiFi свързан!");
}

// ТУК Е МАГИЯТА: Тази функция слуша за команди от Home Assistant
void callback(char* topic, byte* payload, unsigned int length) {
  String messageTemp;
  for (int i = 0; i < length; i++) {
    messageTemp += (char)payload[i];
  }
  
  // Отпечатваме какво сме получили, за да видим дали комуникацията работи
  Serial.print("ВХОДЯЩА КОМАНДА! Тема: ");
  Serial.print(topic);
  Serial.print(" | Съобщение: ");
  Serial.println(messageTemp);
  
  if (String(topic) == "home/bedroom/relay1/set") {
    if (messageTemp == "ON") {
      digitalWrite(RELAY1_PIN, HIGH);
      Serial.println("-> Реле 1 е ВКЛЮЧЕНО");
    } else if (messageTemp == "OFF") {
      digitalWrite(RELAY1_PIN, LOW);
      Serial.println("-> Реле 1 е ИЗКЛЮЧЕНО");
    }
  }
  
  if (String(topic) == "home/bedroom/relay2/set") {
    if (messageTemp == "ON") {
      digitalWrite(RELAY2_PIN, HIGH);
      Serial.println("-> Реле 2 е ВКЛЮЧЕНО");
    } else if (messageTemp == "OFF") {
      digitalWrite(RELAY2_PIN, LOW);
      Serial.println("-> Реле 2 е ИЗКЛЮЧЕНО");
    }
  }
}

void reconnect() {
  while (!client.connected()) {
    if (client.connect("ESP32_Node2")) {
      // ЗАДЪЛЖИТЕЛНО: Абонираме се за темите на релетата
      client.subscribe("home/bedroom/relay1/set");
      client.subscribe("home/bedroom/relay2/set");
      Serial.println("MQTT Свързан! Абониран за релетата.");

      // Съобщаваме текущото състояние на PIR (retained), за да не остане
      // binary_sensor.bedroom_motion в "unknown" след рестарт на HA -
      // иначе автоматизациите с условие за движение не сработват!
      client.publish("home/bedroom/motion", digitalRead(PIR_PIN) == HIGH ? "ON" : "OFF", true);
    } else {
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(9600);
  dht.begin();
  pinMode(PIR_PIN, INPUT);
  
  // Настройка на релетата
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  digitalWrite(RELAY1_PIN, LOW);
  digitalWrite(RELAY2_PIN, LOW);
  
  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback); // Казваме на платката да слуша!
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // Движение
  int currentPirState = digitalRead(PIR_PIN);
  if (currentPirState != lastPirState) {
    // retain = true: брокерът помни последното състояние
    if (currentPirState == HIGH) {
      client.publish("home/bedroom/motion", "ON", true);
    } else {
      client.publish("home/bedroom/motion", "OFF", true);
    }
    lastPirState = currentPirState;
  }

  // Климат
  unsigned long now = millis();
  if (now - lastMsg > 30000) { 
    lastMsg = now;
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    
    if (!isnan(t) && !isnan(h)) {
      char tempString[8];
      dtostrf(t, 1, 2, tempString);
      client.publish("home/bedroom/temperature", tempString);

      char humString[8];
      dtostrf(h, 1, 2, humString);
      client.publish("home/bedroom/humidity", humString);
    }
  }
}