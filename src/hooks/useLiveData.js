import { useEffect, useState } from "react";
import {
  ref,
  onValue,
  query,
  limitToLast
} from "firebase/database";
import { database } from "../firebase";

// بيسمع على sensors / pump / device بس (مش الـ root)
// عشان مانحملش الـ history كله مع كل تحديث.
// بيرجّع data = null لحد ما التلات nodes يوصلوا.
export default function useLiveData() {
  const [data, setData] = useState({
    sensors: null,
    pump: null,
    device: null
  });
  const [connectionError, setConnectionError] = useState(false);
  const [now, setNow] = useState(Date.now());

  useEffect(() => {
    const unsubs = ["sensors", "pump", "device"].map((key) =>
      onValue(
        ref(database, key),
        (snap) => {
          setData((prev) => ({ ...prev, [key]: snap.val() || {} }));
          setConnectionError(false);
        },
        () => setConnectionError(true)
      )
    );

    // بنحدّث الوقت كل 5 ثواني عشان حالة Online/Offline تتغير
    // حتى لو الـ ESP وقف ومفيش داتا جديدة وصلت
    const timer = setInterval(() => setNow(Date.now()), 5000);

    return () => {
      unsubs.forEach((u) => u());
      clearInterval(timer);
    };
  }, []);

  const ready =
    data.sensors !== null && data.pump !== null && data.device !== null;

  return { data: ready ? data : null, connectionError, now };
}

// آخر n عنصر من node فيها push keys (readings / irrigationLog)
// بيرجّع null أثناء التحميل، وبعدها array مرتبة من الأقدم للأحدث.
export function useHistory(path, limit = 60) {
  const [items, setItems] = useState(null);

  useEffect(() => {
    const q = query(ref(database, path), limitToLast(limit));

    const unsub = onValue(
      q,
      (snap) => {
        const arr = [];
        snap.forEach((child) => {
          arr.push({ id: child.key, ...child.val() });
        });
        setItems(arr);
      },
      () => setItems([])
    );

    return () => unsub();
  }, [path, limit]);

  return items;
}
