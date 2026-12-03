(() => {
  'use strict';

  const defaults = { warning: 1500, critical: 2500, interval: 1000 };
  const state = {
    samples: [], alarms: [], config: { ...defaults },
    configUpdated: false, connected: false, connectionSeen: false,
    discoverySeen: false, notifications: 0, writes: 0, faults: 0,
    latestAlarm: '', fileNames: [], sources: new Set(), mode: 'idle'
  };

  const byId = (id) => document.getElementById(id);
  const esc = (value) => String(value).replace(/[&<>"']/g, (char) => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
  })[char]);

  function parseTime(line, fallback) {
    const clock = line.match(/\[(\d{2}):(\d{2}):(\d{2})\.(\d{1,6})/);
    if (clock) return `${clock[1]}:${clock[2]}:${clock[3]}`;
    const uptime = line.match(/uptime=(\d+)\s*s/);
    return uptime ? `${uptime[1]} s` : `sample ${fallback}`;
  }

  function addAlarm(time, name, detail) {
    const normalized = name.toLowerCase();
    if (!['normal', 'warning', 'critical', 'sensor_fault'].includes(normalized)) return;
    const previous = state.alarms[state.alarms.length - 1];
    if (previous && previous.name === normalized) {
      state.latestAlarm = normalized;
      return;
    }
    state.alarms.push({ time, name: normalized, detail });
    state.latestAlarm = normalized;
    if (normalized === 'sensor_fault') state.faults++;
  }

  function appendCentralSample(line, time, field) {
    const rx = {
      temperature: /(?:initial|notify)\s+temperature=(-?\d+)\.(\d{2})\s*C/i,
      humidity: /(?:initial|notify)\s+humidity=(\d+)\.(\d{2})\s*%RH/i,
      vibration: /(?:initial|notify)\s+vibration_rms=(\d+)\s*mg/i,
      battery: /(?:initial|notify)\s+battery_estimate=(\d+)\s*%/i
    }[field];
    const match = line.match(rx);
    if (!match) return false;
    let sample = state.samples[state.samples.length - 1];
    if (field === 'temperature' || !sample) {
      sample = { time, temperature: null, humidity: null, vibration: null, battery: null };
      state.samples.push(sample);
    }
    if (field === 'temperature') sample.temperature = Number(match[1]) + Number(match[2]) / 100 * (Number(match[1]) < 0 ? -1 : 1);
    if (field === 'humidity') sample.humidity = Number(match[1]) + Number(match[2]) / 100;
    if (field === 'vibration') sample.vibration = Number(match[1]);
    if (field === 'battery') sample.battery = Number(match[1]);
    if (field !== 'temperature') sample.time = time;
    if (field !== 'battery') state.notifications++;
    return true;
  }

  function updateConfig(line) {
    let match = line.match(/configuration accepted:\s*interval=(\d+)\s*ms\s+warning=(\d+)\s*mg\s+critical=(\d+)\s*mg/i);
    if (match) {
      state.config = { interval: Number(match[1]), warning: Number(match[2]), critical: Number(match[3]) };
      state.configUpdated = true;
      state.writes += 3;
      return true;
    }
    match = line.match(/configuration acknowledged:\s*(measurement_interval|warning_threshold|critical_threshold)=(\d+)/i);
    if (!match) return false;
    const key = { measurement_interval: 'interval', warning_threshold: 'warning', critical_threshold: 'critical' }[match[1].toLowerCase()];
    state.config[key] = Number(match[2]);
    state.configUpdated = true;
    state.writes++;
    return true;
  }

  function consumeLine(line, ordinal) {
    const time = parseTime(line, ordinal);
    const peripheral = line.match(/(simulated|SHT45\+ADXL1002) telemetry\s+temp=(-?\d+\.\d+)\s*C\s+humidity=(-?\d+\.\d+)\s*%RH\s+vibration=(\d+)\s*mg\s+battery_estimate=(\d+)\s*%/i);
    if (peripheral) {
      const source = peripheral[1].toLowerCase() === 'simulated' ? 'SIMULATED' : 'SHT45 + ADXL1002';
      state.sources.add(source);
      state.samples.push({ time, temperature: Number(peripheral[2]), humidity: Number(peripheral[3]), vibration: Number(peripheral[4]), battery: Number(peripheral[5]), source });
    } else {
      appendCentralSample(line, time, 'temperature');
      appendCentralSample(line, time, 'humidity');
      appendCentralSample(line, time, 'vibration');
      appendCentralSample(line, time, 'battery');
    }

    updateConfig(line);
    if (/BLE link established to Sentinel-BLE|BLE central connected/i.test(line)) {
      state.connected = true; state.connectionSeen = true;
    }
    if (/BLE link lost|BLE central disconnected/i.test(line)) {
      state.connected = false; state.connectionSeen = true;
    }
    if (/Sentinel GATT service discovered/i.test(line)) state.discoverySeen = true;

    let alarm = line.match(/alarm state transition:\s*(NORMAL|WARNING|CRITICAL|SENSOR_FAULT)/i);
    if (alarm) addAlarm(time, alarm[1], 'Peripheral alarm state transition');
    alarm = line.match(/(?:initial|notify)\s+device_status=(NORMAL|WARNING|CRITICAL|SENSOR_FAULT)/i);
    if (alarm) addAlarm(time, alarm[1], 'GATT device status');
    if (/sensor fault profile active/i.test(line)) addAlarm(time, 'SENSOR_FAULT', 'Simulated sensor backend fault');
    if (/warning_alarm=ACTIVE/i.test(line)) addAlarm(time, 'WARNING', 'Warning alarm notification active');
    if (/critical_alarm=ACTIVE/i.test(line)) addAlarm(time, 'CRITICAL', 'Critical alarm notification active');
  }

  function reset() {
    state.samples = [];
    state.alarms = [];
    state.config = { ...defaults };
    state.configUpdated = false;
    state.connected = false;
    state.connectionSeen = false;
    state.discoverySeen = false;
    state.notifications = 0;
    state.writes = 0;
    state.faults = 0;
    state.latestAlarm = '';
    state.fileNames = [];
    state.sources = new Set();
    state.mode = 'idle';
  }

  function previewSoftwareProfile() {
    const profiles = [
      { alarm: 'normal', temperature: 24.8, humidity: 45.2, vibration: 500 },
      { alarm: 'warning', temperature: 27.6, humidity: 49, vibration: 1750 },
      { alarm: 'critical', temperature: 31.4, humidity: 52, vibration: 3200 },
      { alarm: 'sensor_fault', temperature: null, humidity: null, vibration: null },
      { alarm: 'normal', temperature: 24.8, humidity: 45.2, vibration: 500 }
    ];
    reset();
    state.mode = 'profile';
    state.sources.add('SOFTWARE PROFILE');
    profiles.forEach((profile, phase) => {
      addAlarm(`profile ${phase + 1}`, profile.alarm, 'Generated software profile; not a sensor or BLE observation');
      if (profile.alarm === 'sensor_fault') return;
      for (let sample = 0; sample < 6; sample++) {
        state.samples.push({
          time: `phase ${phase + 1} · sample ${sample + 1}`,
          temperature: profile.temperature,
          humidity: profile.humidity,
          vibration: profile.vibration,
          battery: 95,
          source: 'SOFTWARE PROFILE'
        });
      }
    });
    render();
  }

  function rangeText(values, digits = 2) {
    const valid = values.filter(Number.isFinite);
    if (!valid.length) return 'No samples';
    const low = Math.min(...valid).toFixed(digits);
    const high = Math.max(...valid).toFixed(digits);
    return `${low} – ${high}`;
  }

  function renderChart() {
    const values = state.samples.map((sample) => sample.vibration).filter(Number.isFinite);
    const svg = byId('trendChart');
    const empty = byId('chartEmpty');
    if (!values.length) {
      svg.hidden = true;
      empty.hidden = false;
      byId('chartDesc').textContent = 'No vibration samples were found in the selected data source.';
      return;
    }
    svg.hidden = false;
    empty.hidden = true;
    const width = 760, height = 280;
    const left = 52, right = 22, top = 17, bottom = 30;
    const plotWidth = width - left - right, plotHeight = height - top - bottom;
    const maxValue = Math.max(3000, state.config.critical * 1.12, ...values) * 1.05;
    const x = (index) => left + (values.length < 2 ? plotWidth / 2 : index * plotWidth / (values.length - 1));
    const y = (value) => top + plotHeight - value / maxValue * plotHeight;
    const grid = [];
    for (let tick = 0; tick <= 4; tick++) {
      const value = maxValue * tick / 4;
      const py = y(value);
      grid.push(`<line class="grid-line" x1="${left}" y1="${py}" x2="${width - right}" y2="${py}"></line>`);
      grid.push(`<text class="axis-text" x="${left - 9}" y="${py + 3}" text-anchor="end">${Math.round(value)}</text>`);
    }
    byId('chartGrid').innerHTML = grid.join('');

    const warningY = y(state.config.warning), criticalY = y(state.config.critical);
    byId('thresholdLines').innerHTML = [
      `<line class="threshold-line warning-line" x1="${left}" y1="${warningY}" x2="${width - right}" y2="${warningY}"></line>`,
      `<text class="threshold-label warning-text" x="${width - right - 2}" y="${warningY - 5}" text-anchor="end">WARN ${state.config.warning} mg</text>`,
      `<line class="threshold-line critical-line" x1="${left}" y1="${criticalY}" x2="${width - right}" y2="${criticalY}"></line>`,
      `<text class="threshold-label critical-text" x="${width - right - 2}" y="${criticalY - 5}" text-anchor="end">CRITICAL ${state.config.critical} mg</text>`
    ].join('');
    const points = values.map((value, index) => [x(index), y(value)]);
    const path = points.map(([px, py], index) => `${index ? 'L' : 'M'} ${px.toFixed(1)} ${py.toFixed(1)}`).join(' ');
    const area = `${path} L ${points[points.length - 1][0].toFixed(1)} ${y(0).toFixed(1)} L ${points[0][0].toFixed(1)} ${y(0).toFixed(1)} Z`;
    byId('trendLine').setAttribute('d', path);
    byId('trendArea').setAttribute('d', area);
    byId('trendPoints').innerHTML = points.map(([px, py], index) => `<circle class="trend-point" cx="${px}" cy="${py}" r="3.5"><title>Sample ${index + 1}: ${values[index]} mg</title></circle>`).join('');
    const firstTime = state.samples.find((sample) => Number.isFinite(sample.vibration))?.time || 'first';
    const lastTime = [...state.samples].reverse().find((sample) => Number.isFinite(sample.vibration))?.time || 'last';
    byId('chartAxis').innerHTML = `<text class="axis-text" x="${left}" y="${height - 7}">${esc(firstTime)}</text><text class="axis-text" x="${width - right}" y="${height - 7}" text-anchor="end">${esc(lastTime)}</text>`;
    const sampleKind = state.mode === 'profile' ? 'software-profile' : 'imported';
    byId('chartDesc').textContent = `${values.length} ${sampleKind} vibration samples in mg. Warning threshold ${state.config.warning} mg; critical threshold ${state.config.critical} mg.`;
  }

  function renderEvents() {
    const rows = state.alarms.slice(-8).reverse();
    byId('eventCount').textContent = `${state.alarms.length} EVENT${state.alarms.length === 1 ? '' : 'S'}`;
    if (!rows.length) {
      byId('alarmEvents').innerHTML = '<tr><td colspan="3" class="table-empty">Alarm transitions will appear here when present in the log.</td></tr>';
      return;
    }
    byId('alarmEvents').innerHTML = rows.map((event) => `<tr><td class="mono">${esc(event.time)}</td><td><span class="event-state" data-alarm="${esc(event.name)}">${esc(event.name.replace('_', ' ').toUpperCase())}</span></td><td>${esc(event.detail)}</td></tr>`).join('');
  }

  function render() {
    const samples = state.samples;
    const vibration = samples.map((sample) => sample.vibration).filter(Number.isFinite);
    const temperature = samples.map((sample) => sample.temperature).filter(Number.isFinite);
    const humidity = samples.map((sample) => sample.humidity).filter(Number.isFinite);
    const last = samples[samples.length - 1] || {};
    byId('vibrationValue').textContent = Number.isFinite(last.vibration) ? last.vibration.toFixed(0) : '—';
    byId('temperatureValue').textContent = Number.isFinite(last.temperature) ? last.temperature.toFixed(2) : '—';
    byId('humidityValue').textContent = Number.isFinite(last.humidity) ? last.humidity.toFixed(2) : '—';
    byId('vibrationRange').textContent = vibration.length ? `Peak ${Math.max(...vibration)} mg` : 'No samples';
    byId('temperatureRange').textContent = temperature.length ? `${rangeText(temperature)} °C` : 'No samples';
    byId('humidityRange').textContent = humidity.length ? `${rangeText(humidity)} %RH` : 'No samples';
    const sourceLabel = state.sources.size ? [...state.sources].join(' / ') : (samples.length ? 'BLE TRACE' : 'NO SOURCE');
    byId('vibrationSource').textContent = sourceLabel;
    byId('temperatureSource').textContent = sourceLabel;
    byId('humiditySource').textContent = sourceLabel;
    byId('batteryValue').textContent = Number.isFinite(last.battery) ? `BAT ${last.battery}% SIM` : 'BAT —';
    const alarm = state.latestAlarm || (samples.length ? 'normal' : '');
    byId('alarmValue').textContent = alarm ? alarm.replace('_', ' ').toUpperCase() : 'NO TRACE';
    byId('alarmValue').dataset.alarm = alarm || 'none';
    byId('alarmDot').dataset.alarm = alarm || 'none';
    byId('alarmSummary').textContent = `${state.alarms.length} recorded alarm events`;
    byId('sampleCount').textContent = `${samples.length} SAMPLE${samples.length === 1 ? '' : 'S'}`;
    byId('warningThreshold').textContent = state.config.warning;
    byId('criticalThreshold').textContent = state.config.critical;
    byId('measurementInterval').textContent = state.config.interval;
    byId('configBadge').textContent = state.configUpdated ? 'TRACE ACKNOWLEDGED' : 'DEFAULTS';
    byId('configBadge').dataset.config = state.configUpdated ? 'accepted' : 'default';
    byId('bleConnection').textContent = state.connectionSeen ? (state.connected ? 'Connected' : 'Disconnected') : 'Not observed';
    byId('gattDiscovery').textContent = state.discoverySeen ? 'Sentinel service found' : 'Not observed';
    byId('notificationCount').textContent = state.notifications.toLocaleString();
    byId('writeCount').textContent = state.writes.toLocaleString();
    byId('faultCount').textContent = state.faults.toLocaleString();
    const sources = state.sources.size ? ` Firmware source marker: ${esc([...state.sources].join(' / '))}.` : '';
    const hasData = state.fileNames.length > 0 || state.mode === 'profile';
    byId('linkState').dataset.state = !hasData ? 'empty' : (state.mode === 'profile' ? 'disconnected' : (state.connected ? 'connected' : 'disconnected'));
    byId('linkState').lastElementChild.textContent = !hasData ? 'NO DATA LOADED' : (state.mode === 'profile' ? 'SOFTWARE PROFILE · NO BLE' : (state.connected ? 'BLE CONNECTED' : 'UART TRACE LOADED'));
    let note;
    if (state.mode === 'profile') {
      note = 'Software profile: fixed deterministic values generated in this browser to preview the trend and threshold map. These are not firmware logs, physical measurements, or a BLE connection. Battery estimate is simulated.';
    } else if (state.fileNames.length) {
      note = `Loaded ${esc(state.fileNames.join(', '))}. Parsed locally; file contents are user-provided and are not independently checked for calibration, physical origin, or battery validity.${sources}`;
    } else {
      note = 'Dashboard is idle. Import an unmodified UART log or preview the software sensor profile. Battery estimate is always simulated.';
    }
    byId('sourceNote').innerHTML = `<span class="source-dot" aria-hidden="true"></span><span>${note}</span>`;
    byId('clearButton').disabled = !hasData;
    renderChart();
    renderEvents();
  }

  async function loadFiles(files) {
    if (!files.length) return;
    reset();
    state.mode = 'log';
    for (const file of files) {
      state.fileNames.push(file.name);
      const text = await file.text();
      text.split(/\r?\n/).forEach((line, index) => consumeLine(line, index + 1));
    }
    render();
  }

  byId('loadButton').addEventListener('click', () => byId('traceInput').click());
  byId('profileButton').addEventListener('click', previewSoftwareProfile);
  byId('traceInput').addEventListener('change', (event) => loadFiles(Array.from(event.target.files || [])));
  byId('clearButton').addEventListener('click', () => { reset(); byId('traceInput').value = ''; render(); });
  render();
})();
