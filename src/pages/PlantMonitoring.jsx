
import React, { useEffect, useState } from "react";

import {
  Sprout,
  Droplets,
  Thermometer,
  Sun,
  Wind,
  Heart,
  Activity,
  TrendingUp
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

function PlantMonitoring() {
  const [selectedMetric, setSelectedMetric] = useState("Soil Moisture");
  const { data, connectionError, now } = useLiveData();
  const readings = useHistory("readings", 60);

  const sensors = data?.sensors || {};
  const device = data?.device || {};

  const isOnline =
    device.online === true &&
    now - device.lastUpdate < 30000;

  const metrics = [
    {
      title: "Soil Moisture",
      value: sensors.moisture ?? "--",
      unit: "%",
      status:
        sensors.moisture == null
          ? "Unavailable"
          : sensors.moisture < 40
          ? "Low"
          : "Optimal",
      icon: Droplets,
      color: "metric-green"
    },
    {
      title: "Temperature",
      value: sensors.temperature ?? "--",
      unit: "°C",
      status: sensors.dhtOK === false ? "Unavailable" : sensors.temperature == null ? "Unavailable" : "Available",
      icon: Thermometer,
      color: "metric-orange"
    },
    {
      title: "Air Humidity",
      value: sensors.humidity ?? "--",
      unit: "%",
      status: sensors.dhtOK === false ? "Unavailable" : sensors.humidity == null ? "Unavailable" : "Available",
      icon: Wind,
      color: "metric-blue"
    },
    {
      title: "Light Status",
      value: sensors.light ?? "--",
      unit: "",
      status: sensors.light == null ? "Unavailable" : "Available",
      icon: Sun,
      color: "metric-yellow"
    }
  ];

  const metricKeys = {
    "Soil Moisture": "moisture",
    Temperature: "temperature",
    Humidity: "humidity",
    "Light Level": "light"
  };

  const metricKey = metricKeys[selectedMetric];
  const selectedValue = sensors[metricKey];

  const chartData = (readings || [])
    .filter((r) => typeof r[metricKey] === "number")
    .map((r) => ({
      time: new Date(r.ts).toLocaleTimeString([], {
        hour: "2-digit",
        minute: "2-digit"
      }),
      value: r[metricKey]
    }));

  const isNumericMetric =
    selectedMetric !== "Light Level" && chartData.length > 0;

  const yAxisSettings =
    selectedMetric === "Temperature"
      ? { domain: [0, 40], ticks: [0, 10, 20, 30, 40] }
      : { domain: [0, 100], ticks: [0, 20, 40, 60, 80, 100] };

  const unit = selectedMetric === "Temperature" ? "°C" : "%";

  if (connectionError) {
    return (
      <main className="dashboard plant-monitoring">
        <h2>Firebase Connection Error</h2>
        <p>Unable to load plant monitoring data.</p>
      </main>
    );
  }

  if (!data) {
    return (
      <main className="dashboard plant-monitoring">
        <h2>Loading Plant Monitoring...</h2>
      </main>
    );
  }

  return (
    <main className="dashboard plant-monitoring">

      <header className="page-header">
        <div className="header-icon">
          <Sprout size={28} />
        </div>

        <div>
          <h1>Plant Monitoring</h1>
          <p>
            Live monitoring of your plants and their health conditions
          </p>
        </div>
      </header>

      <div className="plant-notice">
        <Activity size={18} />
        <span>
          {isOnline
            ? "Displaying the latest sensor readings from Firebase."
            : "Device is offline or its last update is outdated."}
        </span>
      </div>

      <section className="plant-health-card">
        <div className="health-main">
          <div className="health-icon">
            <Heart size={27} />
          </div>

          <div>
            <span className="health-label">Plant Condition</span>
            <h2>
              {sensors.moisture == null
                ? "Unavailable"
                : sensors.moisture < 40
                ? "Needs Attention"
                : "Monitoring"}
            </h2>
            <p>
              {sensors.moisture == null
                ? "Soil moisture data is not available."
                : sensors.moisture < 40
                ? "Soil moisture is currently low."
                : "Soil moisture reading is currently available."}
            </p>
          </div>
        </div>

        <div className="health-stats">
          <div className="health-stat">
            <strong>--</strong>
            <span>Health Score</span>
          </div>

          <div className="health-stat">
            <strong>--</strong>
            <span>Growth Rate</span>
          </div>
        </div>
      </section>

      <section className="plant-metrics-grid">
        {metrics.map((metric) => {
          const Icon = metric.icon;

          return (
            <article className="plant-metric-card" key={metric.title}>
              <div className="metric-top">
                <div className={`metric-icon ${metric.color}`}>
                  <Icon size={19} />
                </div>

                <span
                  className={`metric-status ${
                    metric.status === "Low" ? "status-low" : "status-good"
                  }`}
                >
                  {metric.status}
                </span>
              </div>

              <p>{metric.title}</p>

              <h3>
                {metric.value}
                <small>{metric.unit}</small>
              </h3>
            </article>
          );
        })}
      </section>

      <section className="sensor-chart-card">

        <div className="sensor-chart-top">

          <div className="sensor-chart-heading">
            <div className="chart-title-icon">
              <TrendingUp size={20} />
            </div>

            <div>
              <h2>Sensor History</h2>
              <p>Last hour of readings (one per minute)</p>
            </div>
          </div>

          <div className="chart-tabs">
            {Object.keys(metricKeys).map((metric) => (
              <button
                key={metric}
                className={selectedMetric === metric ? "selected" : ""}
                onClick={() => setSelectedMetric(metric)}
              >
                {metric === "Soil Moisture" && <Droplets size={14} />}
                {metric === "Temperature" && <Thermometer size={14} />}
                {metric === "Humidity" && <Wind size={14} />}
                {metric === "Light Level" && <Sun size={14} />}

                {metric}
              </button>
            ))}
          </div>

        </div>

        <div className="plant-chart">
          {isNumericMetric ? (
            <ResponsiveContainer width="100%" height="100%">
              <LineChart
                data={chartData}
                margin={{
                  top: 15,
                  right: 15,
                  left: 5,
                  bottom: 5
                }}
              >
                <CartesianGrid
                  strokeDasharray="3 3"
                  vertical={false}
                  stroke="#edf1ee"
                />

                <XAxis
                  dataKey="time"
                  axisLine={false}
                  tickLine={false}
                  tick={{ fill: "#8b9b91", fontSize: 11 }}
                />

                <YAxis
                  domain={yAxisSettings.domain}
                  ticks={yAxisSettings.ticks}
                  tickFormatter={(value) => `${value}${unit}`}
                  axisLine={false}
                  tickLine={false}
                  tick={{ fill: "#91a096", fontSize: 11 }}
                />

                <Tooltip
                  formatter={(value) => [
                    `${value}${unit}`,
                    selectedMetric
                  ]}
                />

                <Line
                  type="monotone"
                  dataKey="value"
                  stroke="#78968b"
                  strokeWidth={2.5}
                  dot={{
                    r: 5,
                    fill: "#279b67"
                  }}
                />
              </LineChart>
            </ResponsiveContainer>
          ) : (
            <div style={{
              height: "100%",
              display: "flex",
              flexDirection: "column",
              justifyContent: "center",
              alignItems: "center",
              color: "#8b9b91",
              gap: "10px"
            }}>
              <Sun size={30} />
              <strong>
                {selectedValue ?? "No light reading available"}
              </strong>
              <span>Light is currently recorded as a status, not a numeric level.</span>
            </div>
          )}
        </div>

      </section>

    </main>
  );
}

export default PlantMonitoring;
