#pragma once
#include <oneIO/display/ssd1306.h>
#include <oneIO/display/arduinoWire.h>  // ArduinoWire<wire, sda, scl> — inside #ifdef ARDUINO
#include <oneBus/twiMaster.h>

namespace oneIO::display {

  /// @brief I2C transport for SSD1306; Addr 0x3C (default) or 0x3D depending on SA0 pin
  template<typename TwiMaster, uint8_t Addr = 0x3C>
  struct I2cSsd1306Transport {
    static_assert(oneBus::is_twi_master<TwiMaster>::value,
      "TwiMaster must satisfy oneBus::is_twi_master — see <oneBus/twiMaster.h>");
    static void begin() { TwiMaster::begin(); }

    static void cmd(uint8_t c) {
      TwiMaster::begin_write(Addr);
      TwiMaster::write_byte(0x00);  // control: command stream
      TwiMaster::write_byte(c);
      TwiMaster::end_write();
    }

    // data bytes per transaction: the master's buffer less the control byte
    static constexpr uint16_t kMaxData = oneBus::max_write<TwiMaster>::value - 1;

    static void data(const uint8_t* buf, uint8_t len) {
      while (len) {
        uint8_t n = (len > kMaxData) ? uint8_t(kMaxData) : len;
        len -= n;
        TwiMaster::begin_write(Addr);
        TwiMaster::write_byte(0x40);  // control: data stream
        while (n--) TwiMaster::write_byte(*buf++);
        TwiMaster::end_write();
      }
    }

    // Chunked fill — at most 32 bytes per I2C transaction
    static void fill(uint8_t b, uint16_t count) {
      constexpr uint8_t CHUNK = kMaxData < 32 ? uint8_t(kMaxData) : 32;
      while (count > 0) {
        uint8_t n = (count > CHUNK) ? CHUNK : (uint8_t)count;
        TwiMaster::begin_write(Addr);
        TwiMaster::write_byte(0x40);
        for (uint8_t i = 0; i < n; i++) TwiMaster::write_byte(b);
        TwiMaster::end_write();
        count -= n;
      }
    }
  };

  // Ready-to-use I2C OLED aliases.
  // Width×Height: 128×64 (default) or 128×32.
  template<typename TwiMaster, uint8_t Addr = 0x3C,
           uint8_t Width = 128, uint8_t Height = 64>
  using I2cOled = hapi::APIOf<OledDef,
    Ssd1306<I2cSsd1306Transport<TwiMaster, Addr>, Width, Height>>;

  template<typename TwiMaster, uint8_t Addr = 0x3C>
  using I2cOled32 = I2cOled<TwiMaster, Addr, 128, 32>;

#ifdef ARDUINO
  // Convenience aliases for the common Arduino Wire case.
  // I2cOledWire<Wire, sda, scl> — single include, no separate ArduinoWire<> typedef needed.
  template<TwoWire& wire, int sda = -1, int scl = -1,
           uint8_t Addr = 0x3C, uint8_t Width = 128, uint8_t Height = 64>
  using I2cOledWire = I2cOled<oneBus::ArduinoWire<wire, sda, scl>, Addr, Width, Height>;

  template<TwoWire& wire, int sda = -1, int scl = -1, uint8_t Addr = 0x3C>
  using I2cOledWire32 = I2cOledWire<wire, sda, scl, Addr, 128, 32>;
#endif

} // oneIO::display
