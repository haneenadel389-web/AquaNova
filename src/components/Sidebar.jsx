
import React from "react";

import {
  LayoutDashboard,
  Sprout,
  Droplets,
  Activity,
  Waves,
  LogOut
} from "lucide-react";

function Sidebar({ activePage, onNavigate, onLogout }) {
  const menuItems = [
    { name: "Dashboard", icon: LayoutDashboard },
    { name: "Plant Monitoring", icon: Sprout },
    { name: "Irrigation Control", icon: Droplets },
    { name: "System Status", icon: Activity }
  ];

  return (
    <aside className="sidebar">

      {/* Logo */}
      <div className="logo">
        <div className="logo-icon">
          <Waves size={25} />
        </div>

        <h2>AquaNova</h2>
      </div>

      {/* Navigation */}
      <div className="menu-section">
        <p className="menu-title">MENU</p>

        <nav className="menu">
          {menuItems.map((item) => {
            const Icon = item.icon;

            return (
              <button
                key={item.name}
                className={`menu-item ${
                  activePage === item.name ? "active" : ""
                }`}
                onClick={() => onNavigate(item.name)}
              >
                <Icon size={22} />
                <span>{item.name}</span>
              </button>
            );
          })}
        </nav>
      </div>

      {/* Sidebar Footer */}
      <div className="sidebar-footer">

        <span className="online-dot"></span>

        <div>
          <strong>Firebase Connected</strong>
          <p>Live data integration</p>
        </div>

      </div>

      {/* Logout */}
      <button
        className="menu-item logout-button"
        onClick={onLogout}
      >
        <LogOut size={22} />
        <span>Logout</span>
      </button>

    </aside>
  );
}

export default Sidebar;
