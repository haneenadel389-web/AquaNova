
import React, { useEffect, useState } from "react";

import {
  Droplets,
  Power,
  Gauge,
  Clock,
  CalendarDays,
  History,
  Zap
} from "lucide-react";

import {
  BarChart,
  Bar,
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

function IrrigationControl() {
  const { data: firebaseData, connectionError, now } = useLiveData();
  const log = useHistory("irrigationLog", 500);
  const loading = firebaseData === null && !connectionError;

  const sensors = firebaseData?.sensors || {};
  const pump = firebaseData?.pump || {};
  const device = firebaseData?.device || {};

  const pumpOn = pump.state === true;
  const pumpMode = pump.mode || "UNKNOWN";

  const isOnline =
    device.online === true &&
    device.lastUpdate &&
    now - device.lastUpdate < 30000;

  const totalLiters = Number(sensors.totalLiters);

  const waterData = dailyLiters(log, 7);

  const todayL = sumSince(log, startOfToday());
  const weekL = sumSince(log, Date.now() - DAYS.WEEK);
  const sessionsToday = countSince(log, startOfToday());
  const recentLog = [...(log || [])].reverse().slice(0, 10);

  if (loading) {
    return (
      <main className="dashboard irrigation-page">
        <p>Loading irrigation data...</p>
      </main>
    );
  }

  if (connectionError) {
    return (
      <main className="dashboard irrigation-page">
        <p>Unable to connect to Firebase. Please check your connection.</p>
      </main>
    );
  }

  return (
    <main className="dashboard irrigation-page">

      {/* Header */}
      <header className="irrigation-header">
        <div className="irrigation-header-icon">
          <Droplets size={29} />
        </div>

        <div>
          <h1>Irrigation Control</h1>
          <p>Monitor water pump and irrigation activity</p>
        </div>
      </header>

      {/* Notice */}
      <div className="irrigation-notice">
        Live monitoring from the ESP32. The pump runs automatically based
        on soil moisture, daylight and cooldown time.
      </div>

      {/* Main Content */}
      <div className="irrigation-main-grid">

        {/* Pump Status Card */}
        <section className="pump-card">

          <div className="irrigation-card-heading">
            <div className="pump-heading-icon">
              <Power size={23} />
            </div>

            <div>
              <h2>Pump Status</h2>
              <p>Live hardware status</p>
            </div>
          </div>

          {/* Pump Status Display */}
          <div className={`pump-status-display ${pumpOn ? "pump-running" : ""}`}>
            <div className="pump-water-circle">
              <Droplets size={48} />
            </div>

            <h3>
              {pumpOn ? "PUMPING" : "IDLE"}
            </h3>

            <p>
              {pumpOn
                ? "Pump is currently running"
                : "Pump is currently off"}
            </p>
          </div>

          {/* Operating Mode (read only) */}
          <div className="pump-mode-row">
            <div className="pump-mode-icon">
              <Zap size={18} />
            </div>

            <div className="pump-mode-text">
              <strong>Operating Mode</strong>
              <span>
                {pumpMode === "AUTO" ? "Automatic (ESP32)" : pumpMode}
              </span>
            </div>
          </div>

        </section>

        {/* Water Consumption Card */}
        <section className="water-consumption-card">

          <div className="water-card-header">

            <div className="irrigation-card-heading">
              <div className="water-heading-icon">
                <Gauge size={23} />
              </div>

              <div>
                <h2>Water Consumption</h2>
                <p>Total recorded water (liters)</p>
              </div>
            </div>

            <div className="water-total">
              <strong>
                {Number.isFinite(totalLiters)
                  ? `${totalLiters.toFixed(2)} L`
                  : "--"}
              </strong>
              <span>Total consumption</span>
            </div>

          </div>

          {/* Water Chart */}
          <div className="water-chart">
            {waterData.length > 0 ? (
              <ResponsiveContainer width="100%" height="100%">
                <BarChart
                  data={waterData}
                  margin={{
                    top: 20,
                    right: 5,
                    left: 0,
                    bottom: 0
                  }}
                >
                  <CartesianGrid
                    strokeDasharray="3 3"
                    vertical={false}
                    stroke="#e5eee8"
                  />

                  <XAxis
                    dataKey="day"
                    axisLine={false}
                    tickLine={false}
                    tick={{ fill: "#668174", fontSize: 13 }}
                  />

                  <YAxis
                    axisLine={false}
                    tickLine={false}
                    tick={{ fill: "#668174", fontSize: 12 }}
                  />

                  <Tooltip
                    formatter={(value) => [`${value} L`, "Water"]}
                  />

                  <Bar
                    dataKey="liters"
                    fill="#4caf50"
                    radius={[8, 8, 0, 0]}
                    barSize={60}
                  />
                </BarChart>
              </ResponsiveContainer>
            ) : (
              <p>No water consumption data available.</p>
            )}
          </div>

          {/* Water Statistics */}
          <div className="water-statistics">

            <div className="water-stat-box">
              <div>
                <Droplets size={19} />
                <span>Today</span>
              </div>
              <strong>{todayL.toFixed(2)} L</strong>
            </div>

            <div className="water-stat-box">
              <div>
                <Clock size={19} />
                <span>Last 7 days</span>
              </div>
              <strong>{weekL.toFixed(2)} L</strong>
            </div>

            <div className="water-stat-box">
              <div>
                <CalendarDays size={19} />
                <span>Sessions Today</span>
              </div>
              <strong>{sessionsToday}</strong>
            </div>

          </div>

        </section>

      </div>

      {/* Irrigation History */}
      <section className="irrigation-history-card">

        <div className="irrigation-card-heading">
          <div className="history-heading-icon">
            <History size={24} />
          </div>

          <div>
            <h2>Irrigation History</h2>
            <p>Recent watering sessions</p>
          </div>
        </div>

        <div className="history-table-wrapper">
          <table className="irrigation-history-table">

            <thead>
              <tr>
                <th>Date</th>
                <th>Time</th>
                <th>Duration</th>
                <th>Water</th>
                <th>Trigger</th>
                <th>Status</th>
              </tr>
            </thead>

            <tbody>
              {recentLog.length === 0 ? (
                <tr>
                  <td colSpan="6" style={{ textAlign: "center" }}>
                    No irrigation history available yet.
                  </td>
                </tr>
              ) : (
                recentLog.map((e) => (
                  <tr key={e.id}>
                    <td>{new Date(e.ts).toLocaleDateString()}</td>
                    <td>
                      {new Date(e.ts).toLocaleTimeString([], {
                        hour: "2-digit",
                        minute: "2-digit"
                      })}
                    </td>
                    <td>{e.durationSec} s</td>
                    <td>{Number(e.liters).toFixed(2)} L</td>
                    <td>{e.trigger}</td>
                    <td>{e.status}</td>
                  </tr>
                ))
              )}
            </tbody>

          </table>
        </div>

      </section>

      {/* Device Connection */}
      <div className="irrigation-notice">
        Device Connection: {isOnline ? "Online" : "Offline"}
      </div>

    </main>
  );
}

export default IrrigationControl;
