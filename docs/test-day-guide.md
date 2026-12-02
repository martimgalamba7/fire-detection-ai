# Test-day guide: AI part on the real hardware

This guide is everything needed to run and test the AI part (ESP32-CAM classifier + MKR fusion logic) on the
prototype. Work through the steps in order: each step checks one part before the next one is added.
If a step fails, stop there, check [Troubleshooting](#7-troubleshooting) and send the serial output to Martim.

**Time needed:** about 2 hours (setup 30 min, camera 30 min, link + fusion 45 min, logging 15 min).

| Step | What | Pass when |
|------|------|-----------|
| 1 | Install the software | Both sketches compile |
| 2 | Flash the camera | `READY*4B` on the serial monitor |
| 3 | Test the model | `RESULT,...` lines with sensible labels |
| 4 | Wire camera ↔ MKR | `p` gives a `PONG` |
| 5 | Test the fusion logic | Scenarios A–F give the expected state |
| 6 | Record the results | Logs and the results table sent to Martim |

---

## 0. What to bring

| Item | Notes |
|------|-------|
| ESP32-CAM (AI-Thinker, OV2640) | with the camera ribbon cable seated |
| USB-serial adapter (CP2104 or similar) + 4 jumper wires | to program the ESP32-CAM, which has no USB port |
| 1 extra jumper wire | for IO0 → GND (download mode) |
| Arduino MKR WAN 1300 + micro-USB **data** cable | |
| 3 jumper wires | camera ↔ MKR link (TX, RX, GND) |
| Stable 5 V supply (≥ 500 mA) | for the ESP32-CAM when it is connected to the MKR |
| Laptop | macOS, Windows or Linux |
| Test material | a phone/laptop with a wildfire video, incense or a candle (outdoors, water nearby) |

---

## 1. Install the software (once)

### 1.1 Get the repository

```bash
git clone https://github.com/martimgalamba7/fire-detection-ai.git
cd fire-detection-ai
```

All commands below are run from this folder.

### 1.2 Arduino toolchain

Install [arduino-cli](https://arduino.github.io/arduino-cli/latest/installation/) (macOS: `brew install arduino-cli`).
Then:

```bash
arduino-cli config init --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32 arduino:samd
arduino-cli config set library.enable_unsafe_install true
arduino-cli lib install --zip-path models/ei_arduino_library_v2.zip
```

Tested with esp32 core 3.3.12 and SAMD core 1.8.14.

> **Arduino IDE instead of the CLI?** Install the same two board packages in the Boards Manager, add the zip with
> *Sketch → Include Library → Add .ZIP Library*, and copy the folder `firmware/mkr_fusion` into
> `Documents/Arduino/libraries/` (rename it to `FireFusion`). For the camera select the board
> **AI Thinker ESP32-CAM**; for the MKR select **Arduino MKR WAN 1300**.

### 1.3 Check that everything compiles

```bash
arduino-cli compile --fqbn esp32:esp32:esp32cam firmware/esp32cam_inference
arduino-cli compile --fqbn arduino:samd:mkrwan1300 --library firmware/mkr_fusion firmware/mkr_fusion/examples/fusion_demo
```

Expected: `Sketch uses ... (41%)` for the camera and `(13%)` for the MKR. The first camera build takes several
minutes because of the model library.

---

## 2. Flash the camera

### 2.1 Connect the USB-serial adapter

| USB-serial adapter | ESP32-CAM |
|--------------------|-----------|
| 5V  | 5V  |
| GND | GND |
| TXD | U0R |
| RXD | U0T |

Plus one jumper **IO0 → GND** (puts the board in download mode).

Find the port with `arduino-cli board list` (macOS: `/dev/cu.usbserial-…` or `/dev/cu.SLAB_USBtoUART`;
Windows: `COM3`, `COM4`, …). It is written `<cam-port>` below.

### 2.2 Upload

1. IO0 jumper fitted → unplug and replug the USB adapter.
2. Upload:

   ```bash
   arduino-cli upload --fqbn esp32:esp32:esp32cam -p <cam-port> firmware/esp32cam_inference
   ```

3. **Remove the IO0 jumper**, unplug and replug again. The new firmware now runs.

### 2.3 Check the boot

```bash
arduino-cli monitor -p <cam-port> -c baudrate=115200
```

(Arduino IDE: Serial Monitor, 115200 baud, line ending **Newline**.)
Press the RST button on the ESP32-CAM if nothing appears. Expected:

```
[dbg] model: Edge Impulse
READY*4B
```

`ERROR,camera_init*..` means the camera did not start: reseat the ribbon cable (power off first).

---

## 3. Test the model on the camera

In the same serial monitor, type `CAPTURE` and press Enter. Expected (numbers will differ):

```
[dbg] frame 1: fire=0.02 smoke=0.10 normal=0.88
[dbg] frame 2: fire=0.03 smoke=0.08 normal=0.89
[dbg] frame 3: fire=0.02 smoke=0.11 normal=0.87
RESULT,normal,0.88,3/3*07
[dbg] capture took 1234 ms
```

How to read it:

* `RESULT,<label>,<confidence>,<k>/<n>`: the label after voting, its average score (0–1) and how many of the
  3 frames agreed. The camera only says `smoke`/`fire` when at least 2 of 3 frames score ≥ 0.70.
* `*07` is a checksum (anti-corruption); ignore it when reading.
* `capture took` is the total time for 3 frames. **Write it down** (requirement NFR02).

Run `CAPTURE` about 5 times for each case and fill in the table in [step 6](#6-record-the-results):

| Point the camera at | Expected |
|---------------------|----------|
| A wall, the room, trees, the sky | `normal` |
| A wildfire video full-screen on a phone or laptop (~30 cm away) | `fire` or `smoke` |
| Incense, candle or lighter flame (outdoors / by an open window, water nearby) | `smoke` or `fire` |
| Steam from a kettle, or a vape cloud | ideally `normal` (hard case) |

Notes:

* The model was trained on public photos, not on images from this camera yet, so some mistakes are expected.
  That is what this test is for; just record them.
* The model looks at the **centre square** of the image. Keep the object in the middle.
* Typing `PING` gives `PONG*16` (link check).

**Optional, test without the model:** set `USE_MOCK_MODEL 1` in `firmware/esp32cam_inference/config.h` and
re-upload. The camera then returns fake results (smoke, fire, normal, borderline in turn). Useful to test the link
in step 4–5 if the real model gives problems. Set it back to `0` afterwards.

---

## 4. Wire the camera to the MKR

**Power everything off first.** Leave the USB-serial adapter connected to the camera if you want to keep seeing its
debug output (it uses different pins).

| ESP32-CAM | → / ← | MKR WAN 1300 |
|-----------|:-----:|--------------|
| GPIO14 (camera TX) | → | **D3** (MKR RX) |
| GPIO13 (camera RX) | ← | **D2** (MKR TX) |
| GND | — | GND (**common ground is mandatory**) |

* Both boards are 3.3 V: no level shifter needed.
* Power the ESP32-CAM from the 5 V supply (or the USB-serial adapter), **not** from the MKR 5V pin.
* GPIO13/GPIO14 are the pins labelled 13 and 14 on the ESP32-CAM (next to the microSD slot side).

> **D2/D3 already used by the sensor wiring?** Use **D6 (TX) / D7 (RX)** instead. That needs a 4-line change in
> `firmware/mkr_fusion/src/CameraSerial.h/.cpp` (pins 2/3 → 6/7, `sercom0` → `sercom3`,
> `SERCOM0_Handler` → `SERCOM3_Handler`, `PIO_SERCOM` → `PIO_SERCOM_ALT`). Ask Martim, or see the comment in
> `CameraSerial.h`. Do **not** use D0/D1 (D0 = flame sensor), D4/D5 (LoRa module), D8–D14 (SPI, I2C, Serial1).

### 4.1 Flash the MKR

Connect the MKR with USB (no jumper needed). Find its port with `arduino-cli board list` (`<mkr-port>`):

```bash
arduino-cli upload --fqbn arduino:samd:mkrwan1300 -p <mkr-port> --library firmware/mkr_fusion firmware/mkr_fusion/examples/fusion_demo
```

If the upload fails: **double-tap** the MKR reset button (LED pulses), run `arduino-cli board list` again (the port
can change) and retry.

### 4.2 Check the link

```bash
arduino-cli monitor -p <mkr-port> -c baudrate=115200
```

Expected: `fusion_demo ready: g=gas, f=flame, p=ping`. Now type `p` + Enter:

* `PONG: camera link OK` → the link works in both directions. Go to step 5.
* `no PONG: check TX/RX wiring and common GND` → see [Troubleshooting](#7-troubleshooting).

---

## 5. Test the fusion logic

The `fusion_demo` sketch simulates the sensors with keys (type the key + Enter):

| Key | Does |
|-----|------|
| `g` | toggle simulated **gas anomaly** (this is what wakes the camera) |
| `f` | toggle simulated **flame sensor** |
| `p` | ping the camera |

Every state change prints a log line and the LoRa message the node would send:

```
FUSION,<ms>,<event>,<state>,<reason>,<camera label>,<confidence>,<votes>,<gas>,<flame>
LORA,<12 bytes in hex>
```

Run these scenarios (wait for `ALARM` to clear between tests: turn gas and flame off and wait 60 s, the log shows
`CLEARED`):

| # | Do | Camera points at | Expected |
|---|----|------------------|----------|
| A | `g` | fire video | `TRIGGER`, then `ALARM` reason `CAMERA` |
| B | `f`, then `g` | wall | `ALARM` reason `FLAME` (night case) |
| C | `g` | wall | `SUSPECT`; 30 s later the camera is asked again |
| D | after C, leave gas on | wall | after 30 s: `ALARM` reason `GAS_PERSIST` |
| E | after C, press `g` again (gas off) within 30 s | wall | at the 30 s re-check: `CLEARED` → back to `IDLE` |
| F | unplug the camera's TX wire, `g` | – | after 15 s camera `timeout`, then `SUSPECT` (node never hangs) |

The decision rule in one sentence: **gas wakes the camera; camera smoke/fire or the flame sensor gives an
immediate alarm; otherwise wait 30 s and alarm only if the gas is still there.**

---

## 6. Record the results

Save the MKR output of the session to a file (one file per test run):

```bash
mkdir -p logs
arduino-cli monitor -p <mkr-port> -c baudrate=115200 | tee logs/test-day-1.txt
```

Fill in this table and send it with the log files to Martim:

| Measurement | Value |
|-------------|-------|
| `capture took` (ms), average of 5 | |
| Normal scene: results out of 5 (normal / smoke / fire) | |
| Fire video: results out of 5 | |
| Real smoke (incense/candle): results out of 5 | |
| Steam / vape: results out of 5 | |
| Fusion scenarios A–F: pass / fail each | |
| Current during `CAPTURE` (mA, multimeter in the 5 V line, if possible) | |
| Anything unexpected (copy the serial lines) | |

Photos of the wiring help when debugging remotely.

---

## 7. Troubleshooting

| Symptom | Cause | Fix |
|---------|-------|-----|
| `Failed to connect to ESP32` | not in download mode | IO0 → GND, replug, **then** upload |
| No output after upload | IO0 jumper still on | remove jumper, replug / press RST |
| `Brownout detector was triggered` | not enough power | better USB cable, or the 5 V supply |
| `ERROR,camera_init` | ribbon cable loose | power off, reseat the cable, close the latch |
| Garbage characters | wrong baud | 115200 everywhere |
| Typing `CAPTURE` does nothing | no line ending | set the monitor to **Newline** |
| MKR: camera always `timeout` | TX/RX not crossed or no common GND | GPIO14 → D3, D2 → GPIO13, GND–GND |
| MKR: `bad_checksum` | noisy wires | shorter wires, common GND |
| MKR upload fails | port changed after reset | double-tap reset, `board list`, retry |
| Compile error `multiple definition of SERCOM0_Handler` | another library uses SERCOM0 | switch to D6/D7 (see step 4) |
| Compile error `..._inferencing.h: No such file` | model library not installed | step 1.2, `lib install --zip-path …` |
| Camera labels everything `normal` | lighting / domain gap | hold the subject in the centre, closer; note it in the table |

## 8. Where the settings are

| Setting | File | Default |
|---------|------|---------|
| Frames per capture, votes needed, threshold | `firmware/esp32cam_inference/config.h` | 3, 2, 0.70 |
| Camera UART pins | `config.h` (camera) / `CameraSerial.h` (MKR) | GPIO13/14, D2/D3 |
| Re-check delay, alarm clear time, gas-persist escalation | `firmware/mkr_fusion/src/FireFusion.h` | 30 s, 60 s, on |
| Camera timeout | `fusion_demo.ino` | 15 s |

More detail: [hardware-setup.md](hardware-setup.md) · [uart-protocol.md](uart-protocol.md) ·
[AI design document](AI-Design-Document.pdf).
