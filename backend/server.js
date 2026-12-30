

const express = require("express");
const cors = require("cors");

const { initializeApp, cert } = require("firebase-admin/app");
const { getDatabase } = require("firebase-admin/database");

require("dotenv").config();

const serviceAccount = require("./aquanova-52fb0-firebase-adminsdk-fbsvc-0ce9466873.json");

initializeApp({
  credential: cert(serviceAccount),
  databaseURL: process.env.FIREBASE_DATABASE_URL
});

const database = getDatabase();

const app = express();

app.use(cors());
app.use(express.json());

app.get("/", (req, res) => {
  res.json({
    message: "AquaNova Backend is running",
    status: "OK"
  });
});

app.get("/health", (req, res) => {
  res.json({
    server: "Online",
    timestamp: new Date().toISOString()
  });
});

app.get("/firebase-test", async (req, res) => {
  try {
    await database.ref("/sensors").once("value");

    res.json({
      firebase: "Connected",
      status: "Read successful"
    });
  } catch (error) {
    console.error("Firebase error:", error.message);

    res.status(500).json({
      firebase: "Connection failed"
    });
  }
});

// ---------- History settings ----------
const READING_EVERY_MS = 60 * 1000; // قراءة واحدة في الـ history كل دقيقة
let lastReadingAt = 0;

// ---------- Device authentication ----------
function authDevice(req, res, next) {
  const deviceSecret = process.env.DEVICE_SECRET;
  const receivedSecret = req.headers["x-device-secret"];

  if (!deviceSecret) {
    return res.status(500).json({
      success: false,
      message: "Device authentication is not configured"
    });
  }

  if (typeof receivedSecret !== "string" || receivedSecret !== deviceSecret) {
    return res.status(401).json({
      success: false,
      message: "Unauthorized device"
    });
  }

  next();
}

app.post("/api/sensors", async (req, res) => {
  try {
    const deviceSecret = process.env.DEVICE_SECRET;
    const receivedSecret = req.headers["x-device-secret"];

    if (!deviceSecret) {
      return res.status(500).json({
        success: false,
        message: "Device authentication is not configured"
      });
    }

    if (
      typeof receivedSecret !== "string" ||
      receivedSecret !== deviceSecret
    ) {
      return res.status(401).json({
        success: false,
        message: "Unauthorized device"
      });
    }

    const {
      soilRaw,
      moisture,
      temperature,
      humidity,
      light,
      dhtOK,
      totalLiters,
      pumpState
    } = req.body;

    if (
      typeof soilRaw !== "number" ||
      typeof moisture !== "number" ||
      typeof totalLiters !== "number" ||
      typeof pumpState !== "boolean" ||
      !["Bright", "Dark"].includes(light) ||
      typeof dhtOK !== "boolean" ||
      (dhtOK && (
        typeof temperature !== "number" ||
        typeof humidity !== "number"
      ))
    ) {
      return res.status(400).json({
        success: false,
        message: "Invalid sensor data"
      });
    }

    await database.ref("/").update({
      sensors: {
        soilRaw,
        moisture,
        temperature: dhtOK ? temperature : null,
        humidity: dhtOK ? humidity : null,
        light,
        dhtOK,
        totalLiters
      },
      pump: {
        state: pumpState,
        mode: "AUTO"
      },
      device: {
        online: true,
        lastUpdate: Date.now()
      }
    });

    // سجل القراءات للجرافات (مرة كل دقيقة)
    const nowMs = Date.now();

    if (nowMs - lastReadingAt >= READING_EVERY_MS) {
      lastReadingAt = nowMs;

      await database.ref("/readings").push({
        ts: nowMs,
        moisture,
        temperature: dhtOK ? temperature : null,
        humidity: dhtOK ? humidity : null,
        light
      });
    }

    res.json({
      success: true,
      message: "Sensor data saved successfully"
    });

  } catch (error) {
    console.error("Sensor upload error:", error.message);

    res.status(500).json({
      success: false,
      message: "Failed to save sensor data"
    });
  }
});

// ESP32 بيبعت هنا بعد كل ريّة
app.post("/api/irrigation", authDevice, async (req, res) => {
  try {
    const { durationSec, liters, trigger, status } = req.body;

    if (
      typeof durationSec !== "number" ||
      typeof liters !== "number" ||
      durationSec < 0 ||
      liters < 0 ||
      !["Auto"].includes(trigger) ||
      !["Completed", "Timeout", "Stopped (night)"].includes(status)
    ) {
      return res.status(400).json({
        success: false,
        message: "Invalid irrigation data"
      });
    }

    await database.ref("/irrigationLog").push({
      ts: Date.now(),
      durationSec,
      liters,
      trigger,
      status
    });

    res.json({
      success: true,
      message: "Irrigation session saved successfully"
    });

  } catch (error) {
    console.error("Irrigation log error:", error.message);

    res.status(500).json({
      success: false,
      message: "Failed to save irrigation session"
    });
  }
});

const PORT = process.env.PORT || 5000;

app.listen(PORT, () => {
  console.log(`AquaNova Backend running on port ${PORT}`);
});
