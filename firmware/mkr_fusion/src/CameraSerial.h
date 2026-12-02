// CameraSerial.h - extra hardware UART on the MKR WAN 1300 for the ESP32-CAM.
//
// Serial1 (D13/D14) is used by the MH-Z19 and D2/D3 by the sensor wiring, so we
// create a second UART on SERCOM3 (free on the MKR WAN 1300):
//   D6 (PA20, SERCOM3 PAD2) = TX  -> ESP32-CAM GPIO13
//   D7 (PA21, SERCOM3 PAD3) = RX  <- ESP32-CAM GPIO14
//
// D6 also drives the on-board LED, so the LED glows while the line is idle (high).
// This does not affect the UART. If SERCOM3 is ever used by another library,
// the build fails with "multiple definition of SERCOM3_Handler".
#pragma once
#include <Arduino.h>

#define CAMERA_TX_PIN 6
#define CAMERA_RX_PIN 7

extern Uart CameraSerial;

// Call once in setup(). Starts the UART and routes the pins to SERCOM3.
void cameraSerialBegin(unsigned long baud = 115200);
