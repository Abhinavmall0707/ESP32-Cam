// stream_server.h - MJPEG stream on port 81, one viewer at a time.
#pragma once
#include <Arduino.h>

namespace LiveStream {
bool begin();
bool active();          // a viewer is connected right now
uint32_t frames();      // frames sent since boot (real counter)
}
