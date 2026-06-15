# 🏠 ESP32 Smart Home

A self-hosted smart home system built around **two ESP32 boards**, an **MQTT broker**, and **Home Assistant**. The ESP32 nodes read sensors and drive actuators (lights, blinds, relays); Home Assistant provides the dashboard, automation logic, and history; Mosquitto is the message bus that ties them together. Everything except the firmware runs in Docker.

---

## ✨ Features

- **Living room node** — ambient light sensing (LDR), a smart LED light, and motorized blinds driven by a 28BYJ-48 stepper motor.
- **Bedroom node** — temperature & humidity (DHT22), motion detection (PIR), and two relays (heater + alarm/fan).
- **Automation rules** in Home Assistant:
  - Open the blinds automatically when someone is present and it's bright outside ("use the free sunlight").
  - Turn the LED on when it gets dark and someone is in the room.
  - Turn the LED off again once there's enough daylight (with hysteresis so it doesn't flicker).
  - Eco mode: after 5 minutes of an empty room, turn off the light, close the blinds, and switch off the heater.
- **Retained MQTT state** so devices recover their correct state after a broker or Home Assistant restart.

---

## 🧩 Architecture

```
   ESP32 Node 1 (Living room)        ESP32 Node 2 (Bedroom)
   LDR · LED · Stepper blinds        DHT22 · PIR · Relay1 · Relay2
            │                                  │
            └──────────── MQTT (1883) ─────────┘
                          │
                  ┌───────────────┐
                  │   Mosquitto   │   (Docker container)
                  └───────────────┘
                          │
                  ┌───────────────┐
                  │ Home Assistant│   (Docker container, port 8123)
                  │  + automations│
                  └───────────────┘
```

The ESP32 boards publish sensor readings and subscribe to command topics. Home Assistant subscribes to the sensor topics and publishes commands when its automations fire.

---

## 📡 MQTT Topics

| Topic | Direction | Payload | Device |
|-------|-----------|---------|--------|
| `home/livingroom/light` | ESP → HA | LDR value (int) | Light sensor |
| `home/livingroom/led/set` | HA → ESP | `ON` / `OFF` | Smart LED |
| `home/livingroom/blinds/set` | HA → ESP | `OPEN` / `CLOSE` | Blinds motor |
| `home/livingroom/blinds/state` | ESP → HA | `open` / `closed` (retained) | Blinds state |
| `home/bedroom/temperature` | ESP → HA | °C (float) | DHT22 |
| `home/bedroom/humidity` | ESP → HA | % (float) | DHT22 |
| `home/bedroom/motion` | ESP → HA | `ON` / `OFF` (retained) | PIR sensor |
| `home/bedroom/relay1/set` | HA → ESP | `ON` / `OFF` | Heater relay |
| `home/bedroom/relay2/set` | HA → ESP | `ON` / `OFF` | Alarm/fan relay |

---

## 🔌 Hardware

**Node 1 — Living room** (`sketch_may30a.ino`)

| Component | ESP32 Pin |
|-----------|-----------|
| LDR (light sensor) | GPIO 34 |
| LED | GPIO 26 |
| Stepper 28BYJ-48 (ULN2003) | GPIO 13, 14, 12, 27 |

**Node 2 — Bedroom** (`sketch_jun9a.ino`)

| Component | ESP32 Pin |
|-----------|-----------|
| DHT22 (temp/humidity) | GPIO 32 |
| PIR (motion) | GPIO 33 |
| Relay 1 (heater) | GPIO 25 |
| Relay 2 (alarm/fan) | GPIO 26 |

---

## 📂 Project Structure

```
smarthome/
├── docker-compose.yml          # Home Assistant + Mosquitto services
├── sketch_may30a.ino           # ESP32 Node 1 firmware (living room)
├── sketch_jun9a.ino            # ESP32 Node 2 firmware (bedroom)
├── mosquitto/
│   └── config/
│       └── mosquitto.conf      # Broker config (port 1883, persistence on)
└── homeassistant/
    ├── configuration.yaml      # MQTT entities (sensors, light, cover, switches)
    ├── automations.yaml        # The 4 automation rules
    ├── scripts.yaml
    └── scenes.yaml
```

---

## 🚀 Getting Started

### 1. Start the backend (Docker)

Requires [Docker](https://docs.docker.com/get-docker/) and Docker Compose.

```bash
docker compose up -d
```

This starts:
- **Home Assistant** on `http://localhost:8123`
- **Mosquitto** MQTT broker on port `1883`

Open Home Assistant in your browser and complete the onboarding.

### 2. Flash the ESP32 boards

Using the [Arduino IDE](https://www.arduino.cc/en/software):

1. Install ESP32 board support and these libraries: `PubSubClient`, `Stepper` (Node 1), and `DHT sensor library` (Node 2).
2. Open the relevant sketch and update the configuration at the top:

   ```cpp
   const char* ssid       = "YOUR_WIFI";
   const char* password   = "YOUR_WIFI_PASSWORD";
   const char* mqtt_server = "192.168.x.x";   // IP of the machine running Mosquitto
   ```

3. Select your ESP32 board and port, then upload. Open the Serial Monitor (9600 baud) to watch the connection and MQTT messages.

> ⚠️ **Note on `mqtt_server`:** it must point to the IP address of the host running the Mosquitto container, reachable from the ESP32 on the same network.

### 3. Verify

Once both boards connect, the entities (Smart LED, Smart Blinds, Bedroom Temperature, etc.) appear in Home Assistant and the automations begin working.

---

## ⚙️ How the Automations Work

The logic lives in `homeassistant/automations.yaml`:

1. **Auto-open blinds** — triggers on motion or rising daylight; opens the blinds only if someone is present, it's bright (`LDR > 2000`), and the blinds are currently closed.
2. **Light on in the dark** — turns the LED on when it gets dark (`LDR < 2000`) and someone is in the room.
3. **Light off in daylight** — turns the LED off when light rises above `2200` (the gap from `2000` is hysteresis to prevent flicker).
4. **Eco mode** — 5 minutes after the room becomes empty, turns off the light, closes the blinds, and switches off the heater.

---

## 🔒 Notes & Security

- The broker is configured with `allow_anonymous true` for simplicity — fine on a trusted private network, but add authentication before exposing it.
- Wi-Fi credentials and the MQTT server IP are hardcoded in the sketches. Do not commit real credentials to a public repository.
- `mosquitto.conf` has persistence enabled so retained messages survive a broker restart.

---

## 🛠️ Tech Stack

- **ESP32** (Arduino framework)
- **Mosquitto** MQTT broker
- **Home Assistant**
- **Docker** & Docker Compose
