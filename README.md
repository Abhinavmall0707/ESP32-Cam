# ESP32-CAM Web Camera

A standalone wireless camera for the **AI Thinker ESP32-CAM (OV2640)**. The board creates its own Wi-Fi network and serves a web dashboard where you can watch live video, adjust camera settings, take photos and record video, all from your phone or computer.

No router, no internet, no cloud account and no extra computer. Everything runs on the ESP32-CAM itself.

![ESP32-CAM Dashboard](assets/dashboard.png)

> **Honest note up front:** this is a hobby/student project built with AI assistance and tested on one real board. The core parts work, but some features are still untested on hardware. Thank You.

---

## About

This project extends the standard ESP32 CameraWebServer example with a redesigned dashboard and an enhanced web interface. It brings camera settings, image adjustments, presets, photo capture, browser-based video recording and device diagnostics together in one place, along with live performance information such as FPS, response time and memory usage.

![Dashboard, lower section](assets/dashboard_bottom_page.png)

---

## What you get

**Live view**
- Live MJPEG video stream
- Frames per second, response time, resolution and connection status
- Fullscreen mode and a thirds grid overlay

**Camera controls**
- Resolution, JPEG quality, brightness, contrast, saturation
- Mirror, flip, white balance, image effects
- Exposure and gain controls, plus advanced sensor options
- Five presets (Balanced, Outdoor, Low light, Fast & light, Sharpest) and one custom preset you can save

**Photos and video**
- Take a JPEG photo (saved to your device, with a thumbnail strip of recent shots)
- Record the live view as a WebM video (recorded in your browser, not on the ESP32)

**Device info**
- Sensor, PSRAM, free memory, connected Wi-Fi clients, uptime and stream state, all read from the board

**Extras**
- Flash LED control
- Light and dark theme
- Keyboard shortcuts
- Automatic stream reconnect

---

## What you need

| Item | Notes |
|---|---|
| AI Thinker ESP32-CAM with OV2640 | Other ESP32 camera boards use different pins and are not supported as-is |
| USB-to-serial (FTDI) adapter | The board has no USB port of its own |
| Jumper wires | 5 wires, one of them for GPIO 0 |
| Stable 5 V power | A weak USB port or thin cable is the #1 cause of problems |
| Arduino IDE 2.x | Free from arduino.cc |

---

## Quick start

1. Install the **esp32 by Espressif Systems** board package, version **3.3.0**.
2. Download this repository and open `esp32-cam/esp32-cam.ino` in Arduino IDE.
3. Choose **Tools → Board → esp32 → AI Thinker ESP32-CAM**.
4. Open `wifi_manager.h` and **change the Wi-Fi password**.
5. Wire up the FTDI adapter, put the board in upload mode, and click **Upload**.
6. Remove the GPIO 0 jumper and press RESET.
7. On your phone, join the Wi-Fi network **ESP32-Cam**, then open **http://192.168.4.1**.

The step-by-step version is below.

---

## Step-by-step setup

### 1. Install the ESP32 board package

1. In Arduino IDE open **File → Preferences** (or **Settings**).
2. In *Additional boards manager URLs* add:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Open **Tools → Board → Boards Manager**, search for `esp32`, and install **esp32 by Espressif Systems** version **3.3.0**.

Version 3.3.0 is the one this firmware was built and tested with. Other versions may work but haven't been checked. (The code includes a safety check that fails the build if the resolution numbering changes in a different version.)

No extra libraries are needed. Everything used comes with the ESP32 package.

### 2. Get the code

1. Click the green **Code** button on this page, then **Download ZIP**, and extract it.
2. Open the **`esp32-cam`** folder inside it and double-click `esp32-cam.ino`.

> Arduino needs the folder name to match the sketch name. If Arduino asks to move the sketch into a new folder, say yes, or rename the folder to `esp32-cam`.

### 3. Select the board

**Tools → Board → esp32 → AI Thinker ESP32-CAM**

This board entry already enables the PSRAM. Leave the other options on their defaults.

### 4. Configure Wi-Fi

Open `wifi_manager.h`:

| Setting | What it does |
|---|---|
| `AP_SSID` | Wi-Fi name (default `ESP32-Cam`) |
| `AP_PASSWORD` | Password, 8 to 63 characters |
| `AP_CHANNEL` | Wi-Fi channel, 1 to 13 |
| `AP_MAX_CLIENTS` | How many devices can join (default 4) |

The default password is public because it's in this repository. **Change it before you use the camera anywhere real.**

### 5. Wire the FTDI adapter

| FTDI adapter | ESP32-CAM |
|---|---|
| 5V | 5V |
| GND | GND |
| TX | U0R |
| RX | U0T |
| *(upload only)* GND | **GPIO 0** |

Make sure the adapter is set to **5 V** (not 3.3 V) if it has a voltage jumper, and that the grounds are shared.

### 6. Upload

1. Connect GPIO 0 to GND with a jumper.
2. Press the RESET button on the ESP32-CAM.
3. Choose your port under **Tools → Port**, then click **Upload**.
4. When it finishes, **remove the GPIO 0 jumper** and press RESET again.

To check it's alive, open **Tools → Serial Monitor** at **115200 baud**. You should see lines like:

```
[cam] ready, PID 0x26, PSRAM yes
[wifi] AP "ESP32-Cam" up, http://192.168.4.1
[web] dashboard on :80
[stream] listening on :81/stream
```

### 7. Connect and use it

1. Join the Wi-Fi network **ESP32-Cam** with your phone or computer.
2. Some devices open the dashboard automatically through captive portal detection. If you get a "sign in to network" prompt, tap it. Otherwise open a browser and go to **http://192.168.4.1**.
3. Press **Start stream**.

Your device may warn that the network has no internet. That's expected, the camera is its own isolated network.

If the page opens in a small pop-up "sign-in" window and recording doesn't work there, open the address in a normal browser (Chrome, Firefox, Safari).

---

## Using the dashboard

**Keyboard shortcuts**

| Key | Action |
|---|---|
| `Space` | Start / stop stream |
| `P` | Take a photo |
| `R` | Start recording |
| `S` | Stop recording |
| `F` | Fullscreen |
| `G` | Grid overlay |

Double-clicking the video also toggles fullscreen.

**Tips**
- For smooth video use **SVGA (800×600) or lower**. UXGA works for sharp stills but the frame rate drops a lot.
- **Low light** raises brightness and gain, which gives a brighter but noisier picture.
- Changing the **camera clock** (Advanced settings) is blocked while streaming. Stop the stream first.
- Your custom preset and theme are saved in your browser, not on the camera.

---

## Known limitations

- **One viewer at a time.** Several devices can join the Wi-Fi, but only one can watch the stream. A second viewer waits until the first leaves.
- **Captive portal is best effort.** Some phones open the dashboard automatically, some don't. The address `http://192.168.4.1` always works. Some Android phones disconnect from Wi-Fi networks with no internet, so you may need to tell your phone to stay connected.
- **HTTP only.** There are no certificates on the board, so no HTTPS.
- **No password on the dashboard itself.** Anyone who can join the Wi-Fi can use the camera. The Wi-Fi password is the only protection.
- **Resolution and speed.** HD and UXGA need PSRAM and run at low frame rates.
- **Recording is done by your browser**, not the ESP32, so it needs a browser that supports it. Small in-app browsers often don't.
- **Power.** Brownouts and random resets are common with weak USB power. The firmware deliberately does not hide the brownout warning, because it tells you something real.

---

## Troubleshooting

| Problem | Try this |
|---|---|
| Upload fails or hangs on "Connecting..." | GPIO 0 must be connected to GND, then press RESET just before uploading. Check TX/RX aren't swapped |
| Wi-Fi network doesn't appear | Check power, remove the GPIO 0 jumper, press RESET |
| Serial shows `Brownout detector was triggered` | Use a better 5 V supply and a short cable |
| Serial shows camera init error (`0x105`, `0x106`...) | Re-seat the camera ribbon cable (lift the latch, push in fully, close it), then check power |
| Serial says `PSRAM NO` | Wrong board selected. Choose **AI Thinker ESP32-CAM** |
| Dashboard doesn't open | Open `http://192.168.4.1` manually and make sure you're on the camera's Wi-Fi |
| Stream won't start | Close other tabs or devices watching the stream, then reload |
| HD / UXGA greyed out | The board isn't detecting PSRAM |
| Recording doesn't work | Use a full browser, not a pop-up sign-in window |

---

## Project structure

```text
ESP32-Cam/
├── assets/
│   ├── dashboard.png
│   └── dashboard_bottom_page.png
└── esp32-cam/
    ├── esp32-cam.ino          startup and retry logic
    ├── camera_pins.h          AI Thinker pin map
    ├── camera_manager.cpp/.h  camera init, validated settings, flash LED
    ├── web_server.cpp/.h      dashboard, /status, /control, /capture, /xclk
    ├── stream_server.cpp/.h   MJPEG stream on port 81
    ├── wifi_manager.cpp/.h    access point and captive DNS
    ├── dashboard_html.h       the dashboard, embedded (generated, don't edit)
    └── tools/
        ├── dashboard_source.html   edit the dashboard here
        └── embed_dashboard.py      regenerates dashboard_html.h
```

### Changing the dashboard

The dashboard source lives in `tools/dashboard_source.html` and is embedded into the firmware through `dashboard_html.h`. After editing the HTML, CSS or JavaScript, run this from the `esp32-cam` folder:

```bash
python3 tools/embed_dashboard.py
```

Then recompile and upload. Never edit `dashboard_html.h` by hand, it gets overwritten.

---

## API

| Request | What it does |
|---|---|
| `GET /` | The dashboard |
| `GET /status` | JSON with camera settings and device info |
| `GET /control?var=brightness&val=1` | Change one setting |
| `GET /capture` | One JPEG photo |
| `GET /xclk?xclk=20` | Camera clock, 10 to 20 MHz (refused while streaming) |
| `GET http://192.168.4.1:81/stream` | MJPEG stream |

`/control` answers `200` on success, `400` for a bad or out-of-range value, `404` for an unknown setting, `501` if the sensor can't do it, and `503` if the camera isn't ready or is busy. If the camera fails to start, `/status` leaves the sensor fields out instead of making them up.

---

## About the author

I'm a student and this is a hobby project. I wrote the original dashboard design and used AI tools to help build the firmware, then tested it on my own ESP32-CAM. I'm sharing it because the standard ESP32-CAM example is quite basic and I wanted something nicer to use.

It's a work in progress. Bug reports, test results and suggestions are very welcome. Please open an issue.

**Author:** Abhinav Mall ([@Abhinavmall0707](https://github.com/Abhinavmall0707))

## License

Released under the [MIT License](LICENSE).
