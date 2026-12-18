#include <Wire.h>
#include "MAX30105.h"
#include <U8g2lib.h>

// i2c
#define I2C0_SDA 21
#define I2C0_SCL 22
#define I2C1_SDA 18
#define I2C1_SCL 19

//  display 
U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, I2C0_SCL, I2C0_SDA);

// sensor
MAX30105 carotid;
MAX30105 radial;


#define SAMPLE_RATE_HZ   100
#define SAMPLE_PERIOD_MS  10

// finger detection

#define FINGER_THRESHOLD 50000L


#define DISP_BUF 100
int carotidBuffer[DISP_BUF];
int radialBuffer[DISP_BUF];
int dispIdx = 0;


#define BEAT_BUF_MAX  220
long carotidBeat[BEAT_BUF_MAX];
long radialBeat[BEAT_BUF_MAX];
int  beatLen       = 0;
int  beatCapturing = 0;

// HR
int rrSamples = 80;
#define RR_MIN_SAMPLES  28
#define RR_MAX_SAMPLES 200
int HR_bpm = 0;


long carotidFootThresh = 60000;
long radialFootThresh  = 60000;
long carotidPrevFilt   = 0;
long radialPrevFilt    = 0;
long carotidRecentMin  = 999999L, carotidRecentMax = 0;
long radialRecentMin   = 999999L, radialRecentMax  = 0;


bool          beatWindowOpen       = false;
unsigned long carotidFootTimestamp = 0;
unsigned long radialFootTimestamp  = 0;

//OUTPUTS 
float AIx    = 0.0f;
float RI     = 0.0f;
int   PTT_ms = 0;


bool          thresholdsCalibrated = false;
unsigned long calibrateStart       = 0;
long          maxCarotidCal        = 0;
long          maxRadialCal         = 0;
bool          calibWaitingForFinger = true;  // true = waiting for finger before cal


bool          fingerDetected = false;
unsigned long lastPulseTime  = 0;


long minCar = 999999L, maxCar = 0;
long minRad = 999999L, maxRad = 0;
unsigned long lastScaleReset = 0;

// moving average filters (5-tap)
#define FILTER_SIZE 5
long carotidFilt[FILTER_SIZE];
long radialFilt[FILTER_SIZE];
int  filtPos = 0;

// loop samples counter
int sampleCount           = 0;
int lastFootSampleCarotid = 0;


void flushDisplayBuffer() {
  for (int i = 0; i < DISP_BUF; i++) {
    carotidBuffer[i] = 63;
    radialBuffer[i]  = 63;
  }
}


void resetForRecalibration() {
  // measurement outputs 
  PTT_ms = 0; AIx = 0.0f; RI = 0.0f; HR_bpm = 0;

  // beat state 
  beatCapturing  = 0;
  beatWindowOpen = false;
  carotidFootTimestamp = 0;
  radialFootTimestamp  = 0;
  beatLen = 0;

  // filter history 
  for (int i = 0; i < FILTER_SIZE; i++) {
    carotidFilt[i] = 0;
    radialFilt[i]  = 0;
  }
  carotidPrevFilt = 0;
  radialPrevFilt  = 0;

  // adaptive threshold history
  carotidRecentMin = 999999L; carotidRecentMax = 0;
  radialRecentMin  = 999999L; radialRecentMax  = 0;

  // display scale history
  minCar = 999999L; maxCar = 0;
  minRad = 999999L; maxRad = 0;

  // RR reset 
  rrSamples = 80;

  //display flush
  flushDisplayBuffer();

  // re-calibration start 
  thresholdsCalibrated    = false;
  calibWaitingForFinger   = true;
  maxCarotidCal           = 0;
  maxRadialCal            = 0;

  Serial.println("sensor removed — will recalibrate on next placement.");
}


bool analyseBeat(long* beat, int len) {

  if (len < 10) return false;

  long baseline = beat[0];
  for (int i = 1; i < len; i++)
    if (beat[i] < baseline) baseline = beat[i];

  long p1Val = 0; int p1Idx = 0;
  for (int i = 0; i < len; i++) {
    long amp = beat[i] - baseline;
    if (amp > p1Val) { p1Val = amp; p1Idx = i; }
  }
  if (p1Val < 300) return false;

  int notchStart = p1Idx + max(2, (int)(len * 0.15f));
  int notchEnd   = p1Idx + (int)(len * 0.55f);
  notchStart = constrain(notchStart, p1Idx + 1, len - 2);
  notchEnd   = constrain(notchEnd,   notchStart + 1, len - 1);

  long notchVal = p1Val; int notchIdx = p1Idx;
  for (int i = notchStart; i < notchEnd; i++) {
    long amp = beat[i] - baseline;
    if (amp < notchVal) { notchVal = amp; notchIdx = i; }
  }

  int p2End = notchIdx + max(3, (int)(len * 0.35f));
  p2End = constrain(p2End, notchIdx + 1, len - 1);

  long p2Val = 0; int p2Idx = notchIdx;
  for (int i = notchIdx + 2; i < p2End; i++) {
    long amp = beat[i] - baseline;
    if (amp > p2Val) { p2Val = amp; p2Idx = i; }
  }
  if (p2Idx <= notchIdx || p2Val < 150) return false;

  float newAIx = constrain(((float)p2Val / (float)p1Val) * 100.0f, 0.0f, 100.0f);
  AIx = 0.75f * AIx + 0.25f * newAIx;
  RI  = AIx / 100.0f;

  Serial.print("Beat len:"); Serial.print(len);
  Serial.print("  P1:");    Serial.print(p1Val);
  Serial.print("  P2:");    Serial.print(p2Val);
  Serial.print("  AIx:");   Serial.print(AIx, 1);
  Serial.print("%  RI:");   Serial.println(RI, 3);

  return true;
}


void setup() {
  Serial.begin(115200);

  Wire.begin(I2C0_SDA, I2C0_SCL);   Wire.setClock(400000);
  Wire1.begin(I2C1_SDA, I2C1_SCL);  Wire1.setClock(400000);

  if (!carotid.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("Carotid sensor error!");
  } else {
    carotid.setup();
    carotid.setPulseAmplitudeIR(0x20);
    Serial.println("Carotid OK");
  }

  if (!radial.begin(Wire1, I2C_SPEED_FAST)) {
    Serial.println("Radial sensor error!");
  } else {
    radial.setup();
    radial.setPulseAmplitudeIR(0x20);
    Serial.println("Radial OK");
  }

  oled.begin();
  oled.setFont(u8g2_font_ncenB08_tr);
  oled.clearBuffer();
  oled.sendBuffer();

  flushDisplayBuffer();
  for (int i = 0; i < FILTER_SIZE;  i++) { carotidFilt[i] = 0; radialFilt[i] = 0; }
  for (int i = 0; i < BEAT_BUF_MAX; i++) { carotidBeat[i] = 0; radialBeat[i] = 0; }

  Serial.println("Place both sensor. Waiting for sensor at site to start calibration...");
}


void loop() {

  sampleCount++;

  long rawC = (long)carotid.getIR();
  long rawR = (long)radial.getIR();

  // useage dection

  bool fingerNow = (rawC > FINGER_THRESHOLD && rawR > FINGER_THRESHOLD);

  if (fingerNow) {
    if (!fingerDetected) {
      // Leading edge: finger just placed
      fingerDetected = true;
      Serial.println("Finger detected.");
    }
    lastPulseTime = millis();
  } else if (fingerDetected && millis() - lastPulseTime > 1500) {

    fingerDetected = false;
    resetForRecalibration();
  }

  // calibration
  if (!thresholdsCalibrated && calibWaitingForFinger) {
    oled.firstPage();
    do {
      oled.drawStr(0, 20, " Place both ");
      oled.drawStr(0, 36, " sensors to");
      oled.drawStr(0, 52, " start calibration");
    } while (oled.nextPage());

    if (fingerDetected) {
      calibWaitingForFinger = false;
      calibrateStart        = millis();
      maxCarotidCal         = 0;
      maxRadialCal          = 0;
      Serial.println("sensors placed. Calibrating 3s — keep still...");
    }
    delay(10);
    return;
  }

  if (!thresholdsCalibrated && !calibWaitingForFinger) {
    if (millis() - calibrateStart < 3000) {
      if (rawC > maxCarotidCal) maxCarotidCal = rawC;
      if (rawR > maxRadialCal)  maxRadialCal  = rawR;

      //calibration progress on screen
      int pct = (int)((millis() - calibrateStart) / 30);   // 0–100
      oled.firstPage();
      do {
        oled.drawStr(0, 10, "CALIBRATING...");
        oled.drawStr(0, 22, "Keep sensor still");
        char buf[28];
        sprintf(buf, "L:%ld R:%ld", maxCarotidCal, maxRadialCal);
        oled.drawStr(0, 38, buf);
        // Progress bar
        oled.drawFrame(0, 50, 128, 10);
        oled.drawBox(1, 51, pct > 2 ? pct : 2, 8);
      } while (oled.nextPage());

      delay(10);
      return;

    } else {
    
      carotidFootThresh = max(10000L, (long)(maxCarotidCal * 0.30f));
      radialFootThresh  = max(10000L, (long)(maxRadialCal  * 0.30f));
      thresholdsCalibrated = true;

      Serial.print("Calibration done. Thresh C="); Serial.print(carotidFootThresh);
      Serial.print("  R="); Serial.println(radialFootThresh);
    }
  }

  // measuremets

  // moving average filters 
  carotidFilt[filtPos] = rawC;
  radialFilt[filtPos]  = rawR;
  filtPos = (filtPos + 1) % FILTER_SIZE;

  long fC = 0, fR = 0;
  for (int i = 0; i < FILTER_SIZE; i++) { fC += carotidFilt[i]; fR += radialFilt[i]; }
  fC /= FILTER_SIZE;
  fR /= FILTER_SIZE;

  // adaptive threshold of foot
  static unsigned long lastThreshReset = 0;
  if (millis() - lastThreshReset > 8000 && fingerDetected) {
    carotidRecentMin = 999999L; carotidRecentMax = 0;
    radialRecentMin  = 999999L; radialRecentMax  = 0;
    lastThreshReset  = millis();
  }
  if (fingerDetected) {
    if (fC < carotidRecentMin) carotidRecentMin = fC;
    if (fC > carotidRecentMax) carotidRecentMax = fC;
    if (fR < radialRecentMin)  radialRecentMin  = fR;
    if (fR > radialRecentMax)  radialRecentMax  = fR;

    long ppC = carotidRecentMax - carotidRecentMin;
    long ppR = radialRecentMax  - radialRecentMin;
    if (ppC > 500) carotidFootThresh = carotidRecentMin + (long)(ppC * 0.30f);
    if (ppR > 500) radialFootThresh  = radialRecentMin  + (long)(ppR * 0.30f);
  }

  // display
  if (millis() - lastScaleReset > 10000) {
    if (fingerDetected) {
      minCar = 999999L; maxCar = 0;
      minRad = 999999L; maxRad = 0;
    }
    lastScaleReset = millis();
  }
  if (fingerDetected) {
    if (fC < minCar) minCar = fC;  if (fC > maxCar) maxCar = fC;
    if (fR < minRad) minRad = fR;  if (fR > maxRad) maxRad = fR;
  }


  int hC = 63, hR = 63;
  if (fingerDetected && maxCar > minCar) {
    hC = (int)map(fC, minCar, maxCar, 63, 32);
    hR = (int)map(fR, minRad, maxRad, 63, 32);
  } else if (fingerDetected) {
    hC = (int)map(fC, 50000, 200000, 63, 32);
    hR = (int)map(fR, 50000, 200000, 63, 32);
  }
  carotidBuffer[dispIdx] = constrain(hC, 32, 63);
  radialBuffer[dispIdx]  = constrain(hR, 32, 63);
  dispIdx = (dispIdx + 1) % DISP_BUF;



  if (fingerDetected) {

    // carotid foot finding
    bool carotidFootDetected = (carotidPrevFilt < carotidFootThresh &&
                                fC >= carotidFootThresh);

    if (carotidFootDetected) {
      unsigned long footTime  = micros();
      unsigned long refractUs = max(250000UL,
                    (unsigned long)(rrSamples * SAMPLE_PERIOD_MS * 600UL));

      bool refractory = (carotidFootTimestamp != 0) &&
                        ((footTime - carotidFootTimestamp) < refractUs);

      if (!refractory) {
        if (carotidFootTimestamp != 0) {
          int newRR = sampleCount - lastFootSampleCarotid;
          if (newRR >= RR_MIN_SAMPLES && newRR <= RR_MAX_SAMPLES) {
            rrSamples = (int)(0.75f * rrSamples + 0.25f * newRR);
            rrSamples = constrain(rrSamples, RR_MIN_SAMPLES, RR_MAX_SAMPLES);
            HR_bpm    = 60000 / (rrSamples * SAMPLE_PERIOD_MS);
          }
        }

        if (beatCapturing && beatLen >= 10)
          analyseBeat(carotidBeat, beatLen);

        beatLen       = 0;
        beatCapturing = 1;

        carotidFootTimestamp  = footTime;
        lastFootSampleCarotid = sampleCount;
        beatWindowOpen        = true;
        radialFootTimestamp   = 0;

        Serial.print("Carotid foot  HR:"); Serial.print(HR_bpm);
        Serial.print("  RR:"); Serial.print(rrSamples); Serial.println("smp");
      }
    }
    carotidPrevFilt = fC;

    // accumulated beat buffer
    if (beatCapturing) {
      if (beatLen < BEAT_BUF_MAX) {
        carotidBeat[beatLen] = fC;
        radialBeat[beatLen]  = fR;
        beatLen++;
      } else {
        beatCapturing  = 0;
        beatWindowOpen = false;
        Serial.println("Beat buffer overflow — abandoned");
      }
    }

    // radial foot detection
    bool radialFootDetected = (radialPrevFilt < radialFootThresh &&
                               fR >= radialFootThresh);

    if (radialFootDetected && beatWindowOpen) {
      unsigned long footTime = micros();
      unsigned long elapsed  = footTime - carotidFootTimestamp;
      unsigned long maxWinUs = min(200000UL,
                    (unsigned long)(rrSamples * SAMPLE_PERIOD_MS * 400UL));

      if (elapsed >= 10000UL && elapsed <= maxWinUs) {
        radialFootTimestamp = footTime;
        beatWindowOpen      = false;

        int newPTT = (int)(elapsed / 1000UL);
        PTT_ms = (PTT_ms == 0) ? newPTT
                                : (int)(0.80f * PTT_ms + 0.20f * newPTT);

        Serial.print("PTT:"); Serial.print(newPTT);
        Serial.print("ms  (smoothed:"); Serial.print(PTT_ms); Serial.println("ms)");

      } else if (elapsed > maxWinUs) {
        beatWindowOpen = false;
        Serial.println("Radial foot outside window — PTT discarded");
      }
    }
    radialPrevFilt = fR;

  } else {
    // data detection
    carotidPrevFilt = 0;
    radialPrevFilt  = 0;
  }

  // serial plotter
  Serial.print(fC);
  Serial.print("\t");
  Serial.println(fR);

  // display
  static unsigned long lastDisplay = 0;
  if (millis() - lastDisplay > 50) {
    lastDisplay = millis();

    oled.firstPage();
    do {

      // alingment
      char line1[24], line2[24];
      if (fingerDetected) {
        sprintf(line1, "AIx:%.1f  PTT:%dms", AIx, PTT_ms);
        sprintf(line2, "HR:%d  RI:%.2f", HR_bpm, RI);
      } else {
        sprintf(line1, "Place over artery");
        sprintf(line2, "Carotid & Radial");
      }
      oled.drawStr(2, 10, line1);
      oled.drawStr(2, 22, line2);

      // PPG graph
      // Carotid: left half  (x  0–63)
      // Radial:  right half (x 64–127)

      if (fingerDetected) {
        
        for (int i = 0; i < DISP_BUF - 1; i++) {
          int x1 = (int)map(i,   0, DISP_BUF - 1, 0,  61);
          int x2 = (int)map(i+1, 0, DISP_BUF - 1, 0,  61);
          int y1 = carotidBuffer[i];
          int y2 = carotidBuffer[i + 1];
          if (y1 >= 32 && y1 <= 63 && y2 >= 32 && y2 <= 63)
            oled.drawLine(x1, y1, x2, y2);
        }
        
        for (int i = 0; i < DISP_BUF - 1; i++) {
          int x1 = (int)map(i,   0, DISP_BUF - 1, 66, 127);
          int x2 = (int)map(i+1, 0, DISP_BUF - 1, 66, 127);
          int y1 = radialBuffer[i];
          int y2 = radialBuffer[i + 1];
          if (y1 >= 32 && y1 <= 63 && y2 >= 32 && y2 <= 63)
            oled.drawLine(x1, y1, x2, y2);
        }
      }

    } while (oled.nextPage());
  }

  delay(10);
}
