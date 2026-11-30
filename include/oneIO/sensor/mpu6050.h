/**
 * @file mpu6050.h
 * @author Rui Azevedo (ruihfazevedo@gmail.com)
 * @brief MPU-6050 I2C IMU (3-axis accel + 3-axis gyro) — HAPI component.
 */

#pragma once
#include <hapi/hapi.h>
#include <oneBus/twiMaster.h>
#include <stdint.h>

namespace oneIO::sensor {

  // MPU-6050 — InvenSense 6-axis IMU, I2C address 0x68 (AD0 low) or 0x69 (AD0 high).
  //
  // Register map (used here):
  //   0x6B  PWR_MGMT_1 — write 0x00 to wake from sleep, select internal 8MHz clock
  //   0x1B  GYRO_CONFIG — write 0x00 → ±250°/s (131 LSB/°/s)
  //   0x1C  ACCEL_CONFIG — write 0x00 → ±2g (16384 LSB/g)
  //   0x3B–0x40  ACCEL_XOUT_H/L, YOUT, ZOUT (big-endian int16)
  //   0x41–0x42  TEMP_OUT_H/L
  //   0x43–0x48  GYRO_XOUT_H/L, YOUT, ZOUT
  //
  // TwiMaster must provide: begin(), begin_write(addr), write_byte(b), end_write(),
  //                          request_from(addr, n) → n, read_byte() → u8.
  // Compatible with oneBus::I2cMaster<Freq> + any TwiCore chain.
  /// @brief MPU-6050 I2C IMU; read() returns accel/gyro/temp as raw int16 counts
  template<typename TwiMaster, uint8_t Addr = 0x68>
  struct MPU6050 {
    static_assert(oneBus::is_twi_master<TwiMaster>::value,
      "TwiMaster must satisfy oneBus::is_twi_master — see <oneBus/twiMaster.h>");
    struct SensorDef {
      SensorDef() = delete;
      static void begin() {}
    };
    using Api = hapi::APIOf<SensorDef, MPU6050<TwiMaster, Addr>>;

    struct Reading {
      int16_t ax, ay, az;   // accel counts (±2g range → 16384 LSB/g)
      int16_t gx, gy, gz;   // gyro counts (±250°/s → 131 LSB/°/s)
      int16_t temp_raw;      // temperature raw

      [[nodiscard]] float accelG(int16_t v)  const { return v / 16384.0f; }
      [[nodiscard]] float gyroDps(int16_t v) const { return v / 131.0f; }
      [[nodiscard]] float tempC()            const { return temp_raw / 340.0f + 36.53f; }
    };

    template<typename O>
    struct Part : O {
      static void begin() {
        TwiMaster::begin();
        _write_reg(0x6B, 0x00);  // PWR_MGMT_1: wake, 8MHz internal clock
        _write_reg(0x1B, 0x00);  // GYRO_CONFIG: ±250°/s
        _write_reg(0x1C, 0x00);  // ACCEL_CONFIG: ±2g
        O::begin();
      }

      [[nodiscard]] static Reading read() {
        // Read 14 bytes starting at ACCEL_XOUT_H (0x3B): ax,ay,az,temp,gx,gy,gz
        TwiMaster::begin_write(Addr);
        TwiMaster::write_byte(0x3B);
        TwiMaster::end_write();
        TwiMaster::request_from(Addr, 14);
        Reading r;
        r.ax = _read16(); r.ay = _read16(); r.az = _read16();
        r.temp_raw = _read16();
        r.gx = _read16(); r.gy = _read16(); r.gz = _read16();
        return r;
      }

      [[nodiscard]] static int16_t readTemp() {
        TwiMaster::begin_write(Addr);
        TwiMaster::write_byte(0x41);
        TwiMaster::end_write();
        TwiMaster::request_from(Addr, 2);
        return _read16();
      }

      // Configure gyro full-scale: 0=±250, 1=±500, 2=±1000, 3=±2000 °/s
      static void setGyroRange(uint8_t r) { _write_reg(0x1B, uint8_t(r << 3)); }
      // Configure accel full-scale: 0=±2g, 1=±4g, 2=±8g, 3=±16g
      static void setAccelRange(uint8_t r) { _write_reg(0x1C, uint8_t(r << 3)); }

    private:
      static int16_t _read16() {
        uint8_t hi = TwiMaster::read_byte();
        uint8_t lo = TwiMaster::read_byte();
        return int16_t(uint16_t(hi) << 8 | lo);
      }
      static void _write_reg(uint8_t reg, uint8_t val) {
        TwiMaster::begin_write(Addr);
        TwiMaster::write_byte(reg);
        TwiMaster::write_byte(val);
        TwiMaster::end_write();
      }
    };
  };

} // oneIO::sensor
