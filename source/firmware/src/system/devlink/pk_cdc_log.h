#pragma once
#include <Arduino.h>
#include <atomic>
// Pulse owns CDC framing while its existing PCMonitor screen is open.
// Drop diagnostic prints in that scope; preserve the original bytes elsewhere.
bool pk_dev_pulse_active();
class PkCdcLog final : public Print {
public:
 using Print::write;
 size_t write(uint8_t value) override {
  if(pk_dev_pulse_active()){dropped_.fetch_add(1,std::memory_order_relaxed);return 1;}
  return Serial.write(value);
 }
 size_t write(const uint8_t* bytes,size_t count) override {
  if(pk_dev_pulse_active()){dropped_.fetch_add(uint32_t(count),std::memory_order_relaxed);return count;}
  return Serial.write(bytes,count);
 }
 uint32_t dropped() const {return dropped_.load(std::memory_order_relaxed);}
private:
 std::atomic<uint32_t> dropped_{0};
};
inline PkCdcLog& pk_cdc_log(){static PkCdcLog logger;return logger;}
