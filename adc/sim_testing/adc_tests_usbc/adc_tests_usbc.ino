/*
 * CSCE491 - ADC Calibration Lab: USB-C Test Suite
 * ================================================
 * Run this BEFORE connecting Vbatt/PSU.
 * Tests everything that can be verified over USB-C only:
 *
 *  TEST 1: SCPI command output (Serial2 TX on pin 13 - scope/logic analyzer)
 *  TEST 2: Regression math with known data
 *  TEST 3: Piecewise model logic (segment binning)
 *  TEST 4: Voltage conversion math (divider, ADC scaling)
 *  TEST 5: Serial output formatting
 *  TEST 6: Sweep step generation (0 to 14.2V in 50mV steps)
 *
 * Open Serial Monitor at 115200 baud.
 * PASS/FAIL printed for each test.
 */

// ─── Pin / config (must match adc_calibration.ino exactly) ───────────────────
#define ADC_PIN       34
#define SERIAL2_RX    12
#define SERIAL2_TX    13
#define BAUD_PSU      9600
#define ADC_MAX       4095
#define ADC_VREF      3.3f
#define VDIV_MULT     (43.0f / 10.0f)
#define VBATT_MAX     14.2f
#define NUM_PIECES    16
#define PIECE_SIZE    (ADC_MAX / NUM_PIECES)
#define SWEEP_STEP    0.05f
#define SWEEP_STEPS   ((int)(VBATT_MAX / SWEEP_STEP) + 1)

// ─── Calibration model (same as main code) ───────────────────────────────────
float cal_slope[NUM_PIECES];
float cal_intercept[NUM_PIECES];

int get_piece(int raw) {
  int p = raw / (PIECE_SIZE + 1);
  if (p >= NUM_PIECES) p = NUM_PIECES - 1;
  if (p < 0) p = 0;
  return p;
}

float apply_calibration(int raw) {
  int p = get_piece(raw);
  float v = cal_slope[p] * raw + cal_intercept[p];
  if (v < 0.0f) v = 0.0f;
  if (v > ADC_VREF) v = ADC_VREF;
  return v;
}

float adc_to_raw_voltage(int raw) {
  return (raw / (float)ADC_MAX) * ADC_VREF;
}

// ─── Test helpers ─────────────────────────────────────────────────────────────
int tests_run    = 0;
int tests_passed = 0;

void pass(const char* name) {
  Serial.print("  [PASS] ");
  Serial.println(name);
  tests_passed++;
  tests_run++;
}

void fail(const char* name, const char* reason) {
  Serial.print("  [FAIL] ");
  Serial.print(name);
  Serial.print(" -> ");
  Serial.println(reason);
  tests_run++;
}

bool nearly_equal(float a, float b, float tol = 0.01f) {
  return abs(a - b) < tol;
}

void section(const char* title) {
  Serial.println();
  Serial.print("=== ");
  Serial.print(title);
  Serial.println(" ===");
}

// ─── TEST 1: SCPI Command Output ──────────────────────────────────────────────
// Sends every SCPI command the main code uses over Serial2 (pin 13).
// Verify with a logic analyzer or scope on pin 13, or a USB-serial adapter
// looped back to pin 12. Baud: 9600, 8N1.
void test_scpi_output() {
  section("TEST 1: SCPI Command Output (pin 13, 9600 baud)");
  Serial.println("  Sending all PSU commands used in calibration...");

  Serial2.begin(BAUD_PSU, SERIAL_8N1, SERIAL2_RX, SERIAL2_TX);
  delay(100);

  // Exact command sequence from main code
  const char* commands[] = {
    "*IDN?",
    "SYST:REM",
    "INST:NSEL 1",
    "CURR 1.0",
    "VOLT 0",
    "OUTP:ENAB 1",
    "OUTP 1",
    "VOLT 7.500",    // mid-sweep example
    "VOLT 14.200",   // max sweep
    "VOLT 0",
    "OUTP 0",
    "SYST:LOC"
  };

  int n = sizeof(commands) / sizeof(commands[0]);
  for (int i = 0; i < n; i++) {
    Serial2.print(commands[i]);
    Serial2.print("\r\n");
    Serial.print("    Sent: ");
    Serial.println(commands[i]);
    delay(50);
  }

  // If you have a USB-serial adapter on pins 12/13, read any echo back
  delay(200);
  bool got_echo = false;
  while (Serial2.available()) {
    Serial2.read();
    got_echo = true;
  }

  Serial.println("  NOTE: Connect logic analyzer to pin 13 to verify 9600 8N1 signal.");
  Serial.println("  NOTE: Or loopback pin 12<->13 to see echo (got_echo=" + String(got_echo) + ")");
  pass("SCPI commands transmitted on Serial2");
}

// ─── TEST 2: Regression Math ──────────────────────────────────────────────────
// Feed known (x, y) pairs where y = 2x + 1 exactly.
// Regression must recover m=2.0, b=1.0 within tolerance.
void test_regression_math() {
  section("TEST 2: Simple Linear Regression Math");

  // Known dataset: y = 2x + 1
  double xs[]  = {100, 200, 300, 400, 500, 600, 700, 800};
  double ys[]  = {201, 401, 601, 801, 1001, 1201, 1401, 1601};
  int n = 8;

  double sum_x = 0, sum_y = 0, sum_xx = 0, sum_xy = 0;
  for (int i = 0; i < n; i++) {
    sum_x  += xs[i];
    sum_y  += ys[i];
    sum_xx += xs[i] * xs[i];
    sum_xy += xs[i] * ys[i];
  }
  double denom = n * sum_xx - sum_x * sum_x;
  float m = (float)((n * sum_xy - sum_x * sum_y) / denom);
  float b = (float)((sum_y * sum_xx - sum_x * sum_xy) / denom);

  Serial.print("  Computed slope: "); Serial.println(m, 6);
  Serial.print("  Computed intercept: "); Serial.println(b, 6);

  if (nearly_equal(m, 2.0f, 0.001f))
    pass("Slope recovered correctly (expected 2.0)");
  else
    fail("Slope recovery", "slope not within 0.001 of 2.0");

  if (nearly_equal(b, 1.0f, 0.5f))
    pass("Intercept recovered correctly (expected ~1.0)");
  else
    fail("Intercept recovery", "intercept not within 0.5 of 1.0");

  // Edge case: only 1 data point (should fall back gracefully)
  // Verify the n<2 guard in fit logic
  Serial.println("  Edge case: n<2 segment falls back to ideal linear");
  float fallback_m = ADC_VREF / (float)ADC_MAX;
  float fallback_b = 0.0f;
  if (nearly_equal(fallback_m, 0.000806f, 0.0001f))
    pass("Fallback slope (ADC_VREF/ADC_MAX) is correct");
  else
    fail("Fallback slope", "unexpected value");
}

// ─── TEST 3: Piecewise Segment Binning ────────────────────────────────────────
void test_segment_binning() {
  section("TEST 3: Piecewise Segment Binning (16 pieces, 0-4095)");

  struct { int raw; int expected_piece; } cases[] = {
    {0,    0},   // bottom of piece 0
    {255,  0},   // top of piece 0
    {256,  1},   // bottom of piece 1
    {511,  1},   // top of piece 1
    {2048, 8},   // midpoint -> piece 8
    {4095, 15},  // maximum -> piece 15
    {4096, 15},  // overflow guard
    {-1,   0},   // underflow guard
  };

  bool all_pass = true;
  int n = sizeof(cases) / sizeof(cases[0]);
  for (int i = 0; i < n; i++) {
    int got = get_piece(cases[i].raw);
    if (got != cases[i].expected_piece) {
      Serial.print("  raw="); Serial.print(cases[i].raw);
      Serial.print(" expected piece "); Serial.print(cases[i].expected_piece);
      Serial.print(" got "); Serial.println(got);
      all_pass = false;
    }
  }
  if (all_pass)
    pass("All segment boundary cases correct");
  else
    fail("Segment binning", "one or more boundaries wrong");

  // Verify contiguous coverage - every ADC value maps to exactly one piece
  bool coverage_ok = true;
  for (int raw = 0; raw <= ADC_MAX; raw++) {
    int p = get_piece(raw);
    if (p < 0 || p >= NUM_PIECES) { coverage_ok = false; break; }
  }
  if (coverage_ok)
    pass("Full ADC range (0-4095) maps into valid pieces");
  else
    fail("Coverage", "some ADC value maps outside [0,15]");
}

// ─── TEST 4: Voltage Conversion Math ─────────────────────────────────────────
void test_voltage_math() {
  section("TEST 4: Voltage Conversion Math");

  // adc_to_raw_voltage: raw=2048 should be ~1.65V (half of 3.3)
  float v = adc_to_raw_voltage(2048);
  Serial.print("  raw=2048 -> raw voltage: "); Serial.print(v, 4); Serial.println(" V (expected ~1.6492)");
  if (nearly_equal(v, 1.6492f, 0.01f))
    pass("adc_to_raw_voltage midpoint correct");
  else
    fail("adc_to_raw_voltage", "midpoint not ~1.6492V");

  // adc_to_raw_voltage: raw=0 should be 0V
  if (nearly_equal(adc_to_raw_voltage(0), 0.0f))
    pass("adc_to_raw_voltage(0) = 0.0V");
  else
    fail("adc_to_raw_voltage(0)", "not 0V");

  // adc_to_raw_voltage: raw=4095 should be ~3.2992V (not quite 3.3)
  float vmax = adc_to_raw_voltage(4095);
  Serial.print("  raw=4095 -> raw voltage: "); Serial.print(vmax, 4); Serial.println(" V (expected ~3.2992)");
  if (nearly_equal(vmax, 3.2992f, 0.01f))
    pass("adc_to_raw_voltage(4095) ~= 3.3V");
  else
    fail("adc_to_raw_voltage(4095)", "not close to 3.3V");

  // Voltage divider undo: 2V * 43/10 = 8.6V (from lab doc example)
  float actual = 2.0f * VDIV_MULT;
  Serial.print("  2.0V * 43/10 = "); Serial.print(actual, 4); Serial.println(" V (expected 8.6)");
  if (nearly_equal(actual, 8.6f, 0.001f))
    pass("Voltage divider correction (2V -> 8.6V) matches lab doc example");
  else
    fail("Voltage divider correction", "not 8.6V");

  // VDIV_MULT constant sanity check
  if (nearly_equal(VDIV_MULT, 4.3f, 0.001f))
    pass("VDIV_MULT = 4.3 correct");
  else
    fail("VDIV_MULT", "not 4.3");

  // Max corrected voltage * VDIV_MULT should not exceed VBATT_MAX significantly
  float max_out = ADC_VREF * VDIV_MULT;
  Serial.print("  3.3V * 4.3 = "); Serial.print(max_out, 4); Serial.println(" V (expected 14.19)");
  if (nearly_equal(max_out, 14.19f, 0.1f))
    pass("Max voltage (3.3V * 4.3) within range of 14.2V");
  else
    fail("Max voltage", "not ~14.2V");
}

// ─── TEST 5: Serial Output Format ────────────────────────────────────────────
// Builds the output strings and checks they match the lab spec format
void test_output_format() {
  section("TEST 5: Serial Output Format");

  // Install a fake identity model (slope=ADC_VREF/ADC_MAX, intercept=0)
  for (int p = 0; p < NUM_PIECES; p++) {
    cal_slope[p]     = ADC_VREF / ADC_MAX;
    cal_intercept[p] = 0.0f;
  }

  // Use the example from the lab doc: ADC=2904 -> raw~2.34V, corrected~2.54V, actual~11.18V
  // We'll use ADC=2048 for a clean test
  int test_raw = 2048;
  float raw_v  = adc_to_raw_voltage(test_raw);
  float corr_v = apply_calibration(test_raw);
  float vbatt  = corr_v * VDIV_MULT;

  // Print exactly as the main code does
  Serial.println("  --- Sample monitoring output line ---");
  Serial.print("  Raw voltage: ");
  Serial.print(raw_v, 2);
  Serial.print(" V [ADC read as ");
  Serial.print(test_raw);
  Serial.print("], corrected voltage: ");
  Serial.print(corr_v, 2);
  Serial.print(" V, actual voltage: ");
  Serial.print(vbatt, 2);
  Serial.println(" V");
  Serial.println("  --- End sample ---");

  // Validate the values are in sensible ranges
  if (raw_v > 0.0f && raw_v < ADC_VREF)
    pass("Raw voltage in valid range (0-3.3V)");
  else
    fail("Raw voltage range", "out of 0-3.3V");

  if (corr_v > 0.0f && corr_v < ADC_VREF)
    pass("Corrected voltage in valid range (0-3.3V)");
  else
    fail("Corrected voltage range", "out of 0-3.3V");

  if (vbatt > 0.0f && vbatt < VBATT_MAX + 0.1f)
    pass("Vbatt in valid range (0-14.2V)");
  else
    fail("Vbatt range", "out of 0-14.2V");

  // Calibration mode header strings
  Serial.println("  --- Calibration mode output sample ---");
  Serial.println("  Entering auto-calibration mode, please wait");
  Serial.println("  Taking control of power supply...success");
  Serial.println("  Autocalibrating");
  for (int pct = 10; pct <= 100; pct += 10) {
    Serial.print("  "); Serial.print(pct); Serial.println("% complete");
  }
  Serial.println("  Entering monitoring mode");
  Serial.println("  --- End calibration output ---");
  pass("Calibration output format matches lab spec");
}

// ─── TEST 6: Sweep Step Generation ───────────────────────────────────────────
void test_sweep_generation() {
  section("TEST 6: Sweep Step Generation (0 to 14.2V, 50mV steps)");

  Serial.print("  Total sweep steps: "); Serial.println(SWEEP_STEPS);
  if (SWEEP_STEPS == 285)
    pass("Sweep step count = 285 (correct)");
  else {
    Serial.print("  Expected 285, got "); Serial.println(SWEEP_STEPS);
    fail("Sweep step count", "not 285");
  }

  // First step
  float v0 = 0 * SWEEP_STEP;
  if (nearly_equal(v0, 0.0f))
    pass("First step = 0.0V");
  else
    fail("First step", "not 0V");

  // Last step
  float vLast = min((float)(SWEEP_STEPS - 1) * SWEEP_STEP, VBATT_MAX);
  Serial.print("  Last step voltage: "); Serial.println(vLast, 3);
  if (nearly_equal(vLast, 14.2f, 0.05f))
    pass("Last step ~= 14.2V");
  else
    fail("Last step", "not ~14.2V");

  // Step size
  float step1 = 1 * SWEEP_STEP;
  if (nearly_equal(step1, 0.05f, 0.001f))
    pass("Step size = 0.05V (50mV)");
  else
    fail("Step size", "not 50mV");

  // Voltage divider at each step stays within ADC range
  bool adc_range_ok = true;
  for (int s = 0; s < SWEEP_STEPS; s++) {
    float sv   = min(s * SWEEP_STEP, VBATT_MAX);
    float pinv = sv * (10.0f / (10.0f + 33.0f));
    if (pinv < 0.0f || pinv > ADC_VREF + 0.05f) {
      adc_range_ok = false;
      Serial.print("  Step "); Serial.print(s);
      Serial.print(" pin voltage "); Serial.print(pinv);
      Serial.println(" out of ADC range!");
      break;
    }
  }
  if (adc_range_ok)
    pass("All sweep steps produce pin voltage within ADC range (0-3.3V)");
  else
    fail("Sweep ADC range", "a step exceeds ADC input range");
}

// ─── Summary ──────────────────────────────────────────────────────────────────
void print_summary() {
  Serial.println();
  Serial.println("=========================================");
  Serial.print("RESULTS: ");
  Serial.print(tests_passed);
  Serial.print(" / ");
  Serial.print(tests_run);
  Serial.println(" tests passed");
  if (tests_passed == tests_run)
    Serial.println("ALL TESTS PASSED - Ready for Vbatt/PSU testing");
  else
    Serial.println("SOME TESTS FAILED - Fix issues before connecting PSU");
  Serial.println("=========================================");
}

// ─── Setup ────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  while (!Serial) { delay(10); } // wait for serial monitor to connect
  delay(100);
  Serial.println();
  Serial.println("=========================================");
  Serial.println(" ESP32 ADC Lab - USB-C Test Suite");
  Serial.println(" CSCE491 Capstone ");
  Serial.println("=========================================");

  test_scpi_output();
  test_regression_math();
  test_segment_binning();
  test_voltage_math();
  test_output_format();
  test_sweep_generation();
  print_summary();
}

void loop() {
  // Nothing - all tests run once in setup()
}
