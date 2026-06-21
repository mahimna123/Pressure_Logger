/**
 * app.js — Dashboard WebSocket client, Chart.js live graph, experiment control
 * Features: auto-reconnect, real-time updates (no polling), mobile-friendly
 */

const WS_URL = `${location.protocol === "https:" ? "wss" : "ws"}://${location.host}/ws`;
const MAX_CHART_POINTS = 120;
const RECONNECT_BASE_MS = 1000;
const RECONNECT_MAX_MS = 15000;

const $ = (id) => document.getElementById(id);

const els = {
  pressure: $("pressureValue"),
  peak: $("peakValue"),
  startTime: $("startTime"),
  elapsed: $("elapsed"),
  expStatus: $("expStatus"),
  wsStatus: $("wsStatus"),
  sensorStatus: $("sensorStatus"),
  sdStatus: $("sdStatus"),
  wifiStatus: $("wifiStatus"),
  btnStart: $("btnStart"),
  btnStop: $("btnStop"),
  expName: $("expName"),
  operator: $("operator"),
  batch: $("batch"),
  notes: $("notes"),
};

const chartData = {
  labels: [],
  datasets: [{
    label: "Pressure (Bar)",
    data: [],
    borderColor: "#58a6ff",
    backgroundColor: "rgba(88, 166, 255, 0.08)",
    borderWidth: 2,
    pointRadius: 0,
    tension: 0.2,
    fill: true,
  }],
};

const chart = new Chart($("pressureChart"), {
  type: "line",
  data: chartData,
  options: {
    responsive: true,
    maintainAspectRatio: false,
    animation: false,
    scales: {
      x: {
        display: true,
        ticks: { maxTicksLimit: 6, color: "#8b949e", font: { size: 10 } },
        grid: { color: "#30363d" },
      },
      y: {
        beginAtZero: true,
        suggestedMax: 25,
        ticks: { color: "#8b949e", font: { size: 10 } },
        grid: { color: "#30363d" },
        title: { display: true, text: "Bar", color: "#8b949e" },
      },
    },
    plugins: {
      legend: { display: false },
    },
  },
});

function pushChartPoint(bar, elapsedMs) {
  chartData.labels.push(formatElapsed(elapsedMs));
  chartData.datasets[0].data.push(bar);
  if (chartData.labels.length > MAX_CHART_POINTS) {
    chartData.labels.shift();
    chartData.datasets[0].data.shift();
  }
  chart.update("none");
}

function clearChart() {
  chartData.labels.length = 0;
  chartData.datasets[0].data.length = 0;
  chart.update("none");
}

function formatElapsed(ms) {
  const s = Math.floor(ms / 1000);
  const h = Math.floor(s / 3600);
  const m = Math.floor((s % 3600) / 60);
  const sec = s % 60;
  return [h, m, sec].map((v) => String(v).padStart(2, "0")).join(":");
}

function setBadge(el, ok, labelOk, labelFail) {
  el.textContent = ok ? labelOk : labelFail;
  el.className = "badge " + (ok ? "ok" : "fail");
}

let experimentRunning = false;

function handleLiveData(d) {
  els.pressure.textContent = Number(d.pressure_bar).toFixed(2);
  els.peak.textContent = Number(d.peak_pressure_bar).toFixed(2);

  setBadge(els.sensorStatus, d.sensor_ok, "Sensor: OK", "Sensor: FAULT");
  setBadge(els.sdStatus, d.sd_ok, "SD: OK", "SD: FAULT");
  setBadge(els.wifiStatus, d.wifi_ok, "WiFi: OK", "WiFi: OFF");

  const running = !!d.experiment_running;
  if (running !== experimentRunning) {
    experimentRunning = running;
    toggleForm(running);
    if (running) {
      clearChart();
      if (d.experiment_name) els.expName.value = d.experiment_name;
      if (d.operator) els.operator.value = d.operator;
      if (d.batch_number) els.batch.value = d.batch_number;
      if (d.notes) els.notes.value = d.notes;
    }
  }

  if (running) {
    els.expStatus.textContent = "RUNNING";
    els.expStatus.style.color = "#3fb950";
    els.startTime.textContent = d.start_time || "—";
    els.elapsed.textContent = formatElapsed(d.elapsed_ms || 0);
    pushChartPoint(d.pressure_bar, d.elapsed_ms || 0);
  } else {
    els.expStatus.textContent = "Idle";
    els.expStatus.style.color = "";
  }

  els.btnStart.disabled = running;
  els.btnStop.disabled = !running;
}

function toggleForm(running) {
  ["expName", "operator", "batch", "notes"].forEach((id) => {
    $(id).disabled = running;
  });
}

let ws = null;
let reconnectDelay = RECONNECT_BASE_MS;
let reconnectTimer = null;

function connectWebSocket() {
  if (ws && (ws.readyState === WebSocket.OPEN || ws.readyState === WebSocket.CONNECTING)) {
    return;
  }

  ws = new WebSocket(WS_URL);

  ws.onopen = () => {
    reconnectDelay = RECONNECT_BASE_MS;
    setBadge(els.wsStatus, true, "WS: Connected", "WS: Disconnected");
  };

  ws.onmessage = (evt) => {
    try {
      const d = JSON.parse(evt.data);
      if (d.type === "live") {
        handleLiveData(d);
      }
    } catch (e) {
      console.warn("[WS] Bad message", e);
    }
  };

  ws.onclose = () => {
    setBadge(els.wsStatus, false, "WS: Connected", "WS: Disconnected");
    scheduleReconnect();
  };

  ws.onerror = () => {
    ws.close();
  };
}

function scheduleReconnect() {
  clearTimeout(reconnectTimer);
  reconnectTimer = setTimeout(() => {
    reconnectDelay = Math.min(reconnectDelay * 2, RECONNECT_MAX_MS);
    connectWebSocket();
  }, reconnectDelay);
}

els.btnStart.addEventListener("click", async () => {
  const body = {
    experiment_name: els.expName.value.trim() || "Unnamed",
    operator: els.operator.value.trim(),
    batch_number: els.batch.value.trim(),
    notes: els.notes.value.trim(),
  };

  try {
    const res = await fetch("/api/experiment/start", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(body),
    });
    const data = await res.json();
    if (!data.ok) {
      alert("Start failed: " + (data.error || "Unknown error"));
    }
  } catch (e) {
    alert("Network error starting experiment");
  }
});

els.btnStop.addEventListener("click", async () => {
  if (!confirm("Stop experiment and save data?")) {
    return;
  }
  try {
    const res = await fetch("/api/experiment/stop", { method: "POST" });
    const data = await res.json();
    if (!data.ok) {
      alert("Stop failed");
    }
  } catch (e) {
    alert("Network error stopping experiment");
  }
});

connectWebSocket();

setInterval(() => {
  if (ws && ws.readyState === WebSocket.OPEN) {
    ws.send("ping");
  }
}, 30000);
