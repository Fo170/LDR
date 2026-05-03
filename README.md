# LDR Library
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](https://www.gnu.org/licenses/gpl-3.0)
[![Arduino Badge](https://img.shields.io/badge/framework-arduino-brightgreen?logo=arduino.svg)](https://www.arduino.cc/)
[![PlatformIO](https://img.shields.io/badge/platformio-All_µC-violet?logo=platformio)](https://platformio.org/)
[![Arduino Library Badge](https://www.ardu-badge.com/badge/LDR.svg)](https://github.com/Fo170?tab=repositories)

Arduino/ESP8266 header-only library for LDR (Light Dependent Resistor) calibration using log-log regression.

## Author

Olivier Fournet - olivier.fournet@free.fr

## Repository

https://github.com/Fo170/LDR

## Installation

### PlatformIO

```bash
lib_deps =
    https://github.com/Fo170/LDR.git
```

Or add manually in `platformio.ini`:

```ini
lib_deps =
    Fo170/LDR@^1.0.0
```

### Arduino IDE

1. Sketch > Include Library > Add .ZIP Library
2. Select the downloaded archive

## Usage

```c
#include <LDR.h>

LDR_PointCal mesures[LDR_MAX_POINTS];
LDR_Params calibration;
uint8_t nb_mesures = 0;

void setup() {
    // Add calibration points (lux, V_ADC) or (lux, R_LDR)
    LDR_AjouterPoint(mesures, &nb_mesures, 155000.0f, 0.0f, 0.438f);  // plein soleil
    LDR_AjouterPoint(mesures, &nb_mesures, 50000.0f, 0.0f, 1.2f);    // ombre légère
    LDR_AjouterPoint(mesures, &nb_mesures, 500.0f, 0.0f, 2.8f);      // intérieur éclairé

    // Calibrate
    if (LDR_Calibrer(mesures, nb_mesures, &calibration)) {
        // calibration.k, calibration.gamma, calibration.r_squared
    }
}

void loop() {
    uint16_t adc = analogRead(A0);
    float lux = LDR_ADCtoLux(adc, 1023, &calibration);
}
```

## Configuration

Define these before `#include <LDR.h>`:

| Define | Default | Description |
|--------|---------|--------------|
| `LDR_VREF` | 3.3V | Voltage reference |
| `LDR_R1_KOHM` | 2.174kΩ | Divider resistor |
| `LDR_MAX_POINTS` | 20 | Max calibration points |
| `LDR_DEFAULT_GAMMA` | 1.0 | Default gamma if no calibration |
| `LDR_DEFAULT_K` | 10MΩ | Default k if no calibration |
| `LDR_DEBUG` | - | Enable debug output |

## Functions

- `LDR_AjouterPoint()` - Add calibration point
- `LDR_Calibrer()` - Perform log-log regression
- `LDR_ADCtoLux()` - Convert ADC to lux
- `LDR_VtoLux()` - Convert voltage to lux
- `LDR_RtoLux()` - Convert resistance to lux
- `LDR_InitParams()` - Initialize parameters
- `LDR_PrintParams()` - Print calibration (if `LDR_DEBUG`)

## Supported Platforms

- ESP8266
- ESP32
- AVR (Arduino Uno, Nano, etc.)
- STM32

## Licence

License: GPL v3 - voir [LICENSE](LICENSE)