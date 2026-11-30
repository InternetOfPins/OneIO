# <img src="logo.png" alt="OneIO logo" width="32" height="32"> OneIO

**HAPI Compatibility:** Works with new Check/Apply/ApplyPack API (2026-Q2)

IOP hardware I/O device drivers — displays, sensors, EEPROM, PWM, RTC, RF. Pure-static HAPI components; no host-side buffers, no dynamic allocation.

Part of the [InternetOfPins](https://github.com/InternetOfPins) project family.

## Displays

### SSD1306 OLED — I2C (128×64)

```cpp
#include <oneIO/display/i2cOled.h>

// Arduino Wire (ESP32: SDA=5, SCL=4; AVR: default pins)
using MyOled = oneIO::display::I2cOledWire<Wire, 5, 4>;
MyOled::begin();
MyOled::clear();
MyOled::setCursor(0, 0);  // col in pixels, page (0-7, 8 px each)
MyOled::print('H');
MyOled::fillRect(0, 0, 128, 1, 0x00);  // clear top page
```

For AVR with direct TWI: `I2cOled<AvrTwiMaster<100000UL, F_CPU>, 0x3C>`.

### SSD1306 OLED — SPI

```cpp
#include <oneIO/display/spiOled.h>
```

### ST7735 TFT — SPI (colour, OledOut-compatible)

```cpp
#include <oneIO/display/st7735.h>

// SpiSt7735<SpiMaster, CS, DC, RST, Width, Height, MADCTL, Xoffset, Yoffset>
using Tft = oneIO::display::SpiSt7735<MySpi, CS_PIN, DC_PIN, RST_PIN, 128, 160>;
Tft::begin();  // full init sequence (SWRESET, SLPOUT, FRMCTR, COLMOD, ...)
```

`ST7735` implements the same `OledOut` interface as `SSD1306`: `setCursor()`, `print()`, `fillRect()`, `setInverted()`. Use `oneMenu::OledDisplay<Tft>` as a drop-in for the OLED display in OneMenu.

### HD44780 character LCD — I2C (PCF8574 backpack)

```cpp
#include <oneIO/display/i2cLcd.h>

using MyLcd = oneIO::display::I2cLcd<TwiMaster, 0x27, 16, 2>;
MyLcd::begin();
MyLcd::setCursor(0, 0);
MyLcd::print('H');
MyLcd::clear();
```

Same 4-bit `Hd44780` driver over any `TwiMaster` — AVR hardware TWI or
`OneChip`'s `hw::stm32::chip::Twi<>`. Hardware-verified on ATmega328 and
STM32F103 (the latter at both 72 and 64 MHz — see
[`examples/i2cLcd`](examples/i2cLcd)), and reachable from Rust over FFI
([`HAPI/examples/rust_stm32_bridge`](https://github.com/InternetOfPins/HAPI/tree/main/examples/rust_stm32_bridge)).

### PCD8544 — Nokia 5110 LCD (SPI)

```cpp
#include <oneIO/display/pcd8544.h>
```

## Sensors

### AHT10 / AHT20 — I2C humidity + temperature

```cpp
#include <oneIO/sensor/aht.h>

using Sensor = oneIO::sensor::AHT<TwiMaster>::Api;  // AHT20/AHT30; AHT<TwiMaster, 0xE1> for the AHT10

Sensor::begin();
if (Sensor::measure()) {             // blocking: trigger + 80 ms wait + read
  int16_t  t  = Sensor::tempC10();   // tenths: 235 = 23.5 °C
  uint16_t rh = Sensor::rhPct10();   //         652 = 65.2 %RH
}
```

### DS18B20 — 1-Wire temperature

```cpp
#include <oneIO/sensor/ds18b20.h>
#include <oneBus/oneWire.h>

using Bus  = oneBus::OneWire<4>;             // Arduino pin 4
using Temp = oneIO::sensor::DS18B20<Bus>::Api;

Temp::begin();
if (Temp::trigger()) {                       // start conversion (non-blocking)
  // ... wait 750 ms ...
  auto r = Temp::read();                     // r.tempC(), r.tempX16(), r.ok
}
auto r2 = Temp::sample();                    // or blocking: trigger + 750 ms + read
```

On AVR, `oneBus::AvrOneWire<hw::avr::chip::PortC, 4>` (with `<chips/avr/avrPort.h>`) is the direct-register bus for the same driver. `ok` reports the presence pulse only: the scratchpad CRC is not checked.

### MAX31855 — SPI thermocouple amplifier (K-type)

```cpp
#include <oneIO/sensor/max31855.h>

using TC = oneIO::sensor::MAX31855<SpiMaster, CS_PIN>::Api;  // CS_PIN: a pin type with begin/on/off

TC::begin();
auto r = TC::read();
if (r.ok) printf("%.2f °C  cold=%.2f °C\n", r.tempC(), r.coldC());
```

Fault bits: `r.openCircuit()`, `r.shortGnd()`, `r.shortVcc()`.

### MPU6050 — I2C 6-axis IMU

```cpp
#include <oneIO/sensor/mpu6050.h>

using Imu = oneIO::sensor::MPU6050<TwiMaster>::Api;  // 0x68; MPU6050<TwiMaster, 0x69> with AD0 high

Imu::begin();                  // wakes the device: ±2 g, ±250 °/s
auto r = Imu::read();          // raw counts: r.ax, r.ay, r.az, r.gx, r.gy, r.gz
float g = r.accelG(r.az);      // also r.gyroDps(r.gz), r.tempC()

Imu::setAccelRange(2);         // after begin(): 0..3 = ±2/4/8/16 g
Imu::setGyroRange(1);          //                0..3 = ±250/500/1000/2000 °/s
```

`accelG()` and `gyroDps()` assume the default ranges; with another range, scale the raw counts yourself. `read()` does not report a missing device.

## EEPROM

### AT24Cxx — I2C EEPROM

```cpp
#include <oneIO/eeprom/at24c.h>

// AT24C32: 4 kB, 32-byte pages, address 0x50
using Eep = oneIO::eeprom::AT24CWire<Wire, SDA, SCL, 0x50, 32>;
Eep::begin();
Eep::write(0, buf, len);
Eep::read(0, buf, len);
```

### EepromBlock — wear-levelled structured store

Wraps any EEPROM backend with CRC32 validation, version signatures, and block-recycle wear levelling.

```cpp
#include <oneIO/eeprom/store.h>

struct Settings { int bright; int speed; };

// 256 bytes assigned, 32-byte pages → 8 recycle cells
using Store = oneIO::eeprom::EepromBlock<Eep, Settings, 256>;

Store::begin();                     // scan: find newest valid cell
if (Store::valid()) {
  Settings s; Store::load(s);       // restore from EEPROM
}
Store::save(currentSettings);       // advance cell + write + CRC
```

Pair with `AvrEeprom<1024>` (ATmega328P internal) or `AT24CWire<>` for external flash.

## PWM

### PCA9685 — I2C 16-channel 12-bit PWM driver

```cpp
#include <oneIO/pwm/pca9685.h>

using Pwm = oneIO::pwm::PCA9685<TwiMaster, 0x40>::Api;
Pwm::begin(50);             // 50 Hz (servo)
Pwm::set(0, 307);           // channel 0, ~1.5 ms pulse (centre)
```

## RTC

### DS3231 — I2C real-time clock

```cpp
#include <oneIO/rtc/ds3231.h>
```

## RF

### TinyRC — PPM RC transmitter/receiver

```cpp
#include <oneIO/rf/tinyRC.h>
```

### OneSw — simple single-wire RF protocol

```cpp
#include <oneIO/rf/oneSw.h>
```

## Storage

### SD card (SPI)

```cpp
#include <oneIO/storage/sdcard.h>
```

## Integration with OneMenu

`OledDisplay<MyOled>`, `OledDisplay<Tft>`, and `LcdDisplay<MyLcd>` from [OneMenu](https://github.com/InternetOfPins/OneMenu) wrap display drivers for menu output.

## License

MIT — see [LICENSE](LICENSE).

*Author: Rui Azevedo (neu-rah) · Azores, Portugal*
