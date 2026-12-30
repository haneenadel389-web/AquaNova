
import React, { useEffect, useState } from "react";

import {
  onAuthStateChanged,
  signInWithEmailAndPassword,
  signOut
} from "firebase/auth";

import { auth } from "./firebase";

import Sidebar from "./components/Sidebar";
import Dashboard from "./pages/Dashboard";
import PlantMonitoring from "./pages/PlantMonitoring";
import IrrigationControl from "./pages/IrrigationControl";
import SystemStatus from "./pages/SystemStatus";

function App() {
  const [activePage, setActivePage] = useState("Dashboard");

  const [user, setUser] = useState(null);
  const [loading, setLoading] = useState(true);

  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");

  const [error, setError] = useState("");
  const [loggingIn, setLoggingIn] = useState(false);

  useEffect(() => {
    const unsubscribe = onAuthStateChanged(
      auth,
      (currentUser) => {
        setUser(currentUser);
        setLoading(false);
      },
      () => {
        setError("Unable to verify authentication. Please refresh.");
        setLoading(false);
      }
    );

    return () => unsubscribe();
  }, []);

  const handleLogin = async (e) => {
    e.preventDefault();

    setError("");
    setLoggingIn(true);

    try {
      await signInWithEmailAndPassword(auth, email, password);
      setPassword("");
    } catch (err) {
      setError("Invalid email or password. Please try again.");
    } finally {
      setLoggingIn(false);
    }
  };

  const handleLogout = async () => {
    try {
      await signOut(auth);
      setActivePage("Dashboard");
      setPassword("");
      setError("");
    } catch (err) {
      setError("Unable to sign out. Please try again.");
    }
  };

  if (loading) {
    return (
      <div className="auth-loading">
        Loading AquaNova...
      </div>
    );
  }

  if (!user) {
    return (
      <div
        style={{
          minHeight: "100vh",
          display: "flex",
          justifyContent: "center",
          alignItems: "center",
          background: "#f4f7f4",
          fontFamily: "Arial, sans-serif"
        }}
      >
        <form
          onSubmit={handleLogin}
          style={{
            width: "340px",
            padding: "35px",
            background: "white",
            borderRadius: "16px",
            boxShadow: "0 4px 20px rgba(0,0,0,0.08)"
          }}
        >
          <h1 style={{ color: "#2e7d32", textAlign: "center" }}>
            AquaNova
          </h1>

          <p style={{ textAlign: "center", color: "#777" }}>
            Smart Irrigation System
          </p>

          <label>Email</label>

          <input
            type="email"
            value={email}
            onChange={(e) => setEmail(e.target.value)}
            placeholder="Enter your email"
            required
            style={{
              width: "100%",
              padding: "12px",
              margin: "8px 0 18px",
              boxSizing: "border-box",
              border: "1px solid #ddd",
              borderRadius: "8px"
            }}
          />

          <label>Password</label>

          <input
            type="password"
            value={password}
            onChange={(e) => setPassword(e.target.value)}
            placeholder="Enter your password"
            required
            style={{
              width: "100%",
              padding: "12px",
              margin: "8px 0 18px",
              boxSizing: "border-box",
              border: "1px solid #ddd",
              borderRadius: "8px"
            }}
          />

          {error && (
            <p style={{ color: "red", fontSize: "14px" }}>
              {error}
            </p>
          )}

          <button
            type="submit"
            disabled={loggingIn}
            style={{
              width: "100%",
              padding: "13px",
              background: "#2e7d32",
              color: "white",
              border: "none",
              borderRadius: "8px",
              cursor: loggingIn ? "not-allowed" : "pointer"
            }}
          >
            {loggingIn ? "Signing in..." : "Sign In"}
          </button>
        </form>
      </div>
    );
  }

  return (
    <div className="app-layout">

      <Sidebar
        activePage={activePage}
        onNavigate={setActivePage}
        onLogout={handleLogout}
      />

      <main className="page-content">

        {activePage === "Dashboard" && <Dashboard />}

        {activePage === "Plant Monitoring" && <PlantMonitoring />}

        {activePage === "Irrigation Control" && <IrrigationControl />}

        {activePage === "System Status" && <SystemStatus />}

      </main>

    </div>
  );
}

export default App;
