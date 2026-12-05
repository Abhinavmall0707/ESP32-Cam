# ESP32-CAM Web Camera

A standalone wireless camera built around the **AI Thinker ESP32-CAM (OV2640)**.

The ESP32-CAM runs its own Wi-Fi access point and hosts the dashboard directly. No router, internet connection, cloud service or external server is required.

![ESP32-CAM Dashboard](assets/dashboard.png)

## About

This project extends the standard ESP32 CameraWebServer example with a redesigned dashboard and an enhanced web interface.

The dashboard brings camera settings, image adjustments, presets, photo capture, browser-based video recording and device diagnostics together in one place. It also provides live performance information, including FPS, response time and memory usage.

![dashboard_bottom_page](assets/dashboard_bottom_page.png)

## Hardware

Developed for the **AI Thinker ESP32-CAM with OV2640**.

## Configuration

Wi-Fi access point settings are available in `wifi_manager.h`:

- `AP_SSID` — network name
- `AP_PASSWORD` — network password
- `AP_CHANNEL` — Wi-Fi channel
- `AP_MAX_CLIENTS` — maximum connected devices

Change the default password before deploying the firmware.

Once powered on, connect to the ESP32-CAM's Wi-Fi network and open:

`http://192.168.4.1`

Some devices may open the dashboard automatically through captive portal detection.

## Dashboard development

The dashboard source is maintained in `tools/dashboard_source.html` and embedded into the firmware through `dashboard_html.h`.

After modifying the HTML, CSS or JavaScript, regenerate the embedded header:

```bash
python3 tools/embed_dashboard.py
```

Then compile and upload the firmware.

## Project structure

```text
ESP32-Cam/
├── esp32-cam.ino
├── camera_pins.h
├── camera_manager.cpp
├── camera_manager.h
├── web_server.cpp
├── web_server.h
├── stream_server.cpp
├── stream_server.h
├── wifi_manager.cpp
├── wifi_manager.h
├── dashboard_html.h
└── tools/
    ├── dashboard_source.html
    └── embed_dashboard.py
```

## Status

Compiled successfully using **Arduino-ESP32 core 3.3.0** and tested on physical AI Thinker ESP32-CAM hardware.

Wi-Fi access point operation, dashboard access, live streaming, FPS and response-time reporting, and device statistics have been verified.

Additional camera controls, photo capture, recording, flash operation and extended stability still require further hardware testing.

## License

See [LICENSE](LICENSE) for licensing information.
