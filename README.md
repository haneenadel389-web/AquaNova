# AquaNova – Smart Irrigation Monitoring System

AquaNova is an IoT-based smart irrigation prototype. An ESP32 monitors soil moisture and environmental conditions, controls a water pump through a relay, and sends sensor and irrigation data to a Node.js/Express backend. The backend stores the data in Firebase Realtime Database, while a React + Vite dashboard displays the system status and readings.

![Block diagram](docs/block-diagram.png)

## Main Features

- Soil-moisture monitoring using an analog sensor.
- Temperature and humidity monitoring using a DHT11 sensor.
- Day/night detection using a digital LDR module.
- Water-volume estimation using a YF-S201 flow sensor.
- Automatic irrigation based on soil condition, daylight, and cooldown logic.
- Pump stop conditions based on target water volume, darkness, and timeout.
- LCD status display.
- Firebase-backed monitoring through the web dashboard.
- Local irrigation control continues when Wi-Fi is unavailable; however, offline readings are not queued for later upload.

## Repository Structure

| Path | Description |
|---|---|
| `esp32_aquanova/` | ESP32 firmware |
| `backend/` | Express API and Firebase Admin integration |
| `src/` | React + Vite dashboard |
| `docs/` | Project documentation and block diagram |
| `package.json` | Frontend scripts and dependencies |

## Hardware Connections

The following pin assignments match the current ESP32 firmware in `esp32_aquanova/esp32_aquanova.ino`.

| Component | ESP32 GPIO |
|---|---:|
| DHT11 Data | GPIO 4 |
| Soil Moisture Sensor (Analog Output) | GPIO 34 |
| LDR Module (Digital Output) | GPIO 27 |
| Relay Module (IN) | GPIO 26 |
| YF-S201 Flow Sensor (Pulse Output) | GPIO 25 |
| LCD SDA | GPIO 21 |
| LCD SCL | GPIO 22 |

**Electrical note:** Verify the output voltage of each sensor/module before connecting it to the ESP32. ESP32 GPIO pins are not 5 V tolerant; use suitable level shifting or interface circuitry where required.

## System Operation

1. The ESP32 takes ten analog samples from the soil-moisture sensor and averages them.
2. The averaged raw reading is mapped to a moisture percentage in firmware. The configured dry reference is 1023 (0%) and the wet reference is 500 (100%).
3. The firmware uses hysteresis: the dry state is activated below 30% moisture and cleared above 50%. Between these thresholds, the previous state is retained.
4. Automatic irrigation is permitted when the dry state is active, daylight is detected, and the cooldown condition is satisfied.
5. The pump is stopped when the estimated water volume reaches 0.25 L, darkness is detected, or the 60-second pump timeout is reached.
6. A 15-second soaking interval follows an irrigation session.
7. The ESP32 sends sensor data to the backend approximately every 3 seconds while idle and every 5 seconds while pumping, subject to network availability and firmware timing.
8. The backend updates the current sensor, pump, and device state in Firebase. It also stores a historical sensor reading at most once per minute and records irrigation sessions separately.

The moisture reference endpoints are configured in firmware. They have not been independently calibrated against a laboratory reference instrument; therefore, the displayed percentages should be understood as firmware-mapped values rather than laboratory-calibrated measurements.

## Software Requirements

- Arduino IDE with the ESP32 board package.
- The Arduino libraries used by the firmware, including `DHT`, `LiquidCrystal_I2C`, and the ESP32-compatible Wi-Fi/HTTP libraries.
- Node.js and npm.
- A Firebase project with Realtime Database and Email/Password Authentication enabled.

## Configuration and Setup

### 1. Firebase Setup

1. Create a Firebase project.
2. Enable Email/Password sign-in in Firebase Authentication.
3. Create a Realtime Database.
4. Configure appropriate database security rules. Do not leave production database access open to unauthenticated users.
5. Create the authorised dashboard user account.
6. The frontend Firebase web configuration is located in `src/firebase.js`. Firebase web configuration values, including the API key, are identifiers used by the client application; database security must be enforced through Firebase Authentication and security rules.

### 2. Backend Setup

1. Open a terminal in the `backend/` directory.
2. Place the Firebase Admin service-account JSON file in `backend/`. The current `server.js` expects this filename:

   `aquanova-52fb0-firebase-adminsdk-fbsvc-0ce9466873.json`

3. Create a `.env` file inside `backend/` containing:

   ```env
   FIREBASE_DATABASE_URL=YOUR_FIREBASE_DATABASE_URL
   DEVICE_SECRET=YOUR_DEVICE_SECRET
   PORT=5000
   ```

4. Install the backend dependencies and start the server:

   ```bash
   npm install
   node server.js
   ```

5. The backend listens on port `5000` by default. Check its health endpoint at:

   `http://localhost:5000/health`

**Important:** Do not commit the `.env` file or Firebase Admin service-account JSON file to the public repository.

### 3. Dashboard Setup

From the repository root, run:

```bash
npm install
npm run dev
```

Open the local Vite URL printed in the terminal and sign in using an authorised Firebase Authentication account.

### 4. ESP32 Firmware Setup

1. Open `esp32_aquanova/esp32_aquanova.ino` in Arduino IDE.
2. Install the required libraries and select the correct ESP32 board and port.
3. Update the following settings in the firmware:
   - `WIFI_SSID`
   - `WIFI_PASSWORD`
   - `BACKEND_URL`
   - `DEVICE_SECRET`
4. Set `BACKEND_URL` to the backend computer's reachable network address and port. Do not use `localhost` as the address from the ESP32's point of view.
5. Upload the firmware and verify the sensor readings, LCD output, and pump operation.

## Backend API Endpoints

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/` | Returns backend status |
| GET | `/health` | Returns server health and timestamp |
| GET | `/firebase-test` | Checks Firebase read connectivity |
| POST | `/api/sensors` | Validates device credentials and stores current sensor/device data |
| POST | `/api/irrigation` | Validates device credentials and stores an irrigation-session record |

The two POST endpoints require the `x-device-secret` request header. The backend validates incoming sensor and irrigation data before writing to Firebase.

## Testing and Evaluation

The project evaluation included physical sensor readings, a measured water-volume test using a graduated vessel, log-based network measurements, backend API checks, and a live integration test involving the actual Firebase Realtime Database and dashboard.

The backend API checks performed with a Firebase stub and the live Firebase integration test are separate testing stages. Stub-based checks isolate request validation and HTTP response handling, while the live integration test verifies communication with the configured Firebase database and dashboard.

For the water-volume experiment, the target volume was 0.250 L. A recorded count of 113 pulses and the nominal conversion factor of 450 pulses/L give a calculated volume of approximately 0.2511 L. The measured volume was checked using a graduated vessel. The resulting difference is specific to this experimental test and should not be interpreted as a comprehensive flow-sensor accuracy study.

Latency, packet loss, and uptime values included in the project report were obtained from actual system logs and apply to the recorded test conditions and observation period.

## Security Considerations

- Keep `.env`, Firebase Admin service-account JSON files, Wi-Fi credentials, and device secrets out of version control.
- The prototype uses a shared device secret in the `x-device-secret` header. A production system should use stronger per-device credential management and rotation.
- The backend currently enables permissive CORS using `cors()`. Restrict allowed origins before public deployment.
- The firmware uses `client.setInsecure()` for HTTPS connections, which disables TLS certificate verification. Configure certificate validation before using HTTPS in a production environment.
- Apply restrictive Firebase Realtime Database security rules and require appropriate user authentication.

## Limitations

- Soil-moisture percentages are mapped using configured reference endpoints and have not been independently calibrated against a laboratory reference instrument.
- If internet connectivity is unavailable, local irrigation control can continue, but readings and irrigation records are not buffered for later cloud upload.
- The dashboard's Health Score and Growth Rate indicators are placeholders and are not calculated plant-health measurements.
- The flow-volume result represents a practical test using a graduated vessel; repeated accuracy and long-term reliability studies are outside the scope of the reported test.
- Power consumption has not been measured.
- The reported latency, packet-loss, and uptime results are limited to the documented test setup and observation period.

## Team

- Menna Tarek Elfar
- Nada Yousry Elalfy
- Nourhan Mahmoud El Sherbiny
- Haneen Adel Attia
- Shahd Mohamed Hatab
- Hager Mohamed El Azzazy

**Supervisor:** Dr. Tamer Emara
