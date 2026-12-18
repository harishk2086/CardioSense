# CardioSense — Bill of Materials (BOM)

**Team ID:** `HAC10`

## Component Breakdown

| S.No | Component | Specification / Model | Qty | Purpose in System |
| :--- | :--- | :--- | :---: | :--- |
| 1 | **Microcontroller** | ESP32 Development Board (30/38-pin, Dual-Core, Dual Hardware I2C) | 1 | Dual-bus PPG acquisition (100 Hz), real-time DSP filtering, and parameter calculation (`PTT`, `AIx`, `RI`, `HR`) |
| 2 | **Optical PPG Sensors** | MAX30102 / MAX30105 Pulse & Optical Sensor Breakout Modules (`0x57`) | 2 | Synchronized IR pulse waveform capture at **Carotid** (`I2C0`) and **Radial** (`I2C1`) arterial sites |
| 3 | **Display Module** | 0.96" SSD1306 Monochrome OLED Display (128×64, I2C) | 1 | Real-time split-screen PPG waveform rendering, calibration progress bar, and parameter readout |
| 4 | **Power & Programming Cable** | Micro-USB / USB-C Data & Power Cable | 1 | Powers the ESP32 and transmits 115200 baud Serial Monitor / Plotter diagnostics |
| 5 | **Prototyping & Interconnects** | Breadboard / Perfboard, Female-to-Female & Male-to-Female Jumper Wires | 1 set | Dual hardware I2C bus wiring (`GPIO 21/22` and `GPIO 18/19`) and common 3.3V/GND rails |
| 6 | **Sensor Mounting & Enclosure** | Velcro/Elastic Wrist & Neck Straps, Protective Housing | 1 set | Secures sensors against ambient light interference and minimizes motion artifacts |

## Hardware & Deployment Notes

* **Zero Recurring Consumables:** Unlike ECG electrodes, blood glucose strips, or biochemical reagents, CardioSense uses non-invasive optical reflection sensors with no per-patient consumable replacements.
* **Scalability:** Built entirely from standard, commercially available off-the-shelf components, enabling straightforward replication and custom PCB integration for deployment across Primary Health Centres (PHCs) and Ayushman Arogya Mandirs.