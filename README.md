# AquaNova – Smart Irrigation Monitoring System

An ESP32 starts watering when soil moisture is below 30%, it is daytime and the 100 s cooldown has ended. It stops when moisture reaches 50%, at night, or after 60 s. Readings go to a Node.js backend, are stored in Firebase Realtime Database and are shown on a React dashboard.

![Block diagram](docs/block-diagram.png)

## Structure
| Path | Content |
|---|---|
| `esp32_aquanova/` | ESP32 firmware |
| `backend/` | Express API and device simulator |
| `src/` | React + Vite dashboard |
| `docs/` | Project documentation |

## Setup
1. Create a Firebase project with Email/Password sign-in and Realtime Database; put your web config in `src/firebase.js`.
2. Backend: put your service account JSON in `backend/` (update its file name in `server.js`), copy `.env.example` to `.env`, then run `npm install` and `node server.js`.
3. Dashboard (project root): `npm install`, then `npm run dev`.
4. Firmware: set the Wi-Fi, backend URL and device secret in the sketch, then upload it with Arduino IDE.
5. No hardware? Run `node simulate-esp.js` inside `backend/`.

## Wiring (as in the code)
DHT11 → 4, Soil → 34, LDR → 27, Relay → 26 (Active LOW), Flow → 25, LCD SDA/SCL → 21/22

## Team
Menna Tarek Elfar, Nada Yousry Elalfy, Nourhan Mahmoud El Sherbiny, Haneen Adel Attia, Shahd Mohamed Hatab, Hager Mohamed El Azzazy.
Supervisor: Dr. Tamer Emara.
