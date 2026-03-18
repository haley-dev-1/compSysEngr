/*
 * CSCE491 - Analog-to-Digital Conversion Lab
 * ESP32 ADC Auto-Calibration + Battery Voltage Monitoring
 *
 * Hardware:
 *   - ADC input: pin 34 (through 33k/10k voltage divider on Vbatt)
 *   - Serial2: RX=12, TX=13 @ 9600 baud -> DB9 -> Keithley 2231A-30-3
 *
 * Calibration model: 16-piece piecewise linear (simple linear regression per segment)
 * Voltage divider scale back: multiply corrected voltage by 43/10
 *
 * ─── REQUIRED ARDUINO IDE SETTINGS (Tools menu) ──────────────────────────────
 *   Board:            ESP32S3 Dev Module
 *   Flash Size:       4MB
 *   USB Mode:         USB-OTG (TinyUSB)
 *   Upload Mode:      USB-OTG CDC (TinyUSB)
 *   USB CDC On Boot:  Enabled               <-- critical for Serial to work
 *   CPU Frequency:    240MHz
 *   Flash Mode:       QIO 80MHz
 *   Partition Scheme: Default 4MB
 * ─────────────────────────────────────────────────────────────────────────────
 */

// ─── Constants ───────────────────────────────────────────────────────────────
#define ADC_PIN         34
#define PSU_ENABLE_PIN  15
#define BAUD_PSU        9600
#define SERIAL2_RX      12
#define SERIAL2_TX      13

#define ADC_MAX         4095
#define ADC_VREF        3.3f
#define VDIV_MULT       (43.0f / 10.0f)   // undoes 10/(10+33) divider
#define VBATT_MAX       14.2f

#define NUM_PIECES      16
#define PIECE_SIZE      (ADC_MAX / NUM_PIECES)   // 256 counts per segment

// Sweep: 0 to 14.2 V in 50 mV steps
#define SWEEP_STEP_V    0.05f
#define SWEEP_STEPS     ((int)(VBATT_MAX / SWEEP_STEP_V) + 1)  // 285 steps

// ─── Calibration model storage ───────────────────────────────────────────────
float cal_slope[NUM_PIECES];
float cal_intercept[NUM_PIECES];

// ─── Per-segment regression accumulators ─────────────────────────────────────
struct Segment {
  double sum_x;
  double sum_y;
  double sum_xx;
  double sum_xy;
  int    n;
};

Segment segs[NUM_PIECES];

// ─── Helpers ─────────────────────────────────────────────────────────────────

void psuSend(const char* cmd) {
  Serial2.print(cmd);
  Serial2.print("\r\n");
  delay(80);
}

float adcToRawVoltage(int raw) {
  return (raw / (float)ADC_MAX) * ADC_VREF;
}

float applyCalibration(int raw) {
  int piece = raw / (PIECE_SIZE + 1);
  if (piece >= NUM_PIECES) piece = NUM_PIECES - 1;
  if (piece < 0)           piece = 0;
  float corrected = cal_slope[piece] * raw + cal_intercept[piece];
  if (corrected < 0.0f)     corrected = 0.0f;
  if (corrected > ADC_VREF) corrected = ADC_VREF;
  return corrected;
}

void fitModel() {
  for (int p = 0; p < NUM_PIECES; p++) {
    int n = segs[p].n;
    if (n < 2) {
      cal_slope[p]     = ADC_VREF / (float)ADC_MAX;
      cal_intercept[p] = 0.0f;
      continue;
    }
    double denom = (double)n * segs[p].sum_xx - segs[p].sum_x * segs[p].sum_x;
    if (denom == 0.0) {
      cal_slope[p]     = ADC_VREF / (float)ADC_MAX;
      cal_intercept[p] = 0.0f;
      continue;
    }
    cal_slope[p]     = (float)(((double)n * segs[p].sum_xy - segs[p].sum_x * segs[p].sum_y) / denom);
    cal_intercept[p] = (float)((segs[p].sum_y * segs[p].sum_xx - segs[p].sum_x * segs[p].sum_xy) / denom);
  }
}

// ─── Calibration Mode ────────────────────────────────────────────────────────
void runCalibration() {
  Serial.println("Entering auto-calibration mode, please wait");

  // Zero out segment accumulators
  for (int p = 0; p < NUM_PIECES; p++) {
    segs[p] = {0, 0, 0, 0, 0};
  }

  // Init Serial2 for PSU
  Serial2.begin(BAUD_PSU, SERIAL_8N1, SERIAL2_RX, SERIAL2_TX);
  delay(200);

  // ── Take control of PSU ──────────────────────────────────────────────────
  Serial.print("Taking control of power supply...");

  psuSend("*IDN?");     // Must be first -- PSU ignores all other commands until queried
  delay(200);
  while (Serial2.available()) Serial2.read();  // flush IDN response

  psuSend("SYST:REM");  // Lock front panel, enable remote control
  delay(100);

  psuSend("INST:NSEL 1");  // Select channel 1
  psuSend("CURR 1.0");     // 1 A current limit
  psuSend("VOLT 0");       // Start at 0 V
  psuSend("OUTP:ENAB 1");  // Enable channel 1 output
  psuSend("OUTP 1");       // Enable all outputs

  Serial.println("success");
  Serial.println("Autocalibrating");

  int lastPct = 0;

  // ── Sweep 0 to 14.2 V in 50 mV steps ────────────────────────────────────
  for (int step = 0; step < SWEEP_STEPS; step++) {
    float setV = step * SWEEP_STEP_V;
    if (setV > VBATT_MAX) setV = VBATT_MAX;

    float adcExpectedV = setV * (10.0f / (10.0f + 33.0f));  // voltage at pin after divider

    char cmd[32];
    snprintf(cmd, sizeof(cmd), "VOLT %.3f", setV);
    psuSend(cmd);

    delay(150);  // let voltage settle

    // Average 8 ADC readings to reduce noise
    long sum = 0;
    for (int s = 0; s < 8; s++) {
      sum += analogRead(ADC_PIN);
      delay(5);
    }
    int rawADC = (int)(sum / 8);

    double x = (double)rawADC;
    double y = (double)adcExpectedV;

    int piece = rawADC / (PIECE_SIZE + 1);
    if (piece >= NUM_PIECES) piece = NUM_PIECES - 1;
    if (piece < 0)           piece = 0;

    segs[piece].sum_x  += x;
    segs[piece].sum_y  += y;
    segs[piece].sum_xx += x * x;
    segs[piece].sum_xy += x * y;
    segs[piece].n++;

    // Progress reporting at 10% intervals
    int pct = (int)(((float)(step + 1) / SWEEP_STEPS) * 100.0f);
    int reportPct = (pct / 10) * 10;
    if (reportPct > lastPct && reportPct <= 100) {
      Serial.print(reportPct);
      Serial.println("% complete");
      lastPct = reportPct;
    }
  }

  // ── Release PSU ──────────────────────────────────────────────────────────
  psuSend("VOLT 0");
  psuSend("OUTP 0");
  psuSend("SYST:LOC");  // return front panel control

  // ── Fit regression model ─────────────────────────────────────────────────
  fitModel();

  Serial.println("Entering monitoring mode");
}

// ─── Setup ───────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  // ESP32-S3 USB-CDC requires waiting for the host to enumerate the port.
  // Times out after 3 seconds so the board doesn't hang without a monitor open.
  unsigned long t = millis();
  while (!Serial && (millis() - t) < 3000) { delay(10); }
  delay(100);

  pinMode(PSU_ENABLE_PIN, INPUT);
  analogReadResolution(12);  // ensure 12-bit ADC (0-4095)

  runCalibration();
}

// ─── Loop: Monitoring Mode ────────────────────────────────────────────────────
void loop() {
  // Average 8 samples for stable reading
  long sum = 0;
  for (int s = 0; s < 8; s++) {
    sum += analogRead(ADC_PIN);
    delay(5);
  }
  int rawADC = (int)(sum / 8);

  float rawVoltage       = adcToRawVoltage(rawADC);
  float correctedVoltage = applyCalibration(rawADC);
  float actualVbatt      = correctedVoltage * VDIV_MULT;

  Serial.print("Raw voltage: ");
  Serial.print(rawVoltage, 2);
  Serial.print(" V [ADC read as ");
  Serial.print(rawADC);
  Serial.print("], corrected voltage: ");
  Serial.print(correctedVoltage, 2);
  Serial.print(" V, actual voltage: ");
  Serial.print(actualVbatt, 2);
  Serial.println(" V");

  delay(1000);
}
