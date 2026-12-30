
import React, { useEffect, useState } from "react";
import {
  Droplets,
  Thermometer,
  Wind,
  Sun,
  Power,
  CircleCheck,
  TriangleAlert
} from "lucide-react";

import {
  LineChart,
  Line,
  XAxis,
  YAxis,
  CartesianGrid,
  Tooltip,
  ResponsiveContainer
} from "recharts";

import useLiveData, { useHistory } from "../hooks/useLiveData";
import {
  dailyLiters,
  sumSince,
  countSince,
  startOfToday,
  DAYS
} from "../utils/irrigationStats";
import SensorCard from "../components/SensorCard";

function Dashboard() {
  const { data, connectionError, now } = useLiveData();
  const log = useHistory("irrigationLog", 500);

  const sensors = data?.sensors || {};
  const pump = data?.pump || {};
  const device = data?.device || {};

  const moisture = sensors.moisture;
  const temperature = sensors.temperature;
  const humidity = sensors.humidity;
  const light = sensors.light;
  const totalLiters = sensors.totalLiters;

  const isOnline =
    device.online === true &&
    now - device.lastUpdate < 30000;

  const waterData = dailyLiters(log, 7);

  const fmtL = (v) => (typeof v === "number" ? v.toFixed(2) : "--");
  const todayL = sumSince(log, startOfToday());
  const weekL = sumSince(log, Date.now() - DAYS.WEEK);
  const monthL = sumSince(log, Date.now() - DAYS.MONTH);

  if (connectionError) {
    return (
      <main className="dashboard">
        <h2>Firebase Connection Error</h2>
        <p>Unable to load system data.</p>
      </main>
    );
  }

  if (!data) {
    return (
      <main className="dashboard">
        <h2>Loading AquaNova...</h2>
      </main>
    );
  }

  return (
    <main className="dashboard">

      <header className="page-header">
        <div className="header-icon">
          <div className="header-grid">▦</div>
        </div>
        <div>
          <h1>Dashboard</h1>
          <p>Overview of your smart irrigation system</p>
        </div>
      </header>


      <section className="welcome-card">
        <p>AquaNova System</p>
        <h2>Welcome to AquaNova</h2>
        <p className="welcome-description">
          Live system readings from Firebase Realtime Database.
        </p>
      </section>

      <section className="sensor-grid">
        <SensorCard
          icon={Droplets}
          title="Soil Moisture"
          value={moisture ?? "--"}
          unit="%"
          status={moisture == null ? "Unavailable" : moisture < 40 ? "Low" : "Optimal"}
          color="green"
        />

        <SensorCard
          icon={Thermometer}
          title="Temperature"
          value={temperature ?? "--"}
          unit="°C"
          status={temperature == null ? "Unavailable" : "Optimal"}
          color="orange"
        />

        <SensorCard
          icon={Wind}
          title="Air Humidity"
          value={humidity ?? "--"}
          unit="%"
          status={humidity == null ? "Unavailable" : "Optimal"}
          color="blue"
        />

        <SensorCard
          icon={Sun}
          title="Light Status"
          value={light ?? "--"}
          unit=""
          status={light == null ? "Unavailable" : "Optimal"}
          color="yellow"
        />
      </section>

      <section className="dashboard-middle">

        <div className="pump-card">
          <div className="card-heading">
            <div className="pump-icon">
              <Power size={23} />
            </div>
            <div>
              <h3>Water Pump</h3>
              <p>Current hardware status</p>
            </div>
          </div>

          <div className={`pump-status ${pump.state === true ? "pump-active" : ""}`}>
            <div className="pump-circle">
              <Droplets size={38} />
            </div>
            <h2>{pump.state === true ? "ON" : "OFF"}</h2>
            <p>{pump.state === true ? "Pump running" : "Pump idle"}</p>
          </div>

        </div>

        <div className="water-chart-card">
          <div className="chart-header">
            <div>
              <h3>Total Water Consumption</h3>
              <p>Liters per day (last 7 days)</p>
            </div>
            <div className="chart-total">
              <h2>{fmtL(totalLiters)} L</h2>
              <span>All-time total</span>
            </div>
          </div>

          <div className="chart-container">
            <ResponsiveContainer width="100%" height="100%">
              <LineChart data={waterData}>
                <CartesianGrid strokeDasharray="3 3" vertical={false} />
                <XAxis dataKey="day" />
                <YAxis />
                <Tooltip />
                <Line
                  type="monotone"
                  dataKey="liters"
                  stroke="#4caf50"
                  strokeWidth={2.5}
                  dot
                />
              </LineChart>
            </ResponsiveContainer>
          </div>
        </div>

      </section>

      <section className="dashboard-bottom">

        <div className="total-water-card">
          <div className="card-heading">
            <div className="water-icon">
              <Droplets size={24} />
            </div>
            <div>
              <h3>Total Water Used</h3>
              <p>All time</p>
            </div>
          </div>

          <div className="total-water-value">
            {fmtL(totalLiters)} <span>L</span>
          </div>

          <div className="water-periods">
            <div>
              <span>Today</span>
              <strong>{todayL.toFixed(2)} L</strong>
            </div>
            <div>
              <span>Week</span>
              <strong>{weekL.toFixed(2)} L</strong>
            </div>
            <div>
              <span>Month</span>
              <strong>{monthL.toFixed(2)} L</strong>
            </div>
          </div>
        </div>

        <div className="sensor-status-card">
          <h3>Sensor Status</h3>

          <div className="status-grid">

            <div className="status-item">
              <div className={`status-icon ${isOnline ? "success" : "warning"}`}>
                {isOnline ? <CircleCheck /> : <TriangleAlert />}
              </div>
              <div>
                <strong>ESP32</strong>
                <p>{isOnline ? "Online" : "Offline"}</p>
              </div>
            </div>

            <div className="status-item">
              <div className="status-icon success">
                <CircleCheck />
              </div>
              <div>
                <strong>Soil Sensor</strong>
                <p>{moisture ?? "--"}%</p>
              </div>
            </div>

            <div className="status-item">
              <div className={`status-icon ${sensors.dhtOK ? "success" : "warning"}`}>
                {sensors.dhtOK ? <CircleCheck /> : <TriangleAlert />}
              </div>
              <div>
                <strong>DHT11</strong>
                <p>{sensors.dhtOK ? "Working" : "Reading Error"}</p>
              </div>
            </div>

            <div className="status-item">
              <div className="status-icon success">
                <CircleCheck />
              </div>
              <div>
                <strong>LDR Sensor</strong>
                <p>{light ?? "--"}</p>
              </div>
            </div>

            <div className="status-item">
              <div className={`status-icon ${typeof totalLiters === "number" ? "success" : "warning"}`}>
                {typeof totalLiters === "number" ? <CircleCheck /> : <TriangleAlert />}
              </div>
              <div>
                <strong>Flow Sensor</strong>
                <p>{typeof totalLiters === "number" ? `${fmtL(totalLiters)} L total` : "No data"}</p>
              </div>
            </div>

            <div className="status-item">
              <div className={`status-icon ${isOnline ? "success" : "warning"}`}>
                {isOnline ? <CircleCheck /> : <TriangleAlert />}
              </div>
              <div>
                <strong>Connection</strong>
                <p>{isOnline ? "Connected" : "Disconnected"}</p>
              </div>
            </div>

          </div>
        </div>

      </section>

    </main>
  );
}

export default Dashboard;
