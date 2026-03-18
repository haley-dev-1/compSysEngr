#!/usr/bin/env python3
"""
ESP32 ADC Calibration Lab - PC Simulator
CSCE491 Systems Engineering

Simulates the ESP32 program behavior:
  - Calibration mode: sweeps 0-14.2V, builds 16-piece piecewise linear model
  - Monitoring mode: lets you input voltages and see raw/corrected/actual output

Run: python adc_simulator.py  (or double-click / execute directly)
"""

import time
import math
import sys
import os

# ─── Constants ────────────────────────────────────────────────────────────────
ADC_MAX       = 4095
ADC_VREF      = 3.3
VDIV_RATIO    = 10.0 / (10.0 + 33.0)   # 0.2326
VDIV_MULT     = 43.0 / 10.0            # undo divider
VBATT_MAX     = 14.2
NUM_PIECES    = 16
PIECE_SIZE    = ADC_MAX // NUM_PIECES   # 256 counts per segment
SWEEP_STEP    = 0.05                    # 50 mV
SWEEP_STEPS   = int(VBATT_MAX / SWEEP_STEP) + 1  # 285

# ─── Simulated ESP32 ADC nonlinearity ─────────────────────────────────────────
# Models the real ESP32 ADC curve: nonlinear at top and bottom ends.
# Uses a sigmoid-blend approach to mimic the behavior shown in Figure 2.
def simulated_adc_read(true_voltage_at_pin: float) -> int:
    """
    Given the true voltage at pin 34 (0-3.3V after divider),
    return what the ESP32 ADC would actually read (0-4095).
    Simulates nonlinearity: reads low at bottom, high at top.
    """
    if true_voltage_at_pin <= 0:
        return 0
    if true_voltage_at_pin >= ADC_VREF:
        return ADC_MAX

    norm = true_voltage_at_pin / ADC_VREF  # 0.0 to 1.0

    # Simulate nonlinearity: ESP32 ADC compresses low end and clips high end
    # Based on typical ESP32 ADC characteristic curve
    if norm < 0.05:
        # Very low end - reads higher than ideal (offset error)
        distorted = norm * 0.6 + 0.02
    elif norm < 0.15:
        distorted = norm * 0.75 + 0.01
    elif norm > 0.90:
        # High end - saturates early
        distorted = 0.90 + (norm - 0.90) * 0.5
    elif norm > 0.80:
        distorted = norm * 0.95 + 0.04
    else:
        # Mid range - fairly linear with slight gain error
        distorted = norm * 1.02 - 0.01

    # Add small simulated noise (+/- 5 counts)
    import random
    noise = random.randint(-5, 5) / ADC_MAX
    distorted = max(0.0, min(1.0, distorted + noise))

    return int(distorted * ADC_MAX)

# ─── Calibration model ────────────────────────────────────────────────────────
cal_slope     = [ADC_VREF / ADC_MAX] * NUM_PIECES
cal_intercept = [0.0] * NUM_PIECES

def get_piece(raw_adc: int) -> int:
    p = raw_adc // (PIECE_SIZE + 1)
    return max(0, min(NUM_PIECES - 1, p))

def apply_calibration(raw_adc: int) -> float:
    p = get_piece(raw_adc)
    corrected = cal_slope[p] * raw_adc + cal_intercept[p]
    return max(0.0, min(ADC_VREF, corrected))

def adc_to_raw_voltage(raw_adc: int) -> float:
    return (raw_adc / ADC_MAX) * ADC_VREF

# ─── Simple linear regression ─────────────────────────────────────────────────
def fit_segment(xs, ys):
    n = len(xs)
    if n < 2:
        return ADC_VREF / ADC_MAX, 0.0
    sum_x  = sum(xs)
    sum_y  = sum(ys)
    sum_xx = sum(x*x for x in xs)
    sum_xy = sum(x*y for x, y in zip(xs, ys))
    denom  = n * sum_xx - sum_x ** 2
    if denom == 0:
        return ADC_VREF / ADC_MAX, 0.0
    m = (n * sum_xy - sum_x * sum_y) / denom
    b = (sum_y * sum_xx - sum_x * sum_xy) / denom
    return m, b

# ─── Terminal helpers ─────────────────────────────────────────────────────────
def clear():
    os.system('cls' if os.name == 'nt' else 'clear')

def color(text, code):
    # ANSI colors - works in modern Windows CMD / PowerShell / any terminal
    return f"\033[{code}m{text}\033[0m"

def green(t):  return color(t, "92")
def yellow(t): return color(t, "93")
def cyan(t):   return color(t, "96")
def red(t):    return color(t, "91")
def bold(t):   return color(t, "1")

def print_header():
    print(bold(cyan("=" * 62)))
    print(bold(cyan("   ESP32 ADC Calibration Simulator  |  CSCE491")))
    print(bold(cyan("=" * 62)))
    print()

def progress_bar(pct, width=40):
    filled = int(width * pct / 100)
    bar = "█" * filled + "░" * (width - filled)
    return f"[{bar}] {pct:3d}%"

# ─── Calibration Mode ─────────────────────────────────────────────────────────
def run_calibration():
    print(yellow("Entering auto-calibration mode, please wait"))
    time.sleep(0.3)
    print("Taking control of power supply...", end="", flush=True)
    time.sleep(0.5)
    print(green("success"))
    print()
    print("Autocalibrating")
    print()

    # Segment accumulators
    seg_x  = [[] for _ in range(NUM_PIECES)]
    seg_y  = [[] for _ in range(NUM_PIECES)]

    last_pct_reported = 0

    for step in range(SWEEP_STEPS):
        set_v      = min(step * SWEEP_STEP, VBATT_MAX)
        pin_v      = set_v * VDIV_RATIO          # voltage at ADC pin after divider

        # Simulate 8 averaged ADC reads (as ESP32 code does)
        raw_sum = sum(simulated_adc_read(pin_v) for _ in range(8))
        raw_adc = raw_sum // 8

        # x = ADC count, y = true voltage at pin (what it should read)
        p = get_piece(raw_adc)
        seg_x[p].append(float(raw_adc))
        seg_y[p].append(pin_v)

        pct = int(((step + 1) / SWEEP_STEPS) * 100)
        # Reprint progress bar on same line
        print(f"\r  {progress_bar(pct)}  (PSU: {set_v:.2f}V)", end="", flush=True)

        # Report at 10% milestones (matching ESP32 output)
        report_pct = (pct // 10) * 10
        if report_pct > last_pct_reported and report_pct <= 100:
            last_pct_reported = report_pct

        time.sleep(0.01)  # simulate settle + ADC read time

    print()  # newline after progress bar
    print()

    # Fit model
    for p in range(NUM_PIECES):
        if len(seg_x[p]) >= 2:
            cal_slope[p], cal_intercept[p] = fit_segment(seg_x[p], seg_y[p])
        else:
            cal_slope[p]     = ADC_VREF / ADC_MAX
            cal_intercept[p] = 0.0

    # Print milestone completions like ESP32
    for pct in range(10, 110, 10):
        print(f"  {green(str(pct) + '% complete')}")
        time.sleep(0.03)

    print()
    print(bold("Calibration complete. Model built with 16 piecewise segments."))
    print()

    # Show model summary
    print(cyan("  Segment | ADC Range  |   Slope    | Intercept"))
    print(cyan("  --------+------------+------------+----------"))
    for p in range(NUM_PIECES):
        lo = p * (PIECE_SIZE + 1)
        hi = min(lo + PIECE_SIZE, ADC_MAX)
        print(f"     {p:2d}   | {lo:4d}-{hi:4d} | {cal_slope[p]:10.6f} | {cal_intercept[p]:9.6f}")
    print()

# ─── Monitoring Mode ──────────────────────────────────────────────────────────
def run_monitoring():
    print(yellow("Entering monitoring mode"))
    print()
    print("  Enter a Vbatt voltage (0 - 14.2 V) to simulate a reading.")
    print("  Type " + bold("'auto'") + " to cycle through 0-14.2V automatically.")
    print("  Type " + bold("'quit'") + " to exit.")
    print()

    while True:
        try:
            user_in = input(bold(cyan("  Vbatt (V) > "))).strip().lower()
        except (EOFError, KeyboardInterrupt):
            print("\n\nExiting.")
            break

        if user_in in ("quit", "q", "exit"):
            print("\nExiting simulator.")
            break

        elif user_in == "auto":
            print()
            print(yellow("  Auto-cycling 0 → 14.2 V in 0.5 V steps. Press Ctrl+C to stop."))
            print()
            try:
                for v in [x * 0.5 for x in range(int(VBATT_MAX / 0.5) + 1)]:
                    _print_reading(v)
                    time.sleep(1.0)
            except KeyboardInterrupt:
                print("\n")
            continue

        else:
            try:
                vbatt = float(user_in)
            except ValueError:
                print(red("  Invalid input. Enter a number between 0 and 14.2\n"))
                continue

            if not (0.0 <= vbatt <= VBATT_MAX):
                print(red(f"  Out of range. Must be 0 to {VBATT_MAX} V\n"))
                continue

            _print_reading(vbatt)

def _print_reading(vbatt: float):
    pin_v   = vbatt * VDIV_RATIO
    raw_sum = sum(simulated_adc_read(pin_v) for _ in range(8))
    raw_adc = raw_sum // 8

    raw_voltage       = adc_to_raw_voltage(raw_adc)
    corrected_voltage = apply_calibration(raw_adc)
    actual_vbatt      = corrected_voltage * VDIV_MULT

    # Quality indicator
    error = abs(actual_vbatt - vbatt)
    if error < 0.3:
        qual = green("✓ good")
    elif error < 0.8:
        qual = yellow("~ ok")
    else:
        qual = red("✗ poor")

    print(
        f"  Raw voltage: {yellow(f'{raw_voltage:.2f} V')} "
        f"[ADC read as {raw_adc}], "
        f"corrected voltage: {cyan(f'{corrected_voltage:.2f} V')}, "
        f"actual voltage: {green(f'{actual_vbatt:.2f} V')}  "
        f"[set: {vbatt:.2f}V | err: {error:.2f}V {qual}]"
    )
    print()

# ─── Main ─────────────────────────────────────────────────────────────────────
def main():
    # Enable ANSI on Windows
    if os.name == 'nt':
        os.system('color')

    clear()
    print_header()
    run_calibration()
    run_monitoring()

if __name__ == "__main__":
    main()
