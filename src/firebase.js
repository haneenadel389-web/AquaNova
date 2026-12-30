
import { initializeApp } from "firebase/app";
import { getAuth } from "firebase/auth";
import { getDatabase } from "firebase/database";

const firebaseConfig = {
  apiKey: "AIzaSyBLiSJNNfFEUOqZlOLYkCThYhqkuMvMss4",
  authDomain: "aquanova-52fb0.firebaseapp.com",
  databaseURL: "https://aquanova-52fb0-default-rtdb.firebaseio.com",
  projectId: "aquanova-52fb0",
  storageBucket: "aquanova-52fb0.firebasestorage.app",
  messagingSenderId: "939850828707",
  appId: "1:939850828707:web:d217c37e831acdc8206816",
  measurementId: "G-VSLQLR0L0H"
};

const app = initializeApp(firebaseConfig);

export const auth = getAuth(app);
export const database = getDatabase(app);

   