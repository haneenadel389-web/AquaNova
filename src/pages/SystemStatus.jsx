
import React, { useEffect, useState } from "react";

import {
  Activity,
  ShieldCheck,
  Clock,
  Power,
  Wifi,
  Cpu,
  Droplets,
  Thermometer,
  Sun,
  Gauge
} from "lucide-react";

import useLiveData, { useHistory } from "../hooks/useLiveData";

function SystemStatus() {
  const {
    data: firebaseData,
    connectionError,
    now: currentTime
  } = useLiveData();
  const loading = firebaseData === null && !connectionError;

  if (loading) {
    return (
      <main className="dashboard system-status-page">
        <p>Loading system status...</p>
      </main>
    );
  }

  if (connectionError) {
    return (
      <main className="dashboard system-status-page">
        <p>Unable to connect to Firebase. Please check your connection.</p>
      </main>
    );
  }

  const sensors = firebaseData?.sensors || {};
  const device = firebaseData?.device || {};
  const pump = firebaseData?.pump || {};

  const hasValue = (value) =>
    value !== undefined && value !== null;

  const isOnline =
    device.online === true &&
    hasValue(device.lastUpdate) &&
    currentTime - device.lastUpdate < 30000;

  const formatLastUpdate = () => {
    if (!hasValue(device.lastUpdate)) return "--";

    return new Date(device.lastUpdate).toLocaleString();
  };

  const devices = [
    {
      name: "Soil Moisture Sensor",
      subtitle: "Soil moisture measurement",
      icon: Droplets,
      available: hasValue(sensors.moisture),
      pin: "GPIO 34",
      reading: hasValue(sensors.moisture)
        ? `${sensors.moisture}%`
        : "--"
    },
    {
      name: "DHT11 Sensor",
      subtitle: "Temperature & Humidity",
      icon: Thermometer,
      available:
        hasValue(sensors.temperature) &&
        hasValue(sensors.humidity),
      pin: "GPIO 18",
      reading:
        hasValue(sensors.temperature) &&
        hasValue(sensors.humidity)
          ? `${sensors.temperature}°C / ${sensors.humidity}%`
          : "--"
    },
    {
      name: "LDR Sensor",
      subtitle: "Light detection",
      icon: Sun,
      available: hasValue(sensors.light),
      pin: "GPIO 25",
      reading: hasValue(sensors.light)
        ? sensors.light
        : "--"
    },
    {
      name: "Water Flow Sensor",
      subtitle: "Water consumption measurement",
      icon: Gauge,
      available: hasValue(sensors.totalLiters),
      pin: "GPIO 27",
      reading: hasValue(sensors.totalLiters)
        ? `${sensors.totalLiters} L`
        : "--"
    },
    {
      name: "Water Pump Relay",
      subtitle: "Pump status",
      icon: Power,
      available: typeof pump.state === "boolean",
      pin: "GPIO 26",
      reading:
        typeof pump.state === "boolean"
          ? pump.state
            ? "ON"
            : "OFF"
          : "--"
    }
  ];

  const onlineSensors = devices.filter(
    (item) => item.available
  ).length;

  const warnings = devices.length - onlineSensors;

  const systemStats = [
    {
      title: "Device Status",
      value: isOnline ? "Online" : "Offline",
      icon: ShieldCheck,
      type: isOnline ? "success" : "danger"
    },
    {
      title: "Sensors Reporting",
      value: `${onlineSensors}/${devices.length}`,
      icon: Activity,
      type: "success"
    },
    {
      title: "Warnings",
      value: String(warnings),
      icon: Clock,
      type: warnings > 0 ? "warning" : "success"
    },
    {
      title: "Offline",
      value: isOnline ? "0" : "1",
      icon: Power,
      type: isOnline ? "success" : "danger"
    }
  ];

  const systemInfo = [
    {
      title: "Controller",
      value: "ESP32"
    },
    {
      title: "Operating Mode",
      value: pump.mode || "--"
    },
    {
      title: "Last Update",
      value: formatLastUpdate()
    },
    {
      title: "Data Logging",
      value: "Enabled (1 reading / min)"
    }
  ];

  return (
    <main className="dashboard system-status-page">

      {/* Page Header */}
      <header className="system-header">
        <div className="system-header-icon">
          <Activity size={29} />
        </div>

        <div>
          <h1>System Status</h1>
          <p>Hardware connection and sensor health monitoring</p>
        </div>
      </header>

      {/* Notice */}
      <div className="system-notice">
        System monitoring is connected to Firebase.
        Device status depends on the latest received update.
      </div>

      {/* Statistics */}
      <section className="system-stats-grid">
        {systemStats.map((stat, index) => {
          const Icon = stat.icon;

          return (
            <div className="system-stat-card" key={index}>
              <div className={`system-stat-icon ${stat.type}`}>
                <Icon size={24} />
              </div>

              <span>{stat.title}</span>
              <strong>{stat.value}</strong>
            </div>
          );
        })}
      </section>

      {/* Main Hardware Connection */}
      <section className="hardware-connection-card">

        <div className="hardware-main-info">
          <div className="hardware-icon">
            <Cpu size={34} />
          </div>

          <div>
            <div className="hardware-title-row">
              <h2>ESP32</h2>

              <span className="connected-badge">
                <span />
                {isOnline ? "Connected" : "Offline"}
              </span>
            </div>

            <p>Microcontroller · Backend API · Firebase Realtime Database</p>
          </div>
        </div>

        <div className="hardware-details">
          <div>
            <span>Controller</span>
            <strong>ESP32</strong>
          </div>

          <div>
            <span>Connection</span>
            <strong>{isOnline ? "Online" : "Offline"}</strong>
          </div>

          <div>
            <span>Last Update</span>
            <strong>
              {hasValue(device.lastUpdate)
                ? `${Math.max(
                    0,
                    Math.floor(
                      (currentTime - device.lastUpdate) / 1000
                    )
                  )}s ago`
                : "--"}
            </strong>
          </div>
        </div>

      </section>

      {/* Device Cards */}
      <section className="device-grid">
        {devices.map((device, index) => {
          const Icon = device.icon;

          return (
            <div className="device-card" key={index}>

              <div className="device-card-top">
                <div className="device-icon">
                  <Icon size={24} />
                </div>

                <span
                  className={`device-status ${
                    device.available ? "online" : "warning"
                  }`}
                >
                  <span />
                  {device.available ? "Data Available" : "No Data"}
                </span>
              </div>

              <h3>{device.name}</h3>
              <p className="device-subtitle">
                {device.subtitle}
              </p>

              <div className="device-divider" />

              <div className="device-detail-row">
                <span>Pin</span>
                <strong>{device.pin}</strong>
              </div>

              <div className="device-detail-row">
                <span>Latest Reading</span>
                <strong>{device.reading}</strong>
              </div>

            </div>
          );
        })}
      </section>

      {/* System Information */}
      <section className="system-information-card">

        <h2>System Information</h2>

        <div className="system-information-grid">
          {systemInfo.map((info, index) => (
            <div className="system-info-box" key={index}>
              <span>{info.title}</span>
              <strong>{info.value}</strong>
            </div>
          ))}
        </div>

      </section>

    </main>
  );
}

export default SystemStatus;
