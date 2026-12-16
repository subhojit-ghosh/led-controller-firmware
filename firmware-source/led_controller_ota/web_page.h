// =============================================================================
//  web_page.h - the control page served at http://led.local
//
//  Plain HTML + CSS + JS in one string. The page polls /api/state a few times
//  per second, so changes made with the physical button show up here too.
// =============================================================================
#pragma once

const char WEB_PAGE[] = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>LED Controller</title>
<style>
  :root {
    --bg: #0f1115; --card: #1a1d24; --line: #2a2e37;
    --text: #e8eaed; --muted: #8a8f98; --accent: #ff3b30;
  }
  * { box-sizing: border-box; }
  body { margin: 0; font-family: -apple-system, system-ui, sans-serif;
         background: var(--bg); color: var(--text); }
  main { max-width: 460px; margin: 0 auto; padding: 20px 16px 40px; }
  header { display: flex; justify-content: space-between; align-items: baseline;
           margin-bottom: 16px; }
  h1 { font-size: 20px; margin: 0; }
  .muted { color: var(--muted); font-size: 13px; }
  .card { background: var(--card); border: 1px solid var(--line);
          border-radius: 14px; padding: 16px; margin-bottom: 14px; }
  .label { font-size: 12px; text-transform: uppercase; letter-spacing: .06em;
           color: var(--muted); margin: 0 0 10px; }
  #current { font-size: 26px; font-weight: 600; margin: 0 0 14px; }
  .leds { display: flex; justify-content: space-between; padding: 0 6px; }
  .led { width: 44px; height: 44px; border-radius: 50%;
         border: 2px solid #3a1512; background: rgba(255, 59, 48, .12);
         transition: background .08s, box-shadow .08s; }
  .grid { display: grid; grid-template-columns: repeat(2, 1fr); gap: 8px; }
  .seg  { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
  button { font: inherit; color: var(--text); background: #232731;
           border: 1px solid var(--line); border-radius: 10px; padding: 12px;
           cursor: pointer; }
  button.on { background: var(--accent); border-color: var(--accent); color: #fff; }
  .banner { display: none; background: #2b2410; border: 1px solid #5a4a12;
            color: #f5d36b; border-radius: 10px; padding: 10px 12px;
            font-size: 14px; margin-bottom: 14px; }
</style>
</head>
<body>
<main>
  <header>
    <h1>LED Controller</h1>
    <span class="muted" id="version"></span>
  </header>

  <div class="banner" id="update"></div>

  <div class="card">
    <p class="label">Now playing</p>
    <div id="current">...</div>
    <div class="leds" id="leds"></div>
  </div>

  <div class="card">
    <p class="label">Pattern</p>
    <div class="grid" id="patterns"></div>
  </div>

  <div class="card">
    <p class="label">Brightness</p>
    <div class="seg" id="brightness"></div>
  </div>

  <p class="muted" id="status">Connecting...</p>
</main>

<script>
  const $ = (id) => document.getElementById(id);
  let built = false;      // buttons created from the first state
  let busy = false;       // a poll is in flight
  let failures = 0;

  // Create the LED dots and buttons once, from the device's lists
  function build(state) {
    $('leds').innerHTML = state.leds.map(() => '<div class="led"></div>').join('');
    $('patterns').innerHTML = state.patterns
      .map((name, i) => `<button data-index="${i}">${name}</button>`).join('');
    $('brightness').innerHTML = state.brightnessLevels
      .map((pct, i) => `<button data-index="${i}">${pct}%</button>`).join('');

    $('patterns').onclick = (e) => {
      const b = e.target.closest('button');
      if (b) send('/api/pattern', b.dataset.index);
    };
    $('brightness').onclick = (e) => {
      const b = e.target.closest('button');
      if (b) send('/api/brightness', b.dataset.index);
    };
    built = true;
  }

  function render(state) {
    if (!built) build(state);

    $('version').textContent = `${state.version} (build ${state.build})`;
    $('current').textContent = (state.auto ? `Auto · ${state.playing}` : state.playing) +
      (state.number >= 0 ? `  = ${state.number}` : '');

    [...$('patterns').children].forEach((b, i) => b.classList.toggle('on', i === state.pattern));
    [...$('brightness').children].forEach((b, i) => b.classList.toggle('on', i === state.brightness));

    // LED dots glow like the real LEDs (pattern level x brightness)
    const scale = state.brightnessLevels[state.brightness] / 100;
    [...$('leds').children].forEach((dot, i) => {
      const v = (state.leds[i] / 255) * scale;
      dot.style.background = `rgba(255, 59, 48, ${0.12 + 0.88 * v})`;
      dot.style.boxShadow = v > 0.05 ? `0 0 ${4 + 22 * v}px rgba(255, 59, 48, ${v})` : 'none';
    });

    const banner = $('update');
    if (state.updateAvailable) {
      banner.style.display = 'block';
      banner.textContent = `Update ${state.updateVersion} is ready. ` +
        'On the device: hold the button 5 s, then 2 s to install.';
    } else {
      banner.style.display = 'none';
    }

    $('status').textContent = `Live · WiFi ${state.rssi} dBm`;
  }

  // fetch() has no timeout of its own: one lost request could hang for
  // minutes and freeze the page. Give up after 3 s and try again.
  async function request(path, options = {}) {
    const res = await fetch(path, { cache: 'no-store', signal: AbortSignal.timeout(3000), ...options });
    if (!res.ok) throw new Error(`HTTP ${res.status}`);
    return res.json();
  }

  async function poll() {
    if (busy || document.hidden) return;   // pause while the tab is hidden
    busy = true;
    try {
      render(await request('/api/state'));
      failures = 0;
    } catch (e) {
      if (++failures > 2) $('status').textContent = 'Reconnecting... (same WiFi?)';
    } finally {
      busy = false;
    }
  }

  async function send(path, index) {
    try {
      render(await request(path, { method: 'POST', body: new URLSearchParams({ index }) }));
    } catch (e) {
      $('status').textContent = 'Command failed, retrying connection...';
    }
  }

  poll();
  setInterval(poll, 500);
  document.addEventListener('visibilitychange', poll);   // refresh on return
</script>
</body>
</html>
)rawliteral";
