#pragma once
namespace esp8266 { namespace polledTimeout { struct oneShotMs { oneShotMs(uint32_t) {} explicit operator bool() { return true; } void reset() {} }; } }
