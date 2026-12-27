// ESP32 Smart Water Pump Monitoring and Control System
// NOT certified motor protection. Read documentation/safety_information.md first.
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <PZEM004Tv30.h>
#include <math.h>
#include "secrets.h"  // copy secrets.example.h to secrets.h and set AP_PASSWORD

// ---------- Wi-Fi access point ----------
const char* AP_SSID = "PumpMonitor-ESP32";
static_assert(sizeof(AP_PASSWORD) >= 9, "AP_PASSWORD must be at least 8 characters");

IPAddress localIP(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

WebServer server(80);

// ---------- Pins ----------
#define FILL_TRIG 5
#define FILL_ECHO 18
#define SOURCE_TRIG 19
#define SOURCE_ECHO 23
#define RELAY1 26
#define RELAY2 27
#define VIBRATION_PIN 32
#define LCD_SDA 21
#define LCD_SCL 22
#define PZEM_RX 16
#define PZEM_TX 17
#define LCD_ADDR 0x27  // some backpacks use 0x3F

// ---------- Configuration ----------
const float TANK_HEIGHT = 30.0;       // cm
const float SENSOR_OFFSET_CM = 0.0;   // sensor height above the "100%" water level. HC-SR04 cannot read < ~2-3 cm,
                                      // so mount it 5 cm or more above full level and set this value.
const float MIN_VALID_DISTANCE_CM = 2.0;

const float MIN_VOLTAGE = 200.0;      // example limits, set from the motor nameplate
const float MAX_VOLTAGE = 250.0;
const float MAX_CURRENT = 5.0;

const float FILL_START_LEVEL = 20.0;
const float FILL_STOP_LEVEL = 95.0;
const float SOURCE_MIN_LEVEL = 10.0;

const int SENSOR_FAIL_LIMIT = 3;              // consecutive bad ultrasonic readings before fault
const int VIBRATION_TRIP_SAMPLES = 3;         // consecutive samples (500 ms each) before fault
const unsigned long MIN_OFF_TIME_MS = 30000;  // anti-short-cycle delay (also applies after boot)

// Confirm both on real hardware.
const bool RELAY_ACTIVE_LOW = true;
const int VIBRATION_ACTIVE_LEVEL = HIGH;

// ---------- Objects ----------
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);
PZEM004Tv30 pzem(Serial2, PZEM_RX, PZEM_TX);

// ---------- State ----------
struct Tank {
  float distance = NAN;
  float percent = NAN;
  bool valid = false;
  uint8_t fails = 0;
};

Tank fillTank, sourceTank;

float voltage = NAN, current = NAN, power = NAN;
float energy = NAN, frequency = NAN, pf = NAN;

bool pzemValid = false;
int pzemErrorCount = 0;

bool vibrationDetected = false;
int vibrationCount = 0;

bool pumpRunning = false;
bool autoMode = true;
bool faultLatched = false;
String faultMessage = "NONE";

unsigned long lastSensorRead = 0, lastPzemRead = 0;
unsigned long lastLCDUpdate = 0, lastSerialPrint = 0;
unsigned long lastPumpStop = 0;
int lcdPage = 0;

// ---------- Relay / pump ----------
void relayWrite(int pin, bool on) {
  if (RELAY_ACTIVE_LOW) {
    digitalWrite(pin, on ? LOW : HIGH);
  } else {
    digitalWrite(pin, on ? HIGH : LOW);
  }
}

void pumpOFF() {
  relayWrite(RELAY1, false);  // always drive the relay off, log only on change
  if (pumpRunning) {
    pumpRunning = false;
    lastPumpStop = millis();
    Serial.println("PUMP OFF");
  }
}

void tripFault(const String &message) {
  if (!faultLatched) {
    faultMessage = message;
    Serial.print("FAULT: ");
    Serial.println(message);
  }
  faultLatched = true;
  pumpOFF();
}

bool electricalReadingsSafe() {
  if (!pzemValid) return false;
  if (!isfinite(voltage) || !isfinite(current)) return false;
  if (voltage < MIN_VOLTAGE || voltage > MAX_VOLTAGE) return false;
  if (current > MAX_CURRENT) return false;
  return true;
}

bool sensorsSafe() {
  return fillTank.valid && sourceTank.valid;
}

// Returns nullptr if the pump may start, otherwise the reason it may not.
const char* startBlockReason() {
  if (faultLatched) return "FAULT ACTIVE";
  if (!pzemValid) return "NO PZEM DATA";
  if (!electricalReadingsSafe()) return "ELECTRICAL LIMITS";
  if (!sensorsSafe()) return "TANK SENSOR ERROR";
  if (vibrationDetected) return "VIBRATION";
  if (sourceTank.percent <= SOURCE_MIN_LEVEL) return "SOURCE TANK LOW";
  if (fillTank.percent >= FILL_STOP_LEVEL) return "FILL TANK FULL";
  if (millis() - lastPumpStop < MIN_OFF_TIME_MS) return "RESTART DELAY";
  return nullptr;
}

bool pumpON(bool logBlocked = true) {
  const char* reason = startBlockReason();
  if (reason != nullptr) {
    if (logBlocked) {
      Serial.print("START BLOCKED: ");
      Serial.println(reason);
    }
    pumpOFF();
    return false;
  }
  relayWrite(RELAY1, true);
  if (!pumpRunning) Serial.println("PUMP ON");
  pumpRunning = true;
  return true;
}

// ---------- Ultrasonic ----------
float readDistance(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(3);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0) return NAN;

  float distance = duration * 0.0343 / 2.0;
  if (distance < MIN_VALID_DISTANCE_CM || distance > 400) return NAN;
  return distance;
}

float calculatePercentage(float distance) {
  if (!isfinite(distance)) return NAN;
  float depth = (TANK_HEIGHT + SENSOR_OFFSET_CM) - distance;
  float percentage = (depth / TANK_HEIGHT) * 100.0;
  return constrain(percentage, 0.0, 100.0);
}

void updateTank(Tank &t, int trigPin, int echoPin) {
  float d = readDistance(trigPin, echoPin);

  if (isfinite(d)) {
    t.fails = 0;
    t.distance = isfinite(t.distance) ? t.distance + 0.4f * (d - t.distance) : d;  // light smoothing
    t.valid = true;
  } else {
    if (t.fails < 255) t.fails++;
    if (t.fails >= SENSOR_FAIL_LIMIT) {
      t.valid = false;
      t.distance = NAN;
    }
  }
  t.percent = t.valid ? calculatePercentage(t.distance) : NAN;
}

void readSensors() {
  updateTank(fillTank, FILL_TRIG, FILL_ECHO);
  delay(40);
  updateTank(sourceTank, SOURCE_TRIG, SOURCE_ECHO);

  if (digitalRead(VIBRATION_PIN) == VIBRATION_ACTIVE_LEVEL) {
    if (vibrationCount < 100) vibrationCount++;
  } else {
    vibrationCount = 0;
  }
  vibrationDetected = vibrationCount >= VIBRATION_TRIP_SAMPLES;

  if (fillTank.fails >= SENSOR_FAIL_LIMIT) tripFault("FILL SENSOR ERROR");
  if (sourceTank.fails >= SENSOR_FAIL_LIMIT) tripFault("SOURCE SENSOR ERROR");
  if (vibrationDetected) tripFault("VIBRATION DETECTED");

  if (pumpRunning && sourceTank.valid && sourceTank.percent <= SOURCE_MIN_LEVEL) {
    tripFault("SOURCE TANK LOW");
  }
}

// ---------- PZEM ----------
void readPZEM() {
  float v = pzem.voltage();
  float i = isfinite(v) ? pzem.current() : NAN;  // skip further reads (each can time out) if no reply

  if (!isfinite(v) || !isfinite(i)) {
    voltage = current = power = energy = frequency = pf = NAN;
    pzemValid = false;
    if (pzemErrorCount < 100) pzemErrorCount++;
    if (pzemErrorCount >= 3) tripFault("PZEM COMMUNICATION");
    return;
  }

  voltage = v;
  current = i;
  power = pzem.power();
  energy = pzem.energy();
  frequency = pzem.frequency();
  pf = pzem.pf();

  pzemValid = true;
  pzemErrorCount = 0;

  if (voltage < MIN_VOLTAGE) tripFault("UNDER VOLTAGE");
  if (voltage > MAX_VOLTAGE) tripFault("OVER VOLTAGE");
  if (current > MAX_CURRENT) tripFault("OVER CURRENT");
}

// ---------- Control ----------
// Runs every loop in BOTH modes: manual mode cannot bypass protection.
void enforceProtection() {
  if (!pumpRunning) return;

  if (faultLatched || !pzemValid || !electricalReadingsSafe() ||
      !sensorsSafe() || vibrationDetected) {
    pumpOFF();
    return;
  }

  if (fillTank.percent >= FILL_STOP_LEVEL ||
      sourceTank.percent <= SOURCE_MIN_LEVEL) {
    pumpOFF();
  }
}

void automaticControl() {
  if (!autoMode || pumpRunning) return;

  if (fillTank.valid && fillTank.percent <= FILL_START_LEVEL) {
    pumpON(false);
  }
}

void resetFault() {
  if (!pzemValid || !sensorsSafe() || !electricalReadingsSafe() || vibrationDetected) {
    Serial.println("RESET BLOCKED");
    return;
  }
  faultLatched = false;
  faultMessage = "NONE";
  Serial.println("FAULT RESET");
}

// ---------- LCD ----------
void updateLCD() {
  lcd.clear();

  switch (lcdPage) {
    case 0:
      lcd.setCursor(0, 0);
      lcd.print("V:");
      if (isfinite(voltage)) lcd.print(voltage, 1); else lcd.print("ERROR");
      lcd.print(" I:");
      if (isfinite(current)) lcd.print(current, 2); else lcd.print("ERR");

      lcd.setCursor(0, 1);
      lcd.print("P:");
      if (isfinite(power)) lcd.print(power, 0); else lcd.print("ERROR");
      lcd.print(" W");
      break;

    case 1:
      lcd.setCursor(0, 0);
      lcd.print("FILL TANK:");
      lcd.setCursor(0, 1);
      if (fillTank.valid) {
        lcd.print(fillTank.percent, 1);
        lcd.print("% ");
        lcd.print(fillTank.distance, 1);
        lcd.print("cm");
      } else {
        lcd.print("SENSOR ERROR");
      }
      break;

    case 2:
      lcd.setCursor(0, 0);
      lcd.print("SOURCE TANK:");
      lcd.setCursor(0, 1);
      if (sourceTank.valid) {
        lcd.print(sourceTank.percent, 1);
        lcd.print("% ");
        lcd.print(sourceTank.distance, 1);
        lcd.print("cm");
      } else {
        lcd.print("SENSOR ERROR");
      }
      break;

    case 3:
      lcd.setCursor(0, 0);
      lcd.print("PUMP:");
      lcd.print(pumpRunning ? "ON " : "OFF");
      lcd.print(autoMode ? " AUTO" : " MAN");

      lcd.setCursor(0, 1);
      if (faultLatched) {
        lcd.print("FAULT:");
        lcd.print(faultMessage.substring(0, 10));
      } else {
        lcd.print(vibrationDetected ? "VIBRATION!" : "SYSTEM NORMAL");
      }
      break;
  }

  lcdPage = (lcdPage + 1) % 4;
}

// ---------- Dashboard ----------
const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Smart Pump Monitor</title>
<style>
* { box-sizing: border-box; }
body { margin: 0; padding: 18px; background: #0f172a; color: #e2e8f0; font-family: Arial, sans-serif; }
.container { max-width: 1000px; margin: auto; }
h1 { color: #38bdf8; font-size: 22px; letter-spacing: 1px; }
h2 { font-size: 16px; color: #94a3b8; }
.grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 12px; }
.card { background: #1e293b; padding: 16px; border-radius: 10px; border-top: 3px solid #334155; }
.label { color: #94a3b8; font-size: 13px; text-transform: uppercase; }
.value { font-size: 24px; font-weight: bold; margin-top: 8px; }
.sub { color: #94a3b8; font-size: 13px; margin-top: 4px; }
.bar { height: 10px; background: #0f172a; border-radius: 6px; margin-top: 10px; overflow: hidden; }
.bar > div { height: 100%; width: 0; background: #38bdf8; transition: width .4s; }
.status { padding: 12px; margin: 12px 0; border-radius: 8px; font-weight: bold; }
.ok { background: #14532d; color: #bbf7d0; }
.bad { background: #7f1d1d; color: #fecaca; }
button { padding: 14px 18px; border: none; border-radius: 8px; margin: 5px 5px 5px 0; font-size: 15px; cursor: pointer; color: white; }
.on { background: #16a34a; } .off { background: #dc2626; } .mode { background: #2563eb; } .reset { background: #d97706; }
#msg { margin-top: 8px; color: #94a3b8; min-height: 20px; }
</style>
</head>
<body>
<div class="container">
<h1>SMART WATER PUMP MONITOR</h1>
<div class="status bad" id="status">Connecting...</div>

<h2>Electrical</h2>
<div class="grid">
<div class="card"><div class="label">Voltage</div><div class="value" id="voltage">--</div></div>
<div class="card"><div class="label">Current</div><div class="value" id="current">--</div></div>
<div class="card"><div class="label">Power</div><div class="value" id="power">--</div></div>
<div class="card"><div class="label">Energy</div><div class="value" id="energy">--</div></div>
<div class="card"><div class="label">Frequency</div><div class="value" id="frequency">--</div></div>
<div class="card"><div class="label">Power Factor</div><div class="value" id="pf">--</div></div>
</div>

<h2>Tanks</h2>
<div class="grid">
<div class="card"><div class="label">Filling Tank</div><div class="value" id="fill">--</div>
<div class="sub" id="fillDistance">-- cm</div><div class="bar"><div id="fillBar"></div></div></div>
<div class="card"><div class="label">Source Tank</div><div class="value" id="source">--</div>
<div class="sub" id="sourceDistance">-- cm</div><div class="bar"><div id="sourceBar"></div></div></div>
</div>

<h2>System</h2>
<div class="grid">
<div class="card"><div class="label">Vibration</div><div class="value" id="vibration">--</div></div>
<div class="card"><div class="label">Pump</div><div class="value" id="pump">--</div></div>
<div class="card"><div class="label">Mode</div><div class="value" id="mode">--</div></div>
<div class="card"><div class="label">Fault</div><div class="value" id="fault">--</div></div>
<div class="card"><div class="label">Start permitted</div><div class="value" id="block">--</div></div>
</div>

<h2>Controls</h2>
<button class="on" onclick="cmd('/on')">PUMP ON</button>
<button class="off" onclick="cmd('/off')">PUMP OFF</button>
<button class="mode" onclick="cmd('/auto')">AUTO MODE</button>
<button class="mode" onclick="cmd('/manual')">MANUAL MODE</button>
<button class="reset" onclick="cmd('/reset')">RESET FAULT</button>
<div id="msg"></div>
</div>

<script>
const $ = id => document.getElementById(id);
const f = (v, u) => (v === null || v === undefined) ? '--' : v + u;

async function update() {
  try {
    const d = await (await fetch('/api')).json();
    $('voltage').textContent = f(d.voltage, ' V');
    $('current').textContent = f(d.current, ' A');
    $('power').textContent = f(d.power, ' W');
    $('energy').textContent = f(d.energy, ' kWh');
    $('frequency').textContent = f(d.frequency, ' Hz');
    $('pf').textContent = f(d.pf, '');
    $('fill').textContent = f(d.fill, ' %');
    $('source').textContent = f(d.source, ' %');
    $('fillDistance').textContent = f(d.fillDistance, ' cm');
    $('sourceDistance').textContent = f(d.sourceDistance, ' cm');
    $('fillBar').style.width = (d.fill || 0) + '%';
    $('sourceBar').style.width = (d.source || 0) + '%';
    $('vibration').textContent = d.vibration;
    $('pump').textContent = d.pump;
    $('mode').textContent = d.mode;
    $('fault').textContent = d.fault;
    $('block').textContent = d.block;
    const ok = d.fault === 'NONE';
    $('status').className = 'status ' + (ok ? 'ok' : 'bad');
    $('status').textContent = ok ? 'SYSTEM ONLINE' : 'FAULT: ' + d.fault;
  } catch (e) {
    $('status').className = 'status bad';
    $('status').textContent = 'Dashboard connection lost';
  }
}

async function cmd(path) {
  try {
    const r = await fetch(path, { method: 'POST' });
    $('msg').textContent = await r.text();
  } catch (e) {
    $('msg').textContent = 'Command failed';
  }
  update();
}

setInterval(update, 1000);
update();
</script>
</body>
</html>
)rawliteral";

String numberJSON(float value, int decimals) {
  if (!isfinite(value)) return "null";
  return String(value, decimals);
}

void sendAPI() {
  String json = "{";

  json += "\"voltage\":" + numberJSON(voltage, 1) + ",";
  json += "\"current\":" + numberJSON(current, 2) + ",";
  json += "\"power\":" + numberJSON(power, 1) + ",";
  json += "\"energy\":" + numberJSON(energy, 3) + ",";
  json += "\"frequency\":" + numberJSON(frequency, 1) + ",";
  json += "\"pf\":" + numberJSON(pf, 2) + ",";

  json += "\"fill\":" + numberJSON(fillTank.percent, 1) + ",";
  json += "\"source\":" + numberJSON(sourceTank.percent, 1) + ",";
  json += "\"fillDistance\":" + numberJSON(fillTank.distance, 1) + ",";
  json += "\"sourceDistance\":" + numberJSON(sourceTank.distance, 1) + ",";

  json += "\"vibration\":\"";
  json += vibrationDetected ? "DETECTED" : "NORMAL";
  json += "\",\"pump\":\"";
  json += pumpRunning ? "ON" : "OFF";
  json += "\",\"mode\":\"";
  json += autoMode ? "AUTO" : "MANUAL";
  json += "\",\"fault\":\"";
  json += faultLatched ? faultMessage : "NONE";
  json += "\",\"block\":\"";
  const char* reason = startBlockReason();
  json += reason ? reason : "YES";
  json += "\"}";

  server.send(200, "application/json", json);
}

// Control commands use POST so a link or prefetch cannot trigger them.
void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", HTML_PAGE);
  });

  server.on("/api", HTTP_GET, []() {
    sendAPI();
  });

  server.on("/on", HTTP_POST, []() {
    const char* reason = startBlockReason();
    if (reason == nullptr && pumpON()) {
      server.send(200, "text/plain", "PUMP ON");
    } else {
      server.send(403, "text/plain", String("START BLOCKED: ") + (reason ? reason : "SAFETY"));
    }
  });

  server.on("/off", HTTP_POST, []() {
    autoMode = false;  // stay off: auto mode would otherwise restart the pump
    pumpOFF();
    server.send(200, "text/plain", "PUMP OFF (MANUAL MODE)");
  });

  server.on("/auto", HTTP_POST, []() {
    autoMode = true;
    server.send(200, "text/plain", "AUTO MODE");
  });

  server.on("/manual", HTTP_POST, []() {
    autoMode = false;
    server.send(200, "text/plain", "MANUAL MODE");
  });

  server.on("/reset", HTTP_POST, []() {
    resetFault();
    server.send(200, "text/plain", faultLatched ? "RESET BLOCKED" : "FAULT RESET");
  });

  server.begin();
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);

  // Drive relays to the OFF state first.
  pinMode(RELAY1, OUTPUT);
  pinMode(RELAY2, OUTPUT);
  relayWrite(RELAY1, false);
  relayWrite(RELAY2, false);

  pinMode(FILL_TRIG, OUTPUT);
  pinMode(FILL_ECHO, INPUT);
  pinMode(SOURCE_TRIG, OUTPUT);
  pinMode(SOURCE_ECHO, INPUT);
  pinMode(VIBRATION_PIN, INPUT);

  Wire.begin(LCD_SDA, LCD_SCL);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("SMART PUMP");
  lcd.setCursor(0, 1);
  lcd.print("INITIALIZING");

  Serial2.begin(9600, SERIAL_8N1, PZEM_RX, PZEM_TX);
  delay(1000);

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(localIP, gateway, subnet);
  bool apOK = WiFi.softAP(AP_SSID, AP_PASSWORD, 1, 0, 2);  // channel 1, visible, max 2 clients

  setupWebServer();

  Serial.println();
  Serial.println(apOK ? "ESP32 HOTSPOT STARTED" : "HOTSPOT START FAILED");
  Serial.print("Wi-Fi Name: ");
  Serial.println(AP_SSID);
  Serial.print("Dashboard IP: ");
  Serial.println(WiFi.softAPIP());

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(apOK ? "HOTSPOT READY" : "HOTSPOT FAILED");
  lcd.setCursor(0, 1);
  lcd.print("192.168.4.1");

  lastPumpStop = millis();  // enforce restart delay after boot
}

// ---------- Loop ----------
void loop() {
  server.handleClient();

  unsigned long now = millis();

  if (now - lastSensorRead >= 500) {
    lastSensorRead = now;
    readSensors();
  }

  if (now - lastPzemRead >= 1000) {
    lastPzemRead = now;
    readPZEM();
  }

  enforceProtection();
  automaticControl();

  if (now - lastLCDUpdate >= 2000) {
    lastLCDUpdate = now;
    updateLCD();
  }

  if (now - lastSerialPrint >= 2000) {
    lastSerialPrint = now;

    Serial.println();
    Serial.println("-------- SYSTEM STATUS --------");
    Serial.print("Voltage: ");
    Serial.println(voltage);
    Serial.print("Current: ");
    Serial.println(current);
    Serial.print("Filling tank: ");
    Serial.println(fillTank.percent);
    Serial.print("Source tank: ");
    Serial.println(sourceTank.percent);
    Serial.print("Vibration: ");
    Serial.println(vibrationDetected ? "DETECTED" : "NORMAL");
    Serial.print("Pump: ");
    Serial.println(pumpRunning ? "ON" : "OFF");
    Serial.print("Fault: ");
    Serial.println(faultLatched ? faultMessage : "NONE");
    Serial.println("-------------------------------");
  }
}
