#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <time.h>

const char* WIFI_NAME = "ПАРОЛЬ:123";
const char* WIFI_PASSWORD = "9W1k4xn3";

const char* TIME_ZONE = "NOVT-7";

const int RED_PIN = 14;    
const int GREEN_PIN = 12; 
const int BLUE_PIN = 13;   

const bool COMMON_ANODE = false;

ESP8266WebServer server(80);

String selectedColor = "#ff8000";
int brightness = 50;  

int mode = 0;

int startMinutes = 19 * 60;
int stopMinutes = 23 * 60;

bool lampOn = false;


bool timeReady() {
  return time(nullptr) > 1700000000;
}

String formatTime(int minutes) {
  char result[6];
  snprintf(result, sizeof(result), "%02d:%02d",
           minutes / 60, minutes % 60);
  return String(result);
}


int parseTime(String value, int previous) {
  if (value.length() != 5 || value[2] != ':') return previous;

  for (int i = 0; i < 5; i++) {
    if (i == 2) continue;
    if (value[i] < '0' || value[i] > '9') return previous;
  }

  int hours = value.substring(0, 2).toInt();
  int minutes = value.substring(3, 5).toInt();

  if (hours > 23 || minutes > 59) return previous;
  return hours * 60 + minutes;
}

void writeChannel(int pin, int value) {
  if (COMMON_ANODE) value = 255 - value;
  analogWrite(pin, value);
}


void updateLamp() {
  lampOn = false;

  if (mode == 1) {
    lampOn = true;
  }

  if (mode == 2 && timeReady()) {
    time_t now = time(nullptr);
    struct tm local;
    localtime_r(&now, &local);

    int currentMinutes = local.tm_hour * 60 + local.tm_min;

    if (startMinutes < stopMinutes) {
      
      lampOn = currentMinutes >= startMinutes &&
               currentMinutes < stopMinutes;
    } else if (startMinutes > stopMinutes) {
      
      lampOn = currentMinutes >= startMinutes ||
               currentMinutes < stopMinutes;
    }
    
  }


  long color = strtol(selectedColor.c_str() + 1, nullptr, 16);

  int red = (color >> 16) & 255;
  int green = (color >> 8) & 255;
  int blue = color & 255;

  int level = lampOn ? brightness : 0;

  writeChannel(RED_PIN, red * level / 100);
  writeChannel(GREEN_PIN, green * level / 100);
  writeChannel(BLUE_PIN, blue * level / 100);
}


void showPage() {
  String currentTime = "Ожидание синхронизации";

  if (timeReady()) {
    time_t now = time(nullptr);
    struct tm local;
    localtime_r(&now, &local);

    char text[20];
    strftime(text, sizeof(text), "%H:%M:%S", &local);
    currentTime = String(text);
  }

  String page;
  page.reserve(2500);

  page = "<!DOCTYPE html><html lang='ru'><head>";
  page += "<meta charset='UTF-8'>";
  page += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
  page += "<title>Умная лампа</title>";
  page += "<style>body{font-family:Arial;max-width:440px;";
  page += "margin:30px auto;padding:16px;background:#f2f4f8}";
  page += "input,select,button{font-size:18px;margin:8px 0}";
  page += "button{padding:10px 24px}</style></head><body>";

  page += "<h1>Умная лампа</h1>";
  page += "<p>Время платы: " + currentTime + "</p>";
  page += String("<p>Выход лампы: ") +
          (lampOn ? "включён" : "выключен") + "</p>";

  page += "<form action='/save' method='POST'>";
  page += "<p>Режим:<br><select name='mode'>";

  const char* names[] = {
    "Выключено", "Включено вручную", "По расписанию"
  };

  for (int i = 0; i < 3; i++) {
    page += "<option value='" + String(i) + "'";
    if (mode == i) page += " selected";
    page += ">" + String(names[i]) + "</option>";
  }

  page += "</select></p>";
  page += "<p>Цвет:<br><input type='color' name='color' value='";
  page += selectedColor + "'></p>";

  page += "<p>Яркость, 0–100%:<br>";
  page += "<input type='number' name='brightness' min='0' max='100'";
  page += " required value='" + String(brightness) + "'></p>";

  page += "<p>Включить:<br><input type='time' name='start'";
  page += " required value='" + formatTime(startMinutes) + "'></p>";

  page += "<p>Выключить:<br><input type='time' name='stop'";
  page += " required value='" + formatTime(stopMinutes) + "'></p>";

  page += "<button type='submit'>Применить</button></form>";
  page += "</body></html>";

  server.send(200, "text/html; charset=utf-8", page);
}

// Принимаем настройки из формы.
void saveSettings() {
  mode = constrain(server.arg("mode").toInt(), 0, 2);
  brightness = constrain(server.arg("brightness").toInt(), 0, 100);

  String color = server.arg("color");
  bool validColor = color.length() == 7 && color[0] == '#';

  for (int i = 1; validColor && i < 7; i++) {
    char c = color[i];
    validColor = (c >= '0' && c <= '9') ||
                 (c >= 'a' && c <= 'f') ||
                 (c >= 'A' && c <= 'F');
  }

  if (validColor) selectedColor = color;

  startMinutes = parseTime(server.arg("start"), startMinutes);
  stopMinutes = parseTime(server.arg("stop"), stopMinutes);

  updateLamp();

  server.sendHeader("Location", "/");
  server.send(303, "text/plain", "");
}

void setup() {
  Serial.begin(115200);

  pinMode(RED_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(BLUE_PIN, OUTPUT);

  analogWriteRange(255);
  updateLamp();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_NAME, WIFI_PASSWORD);

  Serial.println();
  Serial.print("Connecting to Wi-Fi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("Open in browser: http://");
  Serial.println(WiFi.localIP());


  configTime(TIME_ZONE, "pool.ntp.org", "time.nist.gov");

  server.on("/", HTTP_GET, showPage);
  server.on("/save", HTTP_POST, saveSettings);
  server.begin();
}

void loop() {
  server.handleClient();
  updateLamp();
  delay(10);
}