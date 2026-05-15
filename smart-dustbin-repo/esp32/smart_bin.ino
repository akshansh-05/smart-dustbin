// ----------------------------------------------------------- 
//                 LIBRARIES
// -----------------------------------------------------------
#include <ESP32Servo.h>
#include "HX711.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include "time.h"


// -----------------------------------------------------------
//                SERVO SETUP
// -----------------------------------------------------------
Servo lidServo;
#define SERVO_PIN 13

// -----------------------------------------------------------
//            ULTRASONIC SENSOR PINS
// -----------------------------------------------------------
// Lid sensor (outside)
#define TRIG1 19
#define ECHO1 23
// Depth sensor (inside)
#define TRIG2 5
#define ECHO2 18

// -----------------------------------------------------------
//            LOAD CELL (HX711) PINS
// -----------------------------------------------------------
#define DT 21
#define SCK 22
HX711 scale;
float SCALE_FACTOR = 205083.0;

// -----------------------------------------------------------
//             BIN GEOMETRY SETTINGS
// -----------------------------------------------------------
float TOTAL_HEIGHT = 11.76;   // cm
float BASE_AREA = 185.0;     // cm²
float FULL_PERCENT = 80;
float MAX_WEIGHT = 3000;     // grams

// -----------------------------------------------------------
//             ULTRASONIC DISTANCE READ
// -----------------------------------------------------------
float readDistance(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 50000); // 50ms timeout
  if (duration == 0) return -1; // no echo

  float distance = (duration * 0.0343) / 2.0; // cm
  if (distance < 2 || distance > 400) return -1; // clamp unrealistic values
  return distance;
}

// -----------------------------------------------------------
//  MOBILE HOTSPOT WIFI DETAILS
// -----------------------------------------------------------
const char* ssid     = "S23";     
const char* password = "msab#1234";

// -----------------------------------------------------------
//  WHATSAPP MESSAGE SETTINGS
// -----------------------------------------------------------
const char* MSG_URL = "http://10.56.197.80:8000/whatsapp-message";
bool messageSent = false;  // prevents repeated alerts

// -----------------------------------------------------------
// Send WhatsApp message using the API (same as Code 2)
// -----------------------------------------------------------
void sendWhatsappMessage(String msg) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected");
    return;
  }

  // ---------- HARD SANITIZATION ----------
  for (int i = 0; i < msg.length(); i++) {
    char c = msg[i];

    // Replace NON-ASCII characters (like Unicode minus) with ASCII '-'
    if (c < 32 || c > 126) {
      msg[i] = '-';
    }

    // Avoid % encoding issues
    if (c == '%') {
      msg[i] = '_';
    }
  }
  // ----------------------------------------

  HTTPClient http;
  http.begin("http://10.56.197.80:8000/whatsapp-message");
  http.addHeader("Content-Type", "application/json");

  String json = "{\"message\":\"" + msg + "\"}";

  Serial.println("JSON Payload:");
  Serial.println(json);

  int httpResponseCode = http.POST(json);

  Serial.print("HTTP Response code: ");
  Serial.println(httpResponseCode);

  if (httpResponseCode > 0) {
    Serial.println("Response:");
    Serial.println(http.getString());
  }

  http.end();
}




void setupWiFi() {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);

    Serial.print("Connecting to Hotspot");
    int retry = 0;
    while (WiFi.status() != WL_CONNECTED && retry < 30) {
        delay(500);
        Serial.print(".");
        retry++;
    } 

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nConnected to Hotspot!");
        Serial.print("IP: ");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\n⚠ WiFi Failed — Check hotspot/password.");
    }
}

// -----------------------------------------------------------
//  GOOGLE SHEETS CLOUD EXPORT
// -----------------------------------------------------------
String SHEETS_URL = "https://script.google.com/macros/s/AKfycbxiaJgE3yOh2NniMKKLbq6NYn7KRp1Mo_jZuurfmzikkw34er4xMOUz_mkiBrPwJ4XI/exec";

// -----------------------------------------------------------
// TIME (NTP) SETTINGS FOR DAILY SCHEDULE
// -----------------------------------------------------------

// India Time (UTC + 5:30)
const long GMT_OFFSET_SEC = 19800;     // 5.5 hours = 19800 seconds
const int   DAYLIGHT_OFFSET_SEC = 0;

// Fixed daily schedule (change time here)
int DAILY_HOUR = 16;    // hr
int DAILY_MIN  = 55;    // min

bool dailyMessageSent = false; // Prevents duplicate messages within same minute
static unsigned long lastUploadTime = 0;

// -----------------------------------------------------------
//                SETUP
// -----------------------------------------------------------
void setup() {
  Serial.begin(115200);

  pinMode(TRIG1, OUTPUT);
  pinMode(ECHO1, INPUT);
  pinMode(TRIG2, OUTPUT);
  pinMode(ECHO2, INPUT);

  lidServo.attach(SERVO_PIN, 500, 2500); // safe pulse width
  lidServo.write(0); // START CLOSED
  delay(500);

  scale.begin(DT, SCK);
  Serial.println("Initializing scale...");
  delay(2000);

  Serial.println("Taring... Remove all weight.");
  delay(3000);
  scale.tare();
  Serial.println("Tare complete.");

  scale.set_scale(SCALE_FACTOR);
  Serial.println("Scale ready.");
  Serial.println("System Ready...");

  // Connect to Mobile Hotspot
  setupWiFi();

  // Start NTP time
  configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, "pool.ntp.org", "time.nist.gov");
  Serial.println("Time system initialized.");
  // Wait for time to be set
Serial.print("Syncing NTP time");
struct tm timeinfo;
int retry_ntp = 0;

while (!getLocalTime(&timeinfo) && retry_ntp < 20) {
    Serial.print(".");
    delay(500);
    retry_ntp++;
}

if (retry_ntp >= 20) {
    Serial.println("\n⚠ NTP Sync Failed! Time functions will not work.");
} else {
    Serial.println("\nNTP Time Synced Successfully!");
}

}

// -----------------------------------------------------------
//                      LOOP
// -----------------------------------------------------------
void loop() {

  // ------------------- WEIGHT -------------------
float weightKg = scale.get_units(10);
float weightGrams = weightKg * 1000.0;
if (weightGrams < 0) weightGrams = 0;  // <<< ADD THIS

Serial.print("Weight: ");
Serial.print(weightKg, 4);
Serial.print(" kg | ");
Serial.print(weightGrams, 1);
Serial.println(" g");

  // ------------------- FILL LEVEL -------------------
float empty_depth = readDistance(TRIG2, ECHO2);
if (empty_depth < 0) empty_depth = TOTAL_HEIGHT; // fail-safe

float filled_height = TOTAL_HEIGHT - empty_depth;
float filled_volume = filled_height * BASE_AREA;
float fill_percent = (filled_height / TOTAL_HEIGHT) * 100.0;

// <<< ADD CLAMPS HERE >>>
if (fill_percent < 0) fill_percent = 0;
if (fill_percent > 100) fill_percent = 100;

  Serial.println("\n----------- FILL LEVEL RESULTS -----------");
  Serial.printf("Empty Depth:    %.2f cm\n", empty_depth);
  Serial.printf("Filled Height:  %.2f cm\n", filled_height);
  Serial.printf("Filled Volume:  %.2f cm^3\n", filled_volume);
  Serial.printf("Fill Percent:   %.2f %%\n", fill_percent);
  Serial.println("----------------------------------------\n");



  // ------------------- DENSITY -------------------
  float mass_g = weightGrams;
  float mass_kg = weightKg;
  float volume_cm3 = filled_volume;
  float density_g_cm3 = 0;
  float density_kg_m3 = 0;

  if (volume_cm3 > 1) {
      density_g_cm3 = mass_g / volume_cm3;
      float volume_m3 = volume_cm3 / 1000000.0;
      density_kg_m3 = mass_kg / volume_m3;
  }

  Serial.println("----------- DENSITY RESULTS -----------");
  Serial.printf("Density: %.4f g/cm^3\n", density_g_cm3);
  Serial.printf("Density: %.2f kg/m^3\n", density_kg_m3);
  Serial.println("--------------------------------------");

  // ------------------- SERVO LID LOGIC (ROBUST) -------------------
  static float lastValidLidDistance = 100;   // last good reading
  static unsigned long lastEchoTime = 0;

  float lidDistance = readDistance(TRIG1, ECHO1);

  // Update last valid reading
  if (lidDistance >= 0) {
      lastValidLidDistance = lidDistance;
      lastEchoTime = millis();
  } else {
      // If no echo for > 2 seconds, assume lid should close
      if (millis() - lastEchoTime > 2000) {
          lidDistance = 100;  // force “far” → close lid
      } else {
          lidDistance = lastValidLidDistance; // use last known distance
      }
  }

  bool weightOK = weightGrams < MAX_WEIGHT;
  bool fillOK = fill_percent < FULL_PERCENT;

  // HYSTERESIS thresholds
  const float OPEN_THRESHOLD  = 15; // distance < 15 → open
  const float CLOSE_THRESHOLD = 20; // distance > 20 → close

  static bool lidOpen = false; // track lid state

  if (weightOK && fillOK) {
      if (!lidOpen && lidDistance < OPEN_THRESHOLD) {
          lidServo.write(45);  // OPEN
          lidOpen = true;
          Serial.println("Lid OPEN");
      } else if (lidOpen && lidDistance > CLOSE_THRESHOLD) {
          lidServo.write(0);   // CLOSE
          lidOpen = false;
          Serial.println("Lid CLOSED");
      } 
      // else keep current state
  } else {
      if (lidOpen) {
          lidServo.write(0);       // FORCE CLOSE if full/heavy
          lidOpen = false;
          Serial.println("LID LOCKED: BIN FULL OR TOO HEAVY → CLOSED");
      }
  }

  // ------------------- MOCK AI TIME PREDICTION -------------------
  float predictedHours = mockAIPrediction(filled_volume, weightGrams, fill_percent, density_kg_m3);
  Serial.printf("AI Predicted Time Remaining: %.2f hours\n", predictedHours);

  // ------------------- PRIORITY SCORE -------------------
  float priorityScore = fill_percent + (weightGrams / MAX_WEIGHT) * 100.0; // simple heuristic
  Serial.printf("Priority Score: %.2f (higher = more urgent)\n", priorityScore);
  // Combine all Serial Monitor outputs into a single CSV string
String serialLine = String(weightKg, 4) + "," +
                    String(weightGrams, 1) + "," +
                    String(empty_depth, 2) + "," +
                    String(filled_height, 2) + "," +
                    String(filled_volume, 2) + "," +
                    String(fill_percent, 2) + "," +
                    String(density_g_cm3, 4) + "," +
                    String(density_kg_m3, 2) + "," +
                    String(predictedHours, 2) + "," +
                    String(priorityScore, 2);

  // Send Data To Google Sheets (every cycle)
// Upload to Google Sheets every 3 minutes (180,000 ms)
if (millis() - lastUploadTime >= 60000) {
    uploadSerialToSheets(serialLine);
    lastUploadTime = millis();
}
  // -----------------------------------------------------------
// SEND WHATSAPP ALERT WHEN BIN REACHES 80%
// -----------------------------------------------------------
if (fill_percent >= FULL_PERCENT && !messageSent) {
    String msg = "⚠ Dustbin is 80% full. Please empty it.";
    sendWhatsappMessage(msg);
    messageSent = true;
}

// Reset flag when level drops below 70% (so next cycle notifies again)
if (fill_percent < (FULL_PERCENT - 10.0)) {
    if (messageSent) {
        Serial.println("Bin emptied enough — WhatsApp notifications re-enabled.");
    }
    messageSent = false;
}

  // -----------------------------------------------------------
// DAILY SCHEDULED WHATSAPP MESSAGE AT FIXED TIME
// -----------------------------------------------------------
// Debug current time
struct tm t;
if (getLocalTime(&t)) {
    Serial.printf("Current Time: %02d:%02d\n", t.tm_hour, t.tm_min);
}

int nowHour, nowMinute;
if (getCurrentTime(nowHour, nowMinute)) {

    // If time matches and today's message not sent
    if (nowHour == DAILY_HOUR && nowMinute == DAILY_MIN && !dailyMessageSent) {

        String msg = 
"Daily Report | "
"PriorityScore=" + String(priorityScore, 2) + " | "
"Weight=" + String(weightKg, 4) + "kg (" + String(weightGrams, 1) + "g) | "
"EmptyDepth=" + String(empty_depth, 2) + "cm | "
"FilledHeight=" + String(filled_height, 2) + "cm | "
"FilledVolume=" + String(filled_volume, 2) + "cm3 | "
"FillPercent=" + String(fill_percent, 2) + "% | "
"Density=" + String(density_g_cm3, 4) + "g/cm3 | "
"DensityKg=" + String(density_kg_m3, 2) + "kg/m3";


        sendWhatsappMessage(msg);
        dailyMessageSent = true;
    }

    // Reset daily flag when time moves past this minute
    // Reset at the start of a new day (00:00)
    if (nowHour == 0 && nowMinute == 0) {
      dailyMessageSent = false;
    }

}

  delay(500); // faster loop for better lid response
}

// ============================================================================
// SUPPORT FUNCTIONS
// ============================================================================

// Mock AI prediction for testing
float mockAIPrediction(float volume, float weight, float fill, float density) {
  float timeLeft = (MAX_WEIGHT - weight) / MAX_WEIGHT * 5.0; // 0–5 hours
  if (timeLeft < 0) timeLeft = 0;
  return timeLeft;
}
// -----------------------------------------------------------
// Get current time (hours + minutes) from NTP
// -----------------------------------------------------------
bool getCurrentTime(int &hour, int &minute) {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        Serial.println("Failed to obtain time!");
        return false;
    }
    hour = timeinfo.tm_hour;
    minute = timeinfo.tm_min;
    return true;
}

void uploadSerialToSheets(String line) {
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  http.begin(SHEETS_URL);     // your Google Script URL
  http.addHeader("Content-Type", "application/json");

  String payload = "{\"data\":\"" + line + "\"}";  // send entire CSV line as one JSON field

  int code = http.POST(payload);
  Serial.println("Sheets POST code: " + String(code));
  Serial.println(http.getString());
  http.end();
}

// void uploadToSheets_JSON(float volume, float weight, float fill, float density, float hrs, float priority) {
//   if (WiFi.status() != WL_CONNECTED) return;
//   HTTPClient http;
//   http.begin(SHEETS_URL);     // <--- replace with your web app URL
//   http.addHeader("Content-Type", "application/json");

//   String payload = "{";
//   payload += "\"volume\":" + String(volume, 2) + ",";
//   payload += "\"weight\":" + String(weight, 1) + ",";
//   payload += "\"fill\":" + String(fill, 2) + ",";
//   payload += "\"density\":" + String(density, 4) + ",";
//   payload += "\"priority\":" + String(priority, 2);
//   payload += "}";

//   int code = http.POST(payload);
//   Serial.println("Sheets POST code: " + String(code));
//   Serial.println(http.getString());
//   http.end();
// }