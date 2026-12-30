
import React from "react";

function SensorCard({ icon: Icon, title, value, unit, status, color }) {
  return (
    <div className="sensor-card">

      <div className="sensor-card-top">
        <div className={`sensor-icon ${color}`}>
          <Icon size={23} />
        </div>

        <span className={`sensor-badge ${status === "Low" ? "low" : "optimal"}`}>
          {status}
        </span>
      </div>

      <p className="sensor-title">{title}</p>

      <div className="sensor-value">
        {value} <span>{unit}</span>
      </div>

    </div>
  );
}

export default SensorCard;
