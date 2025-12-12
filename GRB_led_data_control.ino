// WLED-like simple controller for ESP8266 (FastLED + simple web UI)
// Change WIFI_SSID and WIFI_PASS or it will create SoftAP "WLED_Sim_XXXX"
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <FastLED.h>

#define LED_PIN    D4        // change to your pin (D4 = GPIO2)
#define NUM_LEDS   60        // change to number of LEDs
#define LED_TYPE   WS2812B
#define COLOR_ORDER GRB

CRGB leds[NUM_LEDS];

const char* WIFI_SSID = "your_ssid";      // <-- set your WiFi SSID (or leave empty to force AP)
const char* WIFI_PASS = "your_password";  // <-- set your WiFi password

ESP8266WebServer server(80);

uint8_t currentR = 255;
uint8_t currentG = 0;
uint8_t currentB = 0;
uint8_t brightnessVal = 128; // 0-255
int effect = 0; // 0=solid,1=blink,2=rainbow
unsigned long lastMillis = 0;
bool blinkOn = true;
uint8_t rainbowHue = 0;

void setAll(uint8_t r, uint8_t g, uint8_t b) {
  for (int i=0;i<NUM_LEDS;i++) leds[i] = CRGB(r,g,b);
  FastLED.setBrightness(map(brightnessVal,0,255,0,255));
  FastLED.show();
}

String htmlPage() {
  String s = "<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'/>";
  s += "<title>WLED-Sim</title>";
  s += "<style>body{font-family:Arial;margin:10px;} .btn{padding:6px 10px;margin:4px;} label{display:block;margin-top:8px;}</style>";
  s += "</head><body><h3>WLED-like ESP8266</h3>";
  s += "<label>Color: <input type='color' id='col' value='#ff0000' onchange='sendColor()'></label>";
  s += "<label>Brightness: <input type='range' id='bri' min='0' max='255' value='"+String(brightnessVal)+"' oninput='sendBrightness()'></label>";
  s += "<label>Effect:</label>";
  s += "<button class='btn' onclick='setEffect(0)'>Solid</button>";
  s += "<button class='btn' onclick='setEffect(1)'>Blink</button>";
  s += "<button class='btn' onclick='setEffect(2)'>Rainbow</button>";
  s += "<p>Status: <span id='status'>-</span></p>";
  s += "<script>function httpGet(url){fetch(url).then(r=>r.text()).then(t=>document.getElementById('status').innerText=t);}\
  function sendColor(){let c=document.getElementById('col').value;let r=parseInt(c.substr(1,2),16);let g=parseInt(c.substr(3,2),16);let b=parseInt(c.substr(5,2),16);httpGet('/set?cmd=color&r='+r+'&g='+g+'&b='+b);}\
  function sendBrightness(){let v=document.getElementById('bri').value;httpGet('/set?cmd=bri&v='+v);}\
  function setEffect(e){httpGet('/set?cmd=effect&e='+e);}\
  // load current state on open\
  window.onload=function(){fetch('/state').then(r=>r.json()).then(j=>{document.getElementById('col').value=j.hex;document.getElementById('bri').value=j.bri;document.getElementById('status').innerText='ok';});};</script>";
  s += "</body></html>";
  return s;
}

String toHexColor(uint8_t r, uint8_t g, uint8_t b) {
  char buf[8];
  sprintf(buf, "#%02X%02X%02X", r, g, b);
  return String(buf);
}

void handleRoot() {
  server.send(200, "text/html", htmlPage());
}

void handleSet() {
  if (!server.hasArg("cmd")) { server.send(400, "text/plain", "no cmd"); return; }
  String cmd = server.arg("cmd");
  if (cmd == "color") {
    if (server.hasArg("r") && server.hasArg("g") && server.hasArg("b")) {
      currentR = server.arg("r").toInt();
      currentG = server.arg("g").toInt();
      currentB = server.arg("b").toInt();
      effect = 0; // switch to solid when color manual set
      setAll(currentR, currentG, currentB);
      server.send(200, "text/plain", "color set");
      return;
    }
  } else if (cmd == "bri") {
    if (server.hasArg("v")) {
      brightnessVal = constrain(server.arg("v").toInt(), 0, 255);
      FastLED.setBrightness(map(brightnessVal,0,255,0,255));
      FastLED.show();
      server.send(200, "text/plain", "brightness set");
      return;
    }
  } else if (cmd == "effect") {
    if (server.hasArg("e")) {
      effect = server.arg("e").toInt();
      server.send(200, "text/plain", "effect set");
      return;
    }
  }
  server.send(400, "text/plain", "bad args");
}

void handleState() {
  String out = "{";
  out += "\"r\":" + String(currentR) + ",";
  out += "\"g\":" + String(currentG) + ",";
  out += "\"b\":" + String(currentB) + ",";
  out += "\"bri\":" + String(brightnessVal) + ",";
  out += "\"effect\":" + String(effect) + ",";
  out += "\"hex\":\"" + toHexColor(currentR,currentG,currentB) + "\"";
  out += "}";
  server.send(200, "application/json", out);
}

void connectWiFi() {
  if (String(WIFI_SSID) == "" || String(WIFI_SSID) == "your_ssid") {
    // Force AP if not configured
    WiFi.softAP("WLED_Sim_AP");
    IPAddress ip = WiFi.softAPIP();
    Serial.print("Started AP: ");
    Serial.println(ip);
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to WiFi");
  unsigned long start = millis();
  while (millis() - start < 7000) { // try 7 seconds
    if (WiFi.status() == WL_CONNECTED) break;
    delay(250);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("");
    Serial.print("Connected, IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("");
    Serial.println("Failed to connect, starting AP...");
    WiFi.softAP("WLED_Sim_AP");
    Serial.print("AP IP: ");
    Serial.println(WiFi.softAPIP());
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS);
  FastLED.setBrightness(map(brightnessVal,0,255,0,255));
  setAll(currentR, currentG, currentB);

  connectWiFi();

  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.on("/state", handleState);
  server.begin();
  Serial.println("HTTP server started");
}

void loop() {
  server.handleClient();

  unsigned long now = millis();

  if (effect == 0) {
    // solid - already set on change
  } else if (effect == 1) {
    // blink
    if (now - lastMillis > 500) {
      lastMillis = now;
      blinkOn = !blinkOn;
      if (blinkOn) setAll(currentR, currentG, currentB);
      else setAll(0,0,0);
    }
  } else if (effect == 2) {
    // rainbow
    // simple moving rainbow
    for (int i=0;i<NUM_LEDS;i++) {
      leds[i] = CHSV((rainbowHue + i*2) & 255, 255, map(brightnessVal,0,255,0,255));
    }
    FastLED.show();
    rainbowHue++;
    delay(20);
  }
}
    }
