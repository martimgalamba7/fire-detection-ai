#include "CameraSerial.h"
#include "wiring_private.h"   // pinPeripheral()

// Uart(sercom, rxPin, txPin, rxPad, txPad)
Uart CameraSerial(&sercom3, CAMERA_RX_PIN, CAMERA_TX_PIN, SERCOM_RX_PAD_3, UART_TX_PAD_2);

void cameraSerialBegin(unsigned long baud) {
  CameraSerial.begin(baud);
  // PA20/PA21 reach SERCOM3 through the "alternate" pin function.
  // Must be set after begin(), which resets the pin mode.
  pinPeripheral(CAMERA_TX_PIN, PIO_SERCOM_ALT);
  pinPeripheral(CAMERA_RX_PIN, PIO_SERCOM_ALT);
}

// Interrupt handler: passes received bytes to the Uart object.
void SERCOM3_Handler() {
  CameraSerial.IrqHandler();
}
