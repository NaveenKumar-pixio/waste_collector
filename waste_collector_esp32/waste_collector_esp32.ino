/*********
  Water Waste Collector Robot - ESP32
  Compatible with ESP32 Arduino Core v3.x
*********/

#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

const char* ssid = "Convey";
const char* password = "12345678";

// ── Motor Pins ────────────────────────────────────────────
#define LEFT_EN        32
#define LEFT_IN1       33
#define LEFT_IN2       25
#define RIGHT_EN       26
#define RIGHT_IN1      27
#define RIGHT_IN2      14
#define CUTTER_RELAY   12
#define CONVEYOR_RELAY 13

// ── PWM Settings (ESP32 Core v3.x - no channels needed) ──
#define PWM_FREQ    1000
#define PWM_RES     10    // 10-bit = 0-1023

// States
int cutterState   = 0;
int conveyorState = 0;
String movement   = "STOP";

// LCD (SDA=21, SCL=22 default on ESP32)
LiquidCrystal_I2C lcd(0x27, 16, 2);

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8"/>
<meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no"/>
<title>WasteBot Control</title>
<link href="https://fonts.googleapis.com/css2?family=Rajdhani:wght@400;500;600;700&family=Share+Tech+Mono&display=swap" rel="stylesheet"/>
<style>
  *, *::before, *::after { box-sizing: border-box; margin: 0; padding: 0; }
  :root {
    --bg:     #0a0c0f;
    --panel:  #111318;
    --border: #1e2330;
    --accent: #00e5ff;
    --green:  #00ff88;
    --red:    #ff3b5c;
    --text:   #c8d0e0;
    --dim:    #4a5568;
    --glow:   0 0 20px rgba(0,229,255,0.3);
  }
  body {
    font-family: 'Rajdhani', sans-serif;
    background: var(--bg); color: var(--text);
    min-height: 100vh; display: flex;
    flex-direction: column; align-items: center;
    padding: 16px; overflow-x: hidden;
  }
  body::before {
    content: ''; position: fixed; inset: 0;
    background-image:
      linear-gradient(rgba(0,229,255,0.03) 1px, transparent 1px),
      linear-gradient(90deg, rgba(0,229,255,0.03) 1px, transparent 1px);
    background-size: 40px 40px; pointer-events: none; z-index: 0;
  }
  .container {
    position: relative; z-index: 1; width: 100%;
    max-width: 480px; display: flex; flex-direction: column; gap: 14px;
  }
  .header {
    display: flex; align-items: center; justify-content: space-between;
    padding: 12px 16px; background: var(--panel);
    border: 1px solid var(--border); border-top: 2px solid var(--accent); border-radius: 4px;
  }
  .logo { display: flex; align-items: center; gap: 10px; }
  .logo-icon {
    width: 36px; height: 36px;
    background: linear-gradient(135deg, var(--accent), #0080ff);
    border-radius: 6px; display: flex; align-items: center; justify-content: center; font-size: 18px;
  }
  .logo-text .title { font-size: 1.3rem; font-weight: 700; color: #fff; letter-spacing: 1px; }
  .logo-text .sub   { font-size: 0.7rem; color: var(--dim); font-family: 'Share Tech Mono', monospace; letter-spacing: 2px; }
  .status-dot {
    display: flex; align-items: center; gap: 6px;
    font-family: 'Share Tech Mono', monospace; font-size: 0.72rem; color: var(--green);
  }
  .status-dot::before {
    content: ''; width: 8px; height: 8px; background: var(--green);
    border-radius: 50%; animation: blink 1.5s ease-in-out infinite; box-shadow: 0 0 8px var(--green);
  }
  @keyframes blink { 0%,100%{opacity:1} 50%{opacity:0.3} }
  .movement-bar {
    background: var(--panel); border: 1px solid var(--border);
    border-radius: 4px; padding: 10px 16px;
    display: flex; align-items: center; justify-content: space-between;
  }
  .mv-label { font-size: 0.75rem; color: var(--dim); font-family: 'Share Tech Mono', monospace; letter-spacing: 2px; }
  .mv-value {
    font-family: 'Share Tech Mono', monospace; font-size: 1.1rem; font-weight: 700;
    color: var(--accent); letter-spacing: 3px; text-shadow: var(--glow); transition: color 0.2s;
  }
  .mv-arrows {
    display: grid; grid-template-columns: repeat(3, 28px); grid-template-rows: repeat(3, 28px); gap: 3px;
  }
  .arrow {
    width: 28px; height: 28px; border: 1px solid var(--border); border-radius: 3px;
    display: flex; align-items: center; justify-content: center;
    font-size: 12px; color: var(--dim); background: #0d0f14; transition: all 0.1s;
  }
  .arrow.active {
    background: rgba(0,229,255,0.15); border-color: var(--accent);
    color: var(--accent); box-shadow: 0 0 10px rgba(0,229,255,0.3);
  }
  .arrow.empty { border-color: transparent; background: transparent; }
  .toggles { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }
  .toggle-card {
    background: var(--panel); border: 1px solid var(--border); border-radius: 6px;
    padding: 14px; cursor: pointer; user-select: none; transition: all 0.15s;
    -webkit-tap-highlight-color: transparent; position: relative; overflow: hidden;
  }
  .toggle-card::after {
    content: ''; position: absolute; inset: 0;
    background: radial-gradient(circle at center, rgba(255,255,255,0.08), transparent 70%);
    opacity: 0; transition: opacity 0.2s;
  }
  .toggle-card:active::after { opacity: 1; }
  .toggle-card.on { border-color: var(--green); background: rgba(0,255,136,0.05); }
  .toggle-card.on .tc-indicator { background: var(--green); box-shadow: 0 0 10px var(--green); }
  .toggle-card.on .tc-status { color: var(--green); }
  .toggle-card.on .tc-name   { color: #fff; }
  .tc-top { display: flex; justify-content: space-between; align-items: flex-start; margin-bottom: 8px; }
  .tc-icon { font-size: 1.5rem; }
  .tc-indicator { width: 10px; height: 10px; border-radius: 50%; background: var(--dim); transition: all 0.2s; }
  .tc-name   { font-size: 1rem; font-weight: 700; color: var(--dim); letter-spacing: 1px; transition: color 0.2s; }
  .tc-status { font-family: 'Share Tech Mono', monospace; font-size: 0.75rem; color: var(--dim); margin-top: 2px; transition: color 0.2s; }
  .joystick-section {
    background: var(--panel); border: 1px solid var(--border); border-radius: 6px;
    padding: 16px; display: flex; flex-direction: column; align-items: center; gap: 12px;
  }
  .js-label { font-size: 0.7rem; font-family: 'Share Tech Mono', monospace; color: var(--dim); letter-spacing: 3px; align-self: flex-start; }
  .joystick-wrap { position: relative; width: 260px; height: 260px; touch-action: none; }
  .js-outer {
    position: absolute; inset: 0; border-radius: 50%;
    background: radial-gradient(circle, #0d1017 60%, #080a0d 100%);
    border: 2px solid var(--border);
    box-shadow: inset 0 2px 20px rgba(0,0,0,0.5), 0 0 0 1px rgba(0,229,255,0.05);
  }
  .js-outer::before {
    content: ''; position: absolute; inset: 8px;
    border-radius: 50%; border: 1px dashed rgba(0,229,255,0.08);
  }
  .js-dir {
    position: absolute; font-family: 'Share Tech Mono', monospace;
    font-size: 0.62rem; color: rgba(0,229,255,0.25); letter-spacing: 1px; pointer-events: none;
  }
  .js-dir.up    { top: 12px;    left: 50%;  transform: translateX(-50%); }
  .js-dir.down  { bottom: 12px; left: 50%;  transform: translateX(-50%); }
  .js-dir.left  { left: 12px;   top: 50%;   transform: translateY(-50%); }
  .js-dir.right { right: 12px;  top: 50%;   transform: translateY(-50%); }
  .js-cross { position: absolute; inset: 0; pointer-events: none; }
  .js-cross::before {
    content: ''; position: absolute; left: 50%; top: 20px; width: 1px; bottom: 20px;
    background: linear-gradient(to bottom, transparent, rgba(0,229,255,0.08), transparent);
  }
  .js-cross::after {
    content: ''; position: absolute; top: 50%; left: 20px; height: 1px; right: 20px;
    background: linear-gradient(to right, transparent, rgba(0,229,255,0.08), transparent);
  }
  #jsKnob {
    position: absolute; width: 80px; height: 80px; border-radius: 50%;
    background: radial-gradient(circle at 35% 35%, #2a3a4a, #111820);
    border: 2px solid rgba(0,229,255,0.4);
    box-shadow: 0 4px 20px rgba(0,0,0,0.6), 0 0 20px rgba(0,229,255,0.15), inset 0 1px 0 rgba(255,255,255,0.1);
    cursor: grab; transform: translate(-50%, -50%);
    will-change: left, top; touch-action: none; user-select: none; -webkit-user-select: none;
  }
  #jsKnob.active {
    cursor: grabbing;
    box-shadow: 0 4px 20px rgba(0,0,0,0.6), 0 0 30px rgba(0,229,255,0.4), inset 0 1px 0 rgba(255,255,255,0.1);
    border-color: var(--accent);
  }
  #jsKnob::after {
    content: ''; position: absolute; width: 16px; height: 16px;
    background: radial-gradient(circle, var(--accent), rgba(0,229,255,0.3));
    border-radius: 50%; top: 50%; left: 50%; transform: translate(-50%, -50%);
    box-shadow: 0 0 10px var(--accent);
  }
  .speed-ring-wrap { position: absolute; inset: -6px; pointer-events: none; }
  #speedRing { width: 100%; height: 100%; transform: rotate(-90deg); overflow: visible; }
  #speedArc {
    fill: none; stroke: var(--accent); stroke-width: 3; stroke-linecap: round;
    filter: drop-shadow(0 0 4px var(--accent)); transition: stroke-dashoffset 0.05s;
  }
  .js-speed-readout { display: flex; gap: 20px; font-family: 'Share Tech Mono', monospace; font-size: 0.75rem; }
  .js-metric { text-align: center; }
  .js-metric .val { font-size: 1.1rem; color: var(--accent); }
  .js-metric .lbl { font-size: 0.6rem; color: var(--dim); letter-spacing: 2px; }
  .footer { text-align: center; font-family: 'Share Tech Mono', monospace; font-size: 0.62rem; color: var(--dim); padding-bottom: 8px; letter-spacing: 1px; }
</style>
</head>
<body>
<div class="container">
  <header class="header">
    <div class="logo">
      <div class="logo-icon">🤖</div>
      <div class="logo-text">
        <div class="title">WASTEBOT</div>
        <div class="sub">ESP32 · CONTROL SYSTEM</div>
      </div>
    </div>
    <div class="status-dot" id="connStatus">ONLINE</div>
  </header>

  <div class="movement-bar">
    <div>
      <div class="mv-label">MOVEMENT STATUS</div>
      <div class="mv-value" id="mvText">STOP</div>
    </div>
    <div class="mv-arrows">
      <div class="arrow empty"></div>
      <div class="arrow" id="arFwd">▲</div>
      <div class="arrow empty"></div>
      <div class="arrow" id="arLeft">◀</div>
      <div class="arrow" id="arStop">■</div>
      <div class="arrow" id="arRight">▶</div>
      <div class="arrow empty"></div>
      <div class="arrow" id="arBwd">▼</div>
      <div class="arrow empty"></div>
    </div>
  </div>

  <div class="toggles">
    <div class="toggle-card" id="cutterCard" onclick="toggleDevice('cutter')">
      <div class="tc-top"><div class="tc-icon">⚙️</div><div class="tc-indicator" id="cutterInd"></div></div>
      <div class="tc-name">CUTTER</div>
      <div class="tc-status" id="cutterStatus">OFF</div>
    </div>
    <div class="toggle-card" id="conveyorCard" onclick="toggleDevice('conveyor')">
      <div class="tc-top"><div class="tc-icon">📦</div><div class="tc-indicator" id="conveyorInd"></div></div>
      <div class="tc-name">CONVEYOR</div>
      <div class="tc-status" id="conveyorStatus">OFF</div>
    </div>
  </div>

  <div class="joystick-section">
    <div class="js-label">// DRIVE CONTROL</div>
    <div class="joystick-wrap" id="jsWrap">
      <div class="js-outer"></div>
      <div class="js-cross"></div>
      <div class="js-dir up">FWD</div>
      <div class="js-dir down">BWD</div>
      <div class="js-dir left">L</div>
      <div class="js-dir right">R</div>
      <div id="jsKnob">
        <div class="speed-ring-wrap">
          <svg id="speedRing" viewBox="-6 -6 92 92">
            <circle cx="40" cy="40" r="43" fill="none" stroke="rgba(0,229,255,0.06)" stroke-width="3"/>
            <circle id="speedArc" cx="40" cy="40" r="43" stroke-dasharray="270.2" stroke-dashoffset="270.2"/>
          </svg>
        </div>
      </div>
    </div>
    <div class="js-speed-readout">
      <div class="js-metric"><div class="val" id="speedVal">0</div><div class="lbl">SPEED %</div></div>
      <div class="js-metric"><div class="val" id="angleVal">—</div><div class="lbl">ANGLE °</div></div>
      <div class="js-metric"><div class="val" id="xVal">0</div><div class="lbl">X AXIS</div></div>
      <div class="js-metric"><div class="val" id="yVal">0</div><div class="lbl">Y AXIS</div></div>
    </div>
  </div>

  <div class="footer">ESP32 · WEBSOCKET · v2.1</div>
</div>

<script>
var gateway = `ws://${window.location.hostname}/ws`;
var websocket, wsReady = false;

function initWebSocket() {
  websocket = new WebSocket(gateway);
  websocket.onopen    = () => { wsReady = true;  setConnStatus(true);  };
  websocket.onclose   = () => { wsReady = false; setConnStatus(false); setTimeout(initWebSocket, 2000); };
  websocket.onmessage = onMessage;
}
function setConnStatus(ok) {
  var el = document.getElementById('connStatus');
  el.textContent = ok ? 'ONLINE' : 'OFFLINE';
  el.style.color = ok ? 'var(--green)' : 'var(--red)';
}
function sendWS(data) {
  if (wsReady && websocket.readyState === WebSocket.OPEN)
    websocket.send(typeof data === 'string' ? data : JSON.stringify(data));
}
function onMessage(event) {
  try {
    var d = JSON.parse(event.data);
    updateMovement(d.movement || 'STOP');
    setCard('cutter',   !!d.cutter);
    setCard('conveyor', !!d.conveyor);
  } catch(e) {}
}
function toggleDevice(dev) { sendWS('toggle_' + dev); }
function setCard(dev, on) {
  document.getElementById(dev + 'Card').classList.toggle('on', on);
  document.getElementById(dev + 'Status').textContent = on ? 'RUNNING' : 'OFF';
}
function updateMovement(mv) {
  document.getElementById('mvText').textContent = mv;
  ['Fwd','Bwd','Left','Right','Stop'].forEach(d =>
    document.getElementById('ar' + d).classList.remove('active'));
  var map = { FWD:'arFwd', BWD:'arBwd', LEFT:'arLeft', RIGHT:'arRight', STOP:'arStop', MOVING:'arStop' };
  if (map[mv]) document.getElementById(map[mv]).classList.add('active');
}
(function() {
  var wrap = document.getElementById('jsWrap');
  var knob = document.getElementById('jsKnob');
  var arc  = document.getElementById('speedArc');
  var arcC = 270.2;
  var rect, cx, cy, maxR;
  var active = false, lastSend = 0, animFrame = null;
  var pendingX = 0, pendingY = 0, pendingSpeed = 0, pendingAngle = 0;
  var THROTTLE = 40;

  function recalc() {
    rect = wrap.getBoundingClientRect();
    cx = rect.width / 2; cy = rect.height / 2;
    maxR = rect.width / 2 - 10;
    knob.style.left = cx + 'px'; knob.style.top = cy + 'px';
  }
  recalc();
  window.addEventListener('resize', recalc);

  function getXY(e) {
    var src = e.touches ? e.touches[0] : e;
    return { x: src.clientX, y: src.clientY };
  }
  function onStart(e) {
    e.preventDefault(); active = true;
    knob.classList.add('active'); recalc(); onMove(e);
  }
  function onMove(e) {
    if (!active) return;
    e.preventDefault();
    var p = getXY(e);
    var dx = p.x - rect.left - cx;
    var dy = p.y - rect.top  - cy;
    var dist = Math.sqrt(dx*dx + dy*dy);
    if (dist > maxR) { dx = dx/dist*maxR; dy = dy/dist*maxR; dist = maxR; }
    knob.style.left = (cx + dx) + 'px';
    knob.style.top  = (cy + dy) + 'px';
    var speed = Math.round(dist / maxR * 100);
    var angleDeg = Math.round(Math.atan2(dy, dx) * 180 / Math.PI);
    if (angleDeg < 0) angleDeg += 360;
    arc.style.strokeDashoffset = arcC * (1 - speed / 100);
    document.getElementById('speedVal').textContent = speed;
    document.getElementById('angleVal').textContent = angleDeg;
    document.getElementById('xVal').textContent     = Math.round(dx);
    document.getElementById('yVal').textContent     = Math.round(dy);
    pendingX = Math.round(dx); pendingY = Math.round(dy);
    pendingSpeed = speed; pendingAngle = angleDeg;
    schedSend();
  }
  function onEnd(e) {
    if (!active) return;
    active = false; knob.classList.remove('active');
    knob.style.transition = 'left 0.25s cubic-bezier(0.34,1.56,0.64,1), top 0.25s cubic-bezier(0.34,1.56,0.64,1)';
    knob.style.left = cx + 'px'; knob.style.top = cy + 'px';
    setTimeout(() => knob.style.transition = '', 300);
    arc.style.strokeDashoffset = arcC;
    document.getElementById('speedVal').textContent = '0';
    document.getElementById('angleVal').textContent = '—';
    document.getElementById('xVal').textContent = '0';
    document.getElementById('yVal').textContent = '0';
    sendWS({x:0, y:0, speed:0, angle:0});
    updateMovement('STOP');
  }
  function schedSend() {
    if (animFrame) return;
    animFrame = requestAnimationFrame(() => {
      animFrame = null;
      var now = Date.now();
      if (now - lastSend >= THROTTLE) {
        lastSend = now;
        sendWS({x: pendingX, y: pendingY, speed: pendingSpeed, angle: pendingAngle});
      } else { setTimeout(schedSend, THROTTLE - (Date.now() - lastSend)); }
    });
  }
  wrap.addEventListener('pointerdown',     onStart, {passive: false});
  window.addEventListener('pointermove',   onMove,  {passive: false});
  window.addEventListener('pointerup',     onEnd,   {passive: false});
  window.addEventListener('pointercancel', onEnd,   {passive: false});
  wrap.addEventListener('touchstart',      onStart, {passive: false});
  window.addEventListener('touchmove',     onMove,  {passive: false});
  window.addEventListener('touchend',      onEnd,   {passive: false});
})();

window.addEventListener('load', initWebSocket);
</script>
</body>
</html>
)rawliteral";

// ── Forward declarations ───────────────────────────────────
void updateLCD();
void notifyClients();

// ── Notify clients ────────────────────────────────────────
void notifyClients() {
    String output = "{\"cutter\":"   + String(cutterState)  +
                    ",\"conveyor\":" + String(conveyorState) +
                    ",\"movement\":\"" + movement + "\"}";
    ws.textAll(output);
}

// ── WebSocket handler ─────────────────────────────────────
void handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
    AwsFrameInfo *info = (AwsFrameInfo*)arg;
    if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
        data[len] = 0;
        String message = (char*)data;

        if (message.startsWith("toggle_")) {
            if (message == "toggle_cutter") {
                cutterState = !cutterState;
                digitalWrite(CUTTER_RELAY, cutterState ? LOW : HIGH);
            } else if (message == "toggle_conveyor") {
                conveyorState = !conveyorState;
                digitalWrite(CONVEYOR_RELAY, conveyorState ? LOW : HIGH);
            }
            notifyClients();
            updateLCD();
            return;
        }

        // Manual JSON parse
        int x = 0, y = 0, speed = 0;
        int xi = message.indexOf("\"x\":");
        int yi = message.indexOf("\"y\":");
        int si = message.indexOf("\"speed\":");
        if (xi != -1) x     = message.substring(xi + 4).toInt();
        if (yi != -1) y     = message.substring(yi + 4).toInt();
        if (si != -1) speed = message.substring(si + 8).toInt();

        float nx = x / 120.0f;
        float ny = y / 120.0f;

        float forward     = -ny;
        float turn        =  nx;
        float left_speed  = forward + turn;
        float right_speed = forward - turn;

        float max_val = max(1.0f, max(abs(left_speed), abs(right_speed)));
        left_speed  /= max_val;
        right_speed /= max_val;

        float scale   = min(1.0f, speed / 100.0f);
        int left_pwm  = (int)(abs(left_speed)  * 1023 * scale);
        int right_pwm = (int)(abs(right_speed) * 1023 * scale);

        bool left_fwd  = left_speed  >= 0;
        bool right_fwd = right_speed >= 0;

        // Left motor
        if (left_pwm == 0) {
            digitalWrite(LEFT_IN1, LOW); digitalWrite(LEFT_IN2, LOW);
        } else {
            digitalWrite(LEFT_IN1, left_fwd ? HIGH : LOW);
            digitalWrite(LEFT_IN2, left_fwd ? LOW  : HIGH);
        }
        ledcWrite(LEFT_EN, left_pwm);

        // Right motor
        if (right_pwm == 0) {
            digitalWrite(RIGHT_IN1, LOW); digitalWrite(RIGHT_IN2, LOW);
        } else {
            digitalWrite(RIGHT_IN1, right_fwd ? HIGH : LOW);
            digitalWrite(RIGHT_IN2, right_fwd ? LOW  : HIGH);
        }
        ledcWrite(RIGHT_EN, right_pwm);

        if (left_pwm == 0 && right_pwm == 0)       movement = "STOP";
        else if (abs(forward) > abs(turn) + 0.2)    movement = forward > 0 ? "FWD" : "BWD";
        else if (abs(turn) > abs(forward) + 0.2)    movement = turn > 0 ? "RIGHT" : "LEFT";
        else                                         movement = "MOVING";

        notifyClients();
        updateLCD();
    }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client,
             AwsEventType type, void *arg, uint8_t *data, size_t len) {
    switch (type) {
        case WS_EVT_CONNECT:    notifyClients(); break;
        case WS_EVT_DISCONNECT: break;
        case WS_EVT_DATA:       handleWebSocketMessage(arg, data, len); break;
        case WS_EVT_PONG:
        case WS_EVT_ERROR:      break;
    }
}

void initWebSocket() {
    ws.onEvent(onEvent);
    server.addHandler(&ws);
}

String processor(const String& var) {
    if (var == "MOVEMENT") return movement;
    return String();
}

void setMotorOff() {
    digitalWrite(LEFT_IN1,  LOW); digitalWrite(LEFT_IN2,  LOW); ledcWrite(LEFT_EN,  0);
    digitalWrite(RIGHT_IN1, LOW); digitalWrite(RIGHT_IN2, LOW); ledcWrite(RIGHT_EN, 0);
}

void updateLCD() {
    lcd.setCursor(0, 0);
    lcd.print("IP:");
    lcd.print(WiFi.localIP());
    lcd.setCursor(0, 1);
    String cut  = cutterState  ? "ON" : "OF";
    String conv = conveyorState ? "ON" : "OF";
    char   mov  = movement.charAt(0);
    lcd.print("Cu:" + cut + " Co:" + conv + " M:" + String(mov) + "   ");
}

void setup() {
    Serial.begin(115200);

    // Motor direction pins
    pinMode(LEFT_IN1,  OUTPUT); pinMode(LEFT_IN2,  OUTPUT);
    pinMode(RIGHT_IN1, OUTPUT); pinMode(RIGHT_IN2, OUTPUT);
    pinMode(CUTTER_RELAY,   OUTPUT);
    pinMode(CONVEYOR_RELAY, OUTPUT);

    // ✅ ESP32 Core v3.x PWM — ledcAttach(pin, freq, resolution)
    // No channels, no ledcSetup, no ledcAttachPin needed
    ledcAttach(LEFT_EN,  PWM_FREQ, PWM_RES);
    ledcAttach(RIGHT_EN, PWM_FREQ, PWM_RES);

    // All OFF initially
    digitalWrite(CUTTER_RELAY,   HIGH);
    digitalWrite(CONVEYOR_RELAY, HIGH);
    setMotorOff();

    // LCD
    Wire.begin(21, 22);
    lcd.init();
    lcd.backlight();
    lcd.print("Connecting WiFi..");

    // WiFi
    WiFi.begin(ssid, password);
    Serial.print("Connecting");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500); Serial.print(".");
    }
    Serial.println("\nConnected! IP: " + WiFi.localIP().toString());

    lcd.clear();
    lcd.print("IP:");
    lcd.print(WiFi.localIP());
    updateLCD();

    // WebSocket & Server
    initWebSocket();
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send_P(200, "text/html", index_html, processor);
    });
    server.begin();
    Serial.println("Server started!");
}

void loop() {
    ws.cleanupClients();
}
