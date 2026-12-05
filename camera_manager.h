// camera_manager.h - camera init, safe access, setting dispatcher, flash LED.
#pragma once
#include <Arduino.h>
#include "esp_camera.h"

// Highest flash duty (0-255) the firmware will ever drive. The dashboard slider
// and flash toggle use the same value (reported as "led_max" in /status).
#define FLASH_MAX_DUTY 160

namespace Cam {

enum class Result : uint8_t {
  Ok,
  NotReady,     // camera failed to initialise
  UnknownVar,   // no such control
  BadValue,     // value missing, not a number, or out of range
  Unsupported,  // control exists but this sensor / memory setup cannot do it
  Busy          // could not get exclusive access in time
};

// Initialise the camera. Safe to call again after a failure. Returns true if ready.
bool begin();
bool ready();
esp_err_t lastError();       // result of the last esp_camera_init()
bool hasPsram();             // PSRAM detected at boot
int  xclkMHz();              // current camera clock, MHz

// Exclusive access. Anything that touches the sensor or grabs a frame holds this.
// The stream holds it for one frame at a time, so other users slip in between frames.
bool lock(uint32_t timeoutMs);
void unlock();

// Validated dispatcher for GET /control?var=...&val=...
Result setControl(const char* name, long value);
// GET /xclk. Caller must make sure no stream is running.
Result setXclk(int mhz);

// Flash LED (GPIO 4, PWM)
void    flashBegin();
uint8_t flashDuty();

const char* resultText(Result r);

}  // namespace Cam
