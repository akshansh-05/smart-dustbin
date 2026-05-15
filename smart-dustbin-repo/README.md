# 🗑️ AI-Based Smart Dustbin

> Real-time IoT waste monitoring with ESP32, sensor fusion, WhatsApp alerts, and Google Sheets cloud logging.

---

## 📌 Features

| Feature | Description |
|---|---|
| **Sensor Fusion** | Ultrasonic (fill depth) + HX711 load cell (weight) → density & priority score |
| **Auto Lid** | Servo opens on hand detection; closes when bin is full or hand withdraws |
| **WhatsApp Alerts** | Twilio alert fires when bin crosses 80% capacity |
| **Daily Reports** | NTP-scheduled WhatsApp summary every 24 h |
| **Cloud Logging** | ESP32 → Google Apps Script → Google Sheets (1 row / minute) |
| **Fill Prediction** | Linear regression in Apps Script estimates time-to-full |
| **Hotspot Mode** | ESP32 + laptop share a mobile hotspot; no router required |

---

## 🏗️ System Architecture

```
                   ┌────────────────────────┐
                   │   Ultrasonic 1          │
                   │   (Hand Detection)      │
                   └──────────┬──────────────┘
                              │
                              ▼
                ┌─────────────────────────┐
                │         ESP32           │
                │  HX711 Load Cell        │
                │  Ultrasonic 2 (Depth)   │
                │  Servo Lid Control      │
                │  WiFi (Mobile Hotspot)  │
                └──────────┬──────────────┘
           ┌───────────────┴──────────────────────────┐
           │                                           │
           ▼                                           ▼
┌────────────────────┐                   ┌─────────────────────────┐
│  FastAPI Server    │   HTTP POST       │  Google Apps Script     │
│  (Laptop)          ├───────────────────▶  (Cloud)               │
│  Twilio WhatsApp   │                   │  Logs to Google Sheets  │
└─────────┬──────────┘                   └──────────┬──────────────┘
          │                                         │
          ▼                                         ▼
┌──────────────────────┐            ┌───────────────────────────────┐
│ WhatsApp Message     │            │ Google Sheets Dashboard       │
│ (Twilio API)         │            │ + Linear Regression Predictor │
└──────────────────────┘            └───────────────────────────────┘
```

---

## 📂 Repository Structure

```
smart-dustbin/
│
├── esp32/
│   └── smart_bin.ino          # Arduino firmware for ESP32
│
├── server/
│   ├── main.py                # FastAPI server (WhatsApp alerts endpoint)
│   └── requirements.txt       # Python dependencies
│
├── apps_script/
│   └── Code.gs                # Google Apps Script (logging + prediction)
│
├── docs/
│   └── project_report.docx    # Full project report
│
├── .gitignore
└── README.md
```

---

## 🛠️ Hardware Requirements

| Component | Purpose |
|---|---|
| ESP32 Dev Board | Main microcontroller |
| HC-SR04 Ultrasonic × 2 | Hand detection + fill depth |
| HX711 + Load Cell | Weight measurement |
| SG90 Servo Motor | Automatic lid control |
| Jumper Wires | Connections |
| 5 V Power Supply | Servo + sensor power |

---

## 🧰 Software & Libraries

### ESP32 (Arduino IDE)
- `WiFi.h` — WiFi connectivity
- `HTTPClient.h` — HTTP POST to FastAPI server
- `ESP32Servo.h` — Servo control
- `HX711.h` — Load cell reading
- `time.h` — NTP time sync

### Python Server
```
fastapi
uvicorn
twilio
pydantic
```

---

## 🌐 Network Setup

```
Mobile Hotspot (e.g. Galaxy S23)
     ├── ESP32 connects via WiFi
     └── Laptop connects via WiFi
```

Find your laptop's local IP (`ipconfig` / `ifconfig`) and update `MSG_URL` in `smart_bin.ino`.

---

## ⚙️ Setup Guide

### 1 — ESP32 Firmware

Open `esp32/smart_bin.ino` in Arduino IDE and update:

```cpp
const char* ssid     = "YOUR_HOTSPOT_SSID";
const char* password = "YOUR_HOTSPOT_PASSWORD";

const char* MSG_URL  = "http://<laptop-ip>:8000/whatsapp-message";
String SHEETS_URL    = "https://script.google.com/macros/s/XXXXX/exec";
```

Flash to the ESP32 and open the Serial Monitor to verify sensor readings.

### 2 — Python FastAPI Server

```bash
# Create and activate virtual environment
python -m venv venv
source venv/bin/activate        # Windows: venv\Scripts\activate

# Install dependencies
pip install -r server/requirements.txt

# Set Twilio credentials as environment variables (never hardcode!)
export TWILIO_ACCOUNT_SID="ACxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
export TWILIO_AUTH_TOKEN="your_auth_token"

# Start the server
uvicorn server.main:app --host 0.0.0.0 --port 8000 --reload
```

### 3 — Google Apps Script

1. Open the target Google Sheet → **Extensions → Apps Script**
2. Paste the contents of `apps_script/Code.gs`
3. **Deploy → New Deployment → Web App**
   - Execute as: **Me**
   - Who has access: **Anyone**
4. Copy the deployment URL into `smart_bin.ino` → `SHEETS_URL`

---

## 🚀 Running the Full System

1. Enable mobile hotspot
2. Connect laptop to hotspot; note laptop IP
3. Start FastAPI server (`uvicorn ...`)
4. Power the ESP32 (it auto-connects and starts sending data)
5. Open Serial Monitor — you'll see weight, fill %, density, volume, and HTTP response codes
6. Check WhatsApp for alerts and Google Sheets for logged data

---

## 📊 Data Flow

```
Sensors → ESP32 → FastAPI → Twilio → WhatsApp
                ↘
                 → Google Apps Script → Sheets → Fill Prediction
```

---

## 🔐 Security Notes

> ⚠️ **Never commit credentials to Git.**
> Use environment variables or a `.env` file (excluded by `.gitignore`) for:
> - Twilio Account SID & Auth Token
> - WiFi SSID & password

---

## 📄 License

MIT — see [LICENSE](LICENSE) for details.
