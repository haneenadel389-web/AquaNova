// بيمثّل الـ ESP32: بيبعت قراءات للـ backend بنفس الـ format بالظبط
// التشغيل:  node simulate-esp.js
// لو الـ backend منشور:  SIM_URL=https://اسمك.onrender.com node simulate-esp.js
require("dotenv").config();

const URL = process.env.SIM_URL || `http://localhost:${process.env.PORT || 5000}`;
const SECRET = process.env.DEVICE_SECRET;

if (!SECRET) {
  console.error("DEVICE_SECRET مش موجود في backend/.env");
  process.exit(1);
}

async function post(path, body) {
  try {
    const res = await fetch(URL + path, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        "x-device-secret": SECRET
      },
      body: JSON.stringify(body)
    });
    const text = await res.text();
    console.log(path, res.status, text.slice(0, 80));
  } catch (e) {
    console.log(path, "FAILED:", e.message);
  }
}

let moisture = 55;
let temp = 27;
let hum = 60;
let totalLiters = 0;
let pumpTicks = 0;      // كام دورة الطلمبة شغالة
const TICK_MS = 3000;

setInterval(async () => {
  temp = Math.min(34, Math.max(20, temp + (Math.random() - 0.5)));
  hum = Math.min(80, Math.max(40, hum + (Math.random() - 0.5) * 2));

  let pumpState = false;

  if (pumpTicks > 0) {
    // ريّة شغالة: الرطوبة بتزيد واللترات بتتراكم
    pumpState = true;
    moisture = Math.min(100, moisture + 6);
    totalLiters += 0.05;
    pumpTicks--;

    if (pumpTicks === 0) {
      await post("/api/irrigation", {
        durationSec: 15,
        liters: 0.25,
        trigger: "Auto",
        status: "Completed"
      });
    }
  } else {
    moisture = Math.max(0, moisture - 1);
    if (moisture < 35) pumpTicks = 5;
  }

  await post("/api/sensors", {
    soilRaw: Math.round(((100 - moisture) / 100) * 4095),
    moisture: Math.round(moisture),
    temperature: Number(temp.toFixed(1)),
    humidity: Number(hum.toFixed(1)),
    light: "Bright",
    dhtOK: true,
    totalLiters: Number(totalLiters.toFixed(3)),
    pumpState
  });
}, TICK_MS);

console.log("Simulating ESP32 ->", URL);
