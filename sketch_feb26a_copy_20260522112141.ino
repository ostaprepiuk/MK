#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

#define LED_PIN_R 0   
#define LED_PIN_Y 14  
#define LED_PIN_G 12  
#define BUTTON    13

const char *ssid = "ESP_Control_Panel";
const char *password = "12345678";

ESP8266WebServer server(80);

volatile bool isHolding = false;
bool webToggle = false;

uint32_t lastStepTime = 0;
int8_t stepIndex = 0;
const uint16_t stepDelay = 350;

const int8_t ledsNormal[] = { LED_PIN_G, LED_PIN_Y, LED_PIN_R, LED_PIN_Y, LED_PIN_G }; 
const int8_t ledsAlt[]    = { LED_PIN_R, LED_PIN_Y, LED_PIN_G }; 

void IRAM_ATTR buttonISR() {
  isHolding = (digitalRead(BUTTON) == LOW);
}

bool getCurrentState() {
  return isHolding ^ webToggle;
}

void handleRoot() {
  String ipStr = WiFi.softAPIP().toString();
  String html = "<html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<style>";
  html += "body{text-align:center; background:#1a1a1a; color:#eee; font-family:sans-serif;}";
  html += ".led-box{display:flex; justify-content:center; gap:15px; margin:40px 0;}";
  html += ".led{width:60px; height:60px; border-radius:50%; background:#333; border:3px solid #000; transition:0.1s;}";
  html += ".red.active{background:#ff4d4d; box-shadow:0 0 25px #ff4d4d;}";
  html += ".yellow.active{background:#ffcc00; box-shadow:0 0 25px #ffcc00;}";
  html += ".green.active{background:#4dff4d; box-shadow:0 0 25px #4dff4d;}";
  html += ".btn{padding:15px 30px; font-size:16px; font-weight:bold; border-radius:10px; border:none; color:#000; cursor:pointer; margin:10px;}";
  html += ".btn-mode{background:#44ff44;} .btn-uart{background:#44ccff;}";
  html += ".ip-info{color:#888; font-size:14px; margin-top:20px;}";
  html += ".btn:active{transform:scale(0.95);}";
  html += "</style></head><body>";
  
  html += "<h1>ESP8266 UART SYNC</h1>";
  html += "<p> My IP: <b style='color:#44ff44;'>" + ipStr + "</b></p>";
  
  
  html += "<div class='led-box'>";
  html += "<div id='l0' class='led red'></div>";    
  html += "<div id='l1' class='led yellow'></div>"; 
  html += "<div id='l2' class='led green'></div>";  
  html += "</div>";

  html += "<button class='btn btn-mode' onclick=\"fetch('/toggle')\">LOCAL TOGGLE</button>";
  html += "<button class='btn btn-uart' onclick=\"fetch('/send_uart')\">SEND UART TO PARTNER</button>";
  
  html += "<script>";
  html += "const leds = [document.getElementById('l0'), document.getElementById('l1'), document.getElementById('l2')];";
  html += "function updateSync() {";
  html += "  fetch('/status').then(r => r.text()).then(data => {";
  html += "    let [mode, step] = data.split(',').map(Number);";
  html += "    leds.forEach(l => l.classList.remove('active'));";
  html += "    const seq = (mode == 1) ? [0, 1, 2] : [2, 1, 0, 1, 2];";
  html += "    if(leds[seq[step]]) leds[seq[step]].classList.add('active');";
  html += "  });";
  html += "}";
  html += "setInterval(updateSync, 100);";
  html += "</script>";
  
  html += "<div class='ip-info'>Connect to: " + String(ssid) + "</div>";
  html += "</body></html>";
  
  server.send(200, "text/html", html);
}

void handleToggle() {
  webToggle = !webToggle;
  server.send(200, "text/plain", "OK");
}

void handleSendUART() {
  // Відправка команди партнеру
  Serial.println("TOGGLE"); 
  server.send(200, "text/plain", "Sent to UART");
}

void handleStatus() {
  String status = String(getCurrentState() ? 1 : 0) + "," + String(stepIndex);
  server.send(200, "text/plain", status);
}

void setup() {
  // Налаштування UART: 9600, Even Parity, 8 Data, 1 Stop
  Serial.begin(9600, SERIAL_8E1);
  delay(2000); 

  pinMode(LED_PIN_R, OUTPUT);
  pinMode(LED_PIN_Y, OUTPUT);
  pinMode(LED_PIN_G, OUTPUT);
  
  pinMode(BUTTON, INPUT_PULLUP); 
  attachInterrupt(digitalPinToInterrupt(BUTTON), buttonISR, CHANGE);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);

  server.on("/", handleRoot);
  server.on("/toggle", handleToggle);
  server.on("/send_uart", handleSendUART);
  server.on("/status", handleStatus);
  server.begin();
  
  // Виведення IP лише ОДИН РАЗ при старті
  Serial.println("\n--- System ready ---");
  Serial.print("IP address: http://");
  Serial.println(WiFi.softAPIP());
  Serial.println("----------------------");
}

void loop() {
  server.handleClient();

  // Читання команд по UART
  if (Serial.available() > 0) {
    String incoming = Serial.readStringUntil('\n');
    incoming.trim();
    if (incoming == "TOGGLE") {
      webToggle = !webToggle;
    }
  }

  // Анімація світлодіодів
  if (millis() - lastStepTime >= stepDelay) {
    lastStepTime = millis();
    digitalWrite(LED_PIN_R, LOW);
    digitalWrite(LED_PIN_Y, LOW);
    digitalWrite(LED_PIN_G, LOW);

    bool currentState = getCurrentState();
    if (currentState) {
      stepIndex = (stepIndex + 1) % 3;
      digitalWrite(ledsAlt[stepIndex], HIGH);
    } else {
      stepIndex = (stepIndex + 1) % 5;
      digitalWrite(ledsNormal[stepIndex], HIGH);
    }
  }

  static bool lastMode = false;
  if (getCurrentState() != lastMode) {
    stepIndex = -1;
    lastMode = getCurrentState();
  }
}
