#pragma once
#include <stdint.h>
namespace pwm {
enum class Output : uint8_t { Backlight, Red, Green, Blue };
bool attach(Output output);
bool writeRaw(Output output, uint8_t duty);
}
