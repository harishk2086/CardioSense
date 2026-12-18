# ðŸ«€ CardioSense

ðŸ† **MedCypher Grand Finale 2026** &nbsp;|&nbsp; ðŸ†” Team ID: `HAC10` &nbsp;|&nbsp; ðŸ‘¨â€âš•ï¸ Led by Sivachidambaram Chellappan

---

## ðŸ‘¥ Team

| Name | Role | College and course | GitHub |
|---|---|---|---|
| Sivachidambaram Chellappan | Team Lead | PSPMCHRI, MBBS, 2nd year | @drscmaster |
| Pradheep Sivakumar | Clinical Research & Cardiovascular Analysis | PSPMCHRI, MBBS, 2nd year | _@username_ |
| Harish K | Hardware & Embedded Systems | St. Joseph's College of Engineering, ECE, 3rd year | @harishk2086 |
| Amirtha Varshini Sivakumar | Software Developer | St. Joseph's Institute of Technology, CSE, 3rd year | @amirvarsh77 |

---

## ðŸš¨ Problem

> Cardiovascular diseases cause 28.1% of all deaths in India and progress silently for yearsâ€”primarily driven by coronary atherosclerosisâ€”without early warning symptoms. Existing diagnostic tests such as CT angiography, carotid Doppler, and treadmill stress tests cost â‚¹2,000â€“â‚¹5,000+ and require specialized equipment and trained clinicians, leaving rural and resource-limited populations without accessible screening. CardioSense provides a simple, ultra-low-cost, non-invasive screening tool that enables frontline health workers to flag at-risk individuals early.

---

## ðŸ’¡ Our solution

CardioSense is a portable, low-cost (~â‚¹2,150â€“â‚¹2,650 BOM, zero recurring consumables) cardiovascular risk screening device powered by an **ESP32** and two synchronized **MAX3010x** photoplethysmography (PPG) sensors placed over the **carotid** and **radial** arteries.

- âš™ï¸ **How it works:** At 100 Hz, the ESP32 captures dual-site infrared (IR) pulse waveforms, runs a 3-second contact calibration, applies a 5-point moving average filter with adaptive pulse-foot thresholding, and computes three vascular stiffness and wave-reflection markers in real time:
  - â±ï¸ **Pulse Transit Time (`PTT`):** Microsecond arrival delay between the carotid and radial pulse feet ($t_{\text{radial}} - t_{\text{carotid}}$), acting as a surrogate marker for Pulse Wave Velocity (PWV).
  - ðŸ“ˆ **Augmentation Index (`AIx`):** Percentage contribution of the reflected wave peak ($P_2$) relative to the primary systolic peak ($P_1$).
  - ðŸŒŠ **Reflection Index (`RI`):** Normalized strength of the reflected wave relative to the systolic peak ($P_2 / P_1$).
  - ðŸ“ *(Note: Stiffness Index (`SI`) was intentionally scaled down from the initial 4-parameter design to eliminate manual height measurement at point-of-care while preserving screening accuracy across `PTT`, `AIx`, and `RI`.)*
- ðŸ¥ **Where it fits in the medical workflow:** Designed as a first-level point-of-care screening tool for Primary Health Centres (PHCs), Ayushman Arogya Mandirs, NGOs, and rural health camps operated by frontline workers (ASHAs, ANMs, Community Health Officers). Individuals flagged with elevated risk indicators are referred to higher-tier clinical facilities for confirmatory diagnostic testing.

### ðŸ§  System Architecture

```text
   CAROTID PPG SENSOR                         RADIAL PPG SENSOR
   (MAX3010x | I2C0: GPIO 21, 22)             (MAX3010x | I2C1: GPIO 18, 19)
             |                                          |
             +--------------------+---------------------+
                                  |
                                  v
                    ESP32 MICROCONTROLLER
              (400 kHz Dual-I2C | 100 Hz Sampling)
                                  |
                                  v
               Signal Conditioning & Calibration
         (IR > 50,000 Check | 3s Auto-Cal | 5-Tap Filter)
                                  |
                                  v
               Adaptive Pulse-Foot Detection
           (8s Dynamic Threshold | Refractory Gating)
                                  |
             +--------------------+--------------------+
             |                    |                    |
             v                    v                    v
        PTT (ms)             AIx (%)              RI & HR
   t_rad - t_carotid     (P2 / P1) * 100       P2/P1 & 60000/RR
             |                    |                    |
             +--------------------+--------------------+
                                  |
                                  v
             Risk Stratification Decision Logic
             (LOWER / INTERMEDIATE / HIGHER RISK)
                                  |
             +--------------------+--------------------+
             |                                         |
             v                                         v
   SSD1306 OLED (128x64)                    Serial Telemetry & Referral
(Split PPG Waves & Live Metrics)            (115200 Baud | PHC Screening)
```

---

## ðŸ› ï¸ Tech stack

- ðŸ’» **Languages & Firmware Framework:** C / C++ (Arduino Core for ESP32)
- ðŸ”Œ **Microcontroller:** ESP32 (dual hardware I2C buses at 400 kHz: `Wire` on GPIO 21/22 and `Wire1` on GPIO 18/19)
- ðŸ“¡ **Sensors & Display Hardware:**
  - 2Ã— MAX30102 / MAX30105 optical PPG sensors (Carotid site on `I2C0`, Radial site on `I2C1`; IR LED amplitude `0x20`)
  - 0.96" SSD1306 128Ã—64 monochrome I2C OLED display (`I2C0`)
- ðŸ§® **Embedded Signal Processing & Libraries:**
  - `Wire.h` (dual-bus hardware I2C communication)
  - `MAX30105.h` (SparkFun MAX3010x optical pulse acquisition)
  - `U8g2lib.h` (U8g2 split-screen real-time PPG waveform rendering and parameter UI)
  - Deterministic on-device DSP pipeline (100 Hz sampling, 5-sample moving average filter, 8-second adaptive foot thresholding, refractory gating, and exponential smoothing)
- ðŸ“´ **Models & External APIs:** None requiredâ€”all signal filtering and parameter extraction execute locally on the ESP32 with zero internet dependency.

---

## ðŸš€ How to run it

```bash
# Step by step, from a fresh clone to a working demo.

# 1. Clone the repository
git clone https://github.com/harishk2086/CardioSense.git
cd CardioSense

# 2. Wire the hardware to the ESP32 (3.3V & GND common to all modules)
#    - Carotid MAX3010x (I2C0 / Wire):  SDA -> GPIO 21, SCL -> GPIO 22
#    - SSD1306 OLED     (I2C0 / Wire):  SDA -> GPIO 21, SCL -> GPIO 22
#    - Radial MAX3010x  (I2C1 / Wire1): SDA -> GPIO 18, SCL -> GPIO 19

# 3. Install Arduino ESP32 board support and required libraries (via Arduino IDE or arduino-cli)
arduino-cli core install esp32:esp32
arduino-cli lib install "SparkFun MAX3010x Pulse and Proximity Sensor Library"
arduino-cli lib install "U8g2"

# 4. Compile and flash the firmware (replace /dev/ttyUSB0 with your COM port, e.g., COM3)
arduino-cli compile --fqbn esp32:esp32:esp32 hardware/firmware/
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32 hardware/firmware/

# 5. Run the live demo
#    - Open Serial Monitor / Plotter at 115200 baud (optional for live fC/fR waveforms)
#    - Place the Carotid sensor near the carotid artery and Radial sensor on the radial artery
#    - Hold still for the 3-second OLED calibration bar to complete and view live PTT, AIx, RI & HR
```

---

## ðŸ“Š Current status

| Feature | Status |
|---|---|
| Dual-bus synchronized carotid & radial PPG acquisition (100 Hz) | ðŸŸ¢ Working |
| 3-second contact auto-calibration & auto-reset on sensor removal | ðŸŸ¢ Working |
| 5-point moving average filtering & adaptive pulse-foot detection | ðŸŸ¢ Working |
| Real-time computation & smoothing of PTT, AIx, RI, and HR | ðŸŸ¢ Working |
| Split-screen live PPG waveforms & metric readout on 128Ã—64 OLED | ðŸŸ¢ Working |
| Automated on-device risk tier classification (Lower / Intermediate / Higher) | ðŸŸ¡ In progress |
| Ergonomic sensor clips/housing to reduce ambient light & motion artifacts | ðŸŸ¡ In progress |
| Clinical pilot study & population reference cut-off calibration | â³ Pending |
| Regional-language OLED prompts for frontline health workers | â³ Pending |

---

## ðŸ“š Datasets, APIs and credits

- ðŸ”’ **No real patient data is used or stored.** All pulse waveform processing and parameter calculations run live in volatile memory on the ESP32.
- ðŸ“¦ **Open-Source Libraries & Cores:**
  - [SparkFun MAX3010x Pulse and Proximity Sensor Library](https://github.com/sparkfun/SparkFun_MAX3010x_Sensor_Library) â€” optical sensor initialization and IR sample acquisition (`MAX30105.h`).
  - [U8g2 Monochrome Graphics Library](https://github.com/olikraus/u8g2) â€” SSD1306 128Ã—64 OLED text and real-time waveform rendering (`U8g2lib.h`).
  - [Arduino Core for ESP32](https://github.com/espressif/arduino-esp32) â€” dual hardware `Wire` / `Wire1` I2C drivers and microsecond timing (`micros()`).
- ðŸ©º **Clinical & Physiological References:** Full citations and study summaries are documented in [`docs/research/references.md`](docs/research/references.md) (covering Betge et al. 2017, Brillante et al. 2008, Vlachopoulos et al. 2010, Clarenbach et al. 2012, Busati et al. 2025, Ouyang et al. 2021, and Jyotsna et al. 2008).

---

<sub>ðŸ”’ Private repository. Visible only to this team and the PANACEA admins.</sub>

