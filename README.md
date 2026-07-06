# Battery/Motor Thermal Monitoring & Validation Rig

## What this actually is
A small-scale testbed built to simulate the kind of thermal monitoring and validation work done on battery packs and motors in EV systems. **This was not tested on real EV hardware** — it's a self-built rig using 18650 cells / a small BLDC motor as a load, built to demonstrate the monitoring, threshold-detection, and validation methodology used in real battery/motor engineering.

Don't oversell this in interviews. If asked, say exactly what it is: a testbed you designed and built to practice validation methodology, not a claim of testing production EV components.

## Problem it addresses
Batteries and motors generate heat under load. Left unmonitored, thermal buildup causes performance degradation, accelerated aging, or in the worst case, thermal runaway. This rig monitors temperature and current in real time, calculates rate of thermal rise (not just absolute temperature — rate is the earlier and more useful warning signal), and triggers a protective response when thresholds are crossed.

## Hardware
- ESP32 DevKit
- 2–3x DS18B20 waterproof temperature sensors (placed at different points on the load)
- ACS712 current sensor (20A or 30A variant depending on your load)
- 5V relay module (for fan/cutoff control)
- Small 12V fan (active cooling response)
- Load: 18650 battery pack under controlled discharge, OR small BLDC motor driven at varying duty cycle
- Breadboard, jumper wires, 4.7kΩ pull-up resistor (for DS18B20 OneWire bus)

## Wiring notes
- DS18B20s share a single OneWire data line on GPIO4, each with a unique ROM address read at boot
- ACS712 analog output to GPIO34 (ADC1, avoid GPIO pins shared with WiFi ADC2 channels)
- Relay control on GPIO26, driving the fan through a separate 12V supply — do NOT power the fan off the ESP32 rail

## What the firmware actually does
1. Reads temperature from all sensors every 2 seconds
2. Reads current draw from ACS712, converts to amps
3. Calculates rate of temperature change (°C/min) using a rolling window — this is the actual validation signal, not just raw temp
4. If temp exceeds a hard threshold OR rate of rise exceeds a warning threshold, triggers the relay (fan on / load cutoff)
5. Pushes timestamped readings to Firebase Realtime Database
6. Dashboard (Streamlit) pulls from Firebase and plots temp, current, and rate-of-rise over time

## Test methodology (fill this in only after you've actually run it)
Run a minimum of 3 controlled load cycles at different current levels. For each cycle, record:
- Peak temperature reached
- Time to reach peak
- Rate of rise at the steepest point
- Whether the threshold response triggered, and at what point

**Do not fabricate this data. If you haven't run the tests, this section stays empty until you have.**

| Test # | Load (A) | Peak Temp (°C) | Time to Peak (min) | Max Rate (°C/min) | Threshold Triggered? |
|--------|----------|-----------------|----------------------|----------------------|------------------------|
| 1      |          |                 |                      |                      |                        |
| 2      |          |                 |                      |                      |                        |
| 3      |          |                 |                      |                      |                        |

## Findings
(Write this after you have real data. One or two honest paragraphs on what you observed — e.g. "rate of rise was a better early predictor than absolute temperature because X" — carries more weight in an interview than any amount of polished code.)

## Limitations (be upfront about these, don't wait for someone to catch them)
- Small-scale testbed, not validated against real EV battery/motor thermal profiles
- No thermal camera used — point measurements only, not full thermal mapping
- Relay-based cutoff has response latency not characterized in this build

## Stack
ESP32 (C++/Arduino) · Firebase Realtime Database · Streamlit (Python)
