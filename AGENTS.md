# AGENTS.md

## Project Type
Arduino/ESP8266 header-only library for LDR (Light Dependent Resistor) calibration.

## Usage
```c
#include "LDR.h"
```

## Configuration
Override defaults by defining these before including the header:
- `LDR_VREF` - voltage reference (default: 3.3V)
- `LDR_R1_KOHM` - divider resistor in kΩ (default: 2.174kΩ)
- `LDR_MAX_POINTS` - max calibration points (default: 20)
- `LDR_DEFAULT_GAMMA` - default gamma if no calibration (default: 1.0)
- `LDR_DEFAULT_K` - default k if no calibration (default: 10MΩ)
- `LDR_DEBUG` - enable debug output (uses `<stdio.h>`)

## Workflow
1. Create `LDR_PointCal` array and `LDR_Params` struct
2. Add calibration points with `LDR_AjouterPoint()` using either (lux, R_LDR) or (lux, V_ADC)
3. Call `LDR_Calibrer()` to compute k and gamma via log-log regression
4. Use `LDR_ADCtoLux()`, `LDR_VtoLux()`, or `LDR_RtoLux()` to convert readings

## Platform Notes
- Works with ESP8266 (10-bit ADC, 0-1023) and other Arduino boards
- For Serial output, replace `printf` with `Serial.printf` in `LDR_PrintParams()`
- No build system - include header directly in Arduino sketch