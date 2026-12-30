const DAY = 24 * 60 * 60 * 1000;

export function startOfToday() {
  const d = new Date();
  d.setHours(0, 0, 0, 0);
  return d.getTime();
}

// مجموع اللترات من وقت معين لحد دلوقتي
export function sumSince(log, since) {
  return (log || [])
    .filter((e) => e.ts >= since)
    .reduce((sum, e) => sum + (Number(e.liters) || 0), 0);
}

// عدد مرات الري من وقت معين
export function countSince(log, since) {
  return (log || []).filter((e) => e.ts >= since).length;
}

// لترات كل يوم في آخر n يوم (للجرافات)
export function dailyLiters(log, days = 7) {
  const today = startOfToday();
  const out = [];

  for (let i = days - 1; i >= 0; i--) {
    const from = today - i * DAY;
    const to = from + DAY;
    const d = new Date(from);

    const liters = (log || [])
      .filter((e) => e.ts >= from && e.ts < to)
      .reduce((sum, e) => sum + (Number(e.liters) || 0), 0);

    out.push({
      day: `${d.getDate()}/${d.getMonth() + 1}`,
      liters: Number(liters.toFixed(3))
    });
  }

  return out;
}

export const DAYS = { DAY, WEEK: 7 * DAY, MONTH: 30 * DAY };
