#pragma once
#include <hapi/hapi.h>
#include <oneChip/clock.h>
#include <oneBus/twiMaster.h>
#include <stdint.h>

namespace oneIO::eeprom {

  // AT24Cxx I2C EEPROM driver — raw byte read/write.
  // TwiMaster: ArduinoWire<wire> or any type providing
  //   begin(), begin_write(addr), write_byte(b), end_write(),
  //   request_from(addr, n), read_byte()
  // Addr:     0x50..0x57 (A0-A2 pins)
  // PageSize: 8 (AT24C01/02), 16 (04/08/16), 32 (32/64), 64 or 128 (larger parts)
  // AddrBytes: word-address bytes, 1 up to the AT24C16 and 2 from the AT24C32; follows PageSize unless given.
  //            With 1, address bits 8-10 go in the device address (04/08/16).
  /// @brief AT24Cxx I2C EEPROM driver; raw byte read/write with page-write and 32-byte chunk reads
  template<typename TwiMaster, uint8_t Addr = 0x50, uint8_t PageSize = 32,
           uint8_t AddrBytes = (PageSize < 32 ? 1 : 2)>
  struct AT24C {
    static_assert(oneBus::is_twi_master<TwiMaster>::value,
      "TwiMaster must satisfy oneBus::is_twi_master — see <oneBus/twiMaster.h>");
    static_assert(AddrBytes == 1 || AddrBytes == 2, "AT24C: one or two word-address bytes");
    static void begin() { TwiMaster::begin(); }

    // Sequential read — chunked to 32 bytes per request (AVR Wire buffer limit)
    static void read(uint16_t addr, uint8_t* buf, uint16_t len) {
      constexpr uint8_t CHUNK = 32;
      while (len > 0) {
        uint8_t n = (len > CHUNK) ? CHUNK : uint8_t(len);
        _address(addr);
        TwiMaster::end_write();
        TwiMaster::request_from(_device(addr), n);
        for (uint8_t i = 0; i < n; i++) *buf++ = TwiMaster::read_byte();
        addr += n; len -= n;
      }
    }

    // Page-aligned write — respects page boundary and the master's buffer, 5 ms write cycle per transaction
    static void write(uint16_t addr, const uint8_t* buf, uint16_t len) {
      constexpr uint16_t kMax = oneBus::max_write<TwiMaster>::value - AddrBytes;
      while (len > 0) {
        uint8_t pageOff = uint8_t(addr & (PageSize - 1));
        uint8_t n = PageSize - pageOff;
        if (uint16_t(n) > len) n = uint8_t(len);
        if (uint16_t(n) > kMax) n = uint8_t(kMax);
        _address(addr);
        for (uint8_t i = 0; i < n; i++) TwiMaster::write_byte(*buf++);
        TwiMaster::end_write();
        hw::delay_ms(5);
        addr += n; len -= n;
      }
    }

  private:
    static uint8_t _device(uint16_t addr) {
      if constexpr (AddrBytes == 1) return uint8_t(Addr | ((addr >> 8) & 0x07));
      else return Addr;
    }
    // START + SLA+W + word address; the transaction is left open
    static void _address(uint16_t addr) {
      TwiMaster::begin_write(_device(addr));
      if constexpr (AddrBytes == 2) TwiMaster::write_byte(uint8_t(addr >> 8));
      TwiMaster::write_byte(uint8_t(addr));
    }
  };

} // oneIO::eeprom

#ifdef ARDUINO
#include <oneBus/arduinoI2C.h>
namespace oneIO::eeprom {

  template<TwoWire& wire, int sda = -1, int scl = -1,
           uint8_t Addr = 0x50, uint8_t PageSize = 32>
  using AT24CWire = AT24C<oneBus::ArduinoWire<wire, sda, scl>, Addr, PageSize>;

} // oneIO::eeprom
#endif
