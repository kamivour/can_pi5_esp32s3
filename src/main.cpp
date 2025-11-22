// src/main.ino
#include <Arduino.h>
extern "C" {
  #include "driver/twai.h"   // ESP-IDF TWAI (Classical CAN) driver
}

static const int TWAI_TX_GPIO = 4;  // your board: TXD0 pin
static const int TWAI_RX_GPIO = 5;  // your board: RXD0 pin

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n[Arduino+TWAI] Booting...");

  // General (normal mode)
  twai_general_config_t g_config =
      TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)TWAI_TX_GPIO,
                                  (gpio_num_t)TWAI_RX_GPIO,
                                  TWAI_MODE_NORMAL);
  g_config.tx_queue_len = 10;
  g_config.rx_queue_len = 10;

  // 125 kbit/s = safest for short lab wiring
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_125KBITS();

  // Accept all IDs while testing
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  if (twai_driver_install(&g_config, &t_config, &f_config) != ESP_OK) {
    Serial.println("Driver install failed");
    while (true) delay(1000);
  }
  if (twai_start() != ESP_OK) {
    Serial.println("TWAI start failed");
    while (true) delay(1000);
  }
  Serial.printf("TWAI started @125 kbit/s, TX=%d RX=%d\n", TWAI_TX_GPIO, TWAI_RX_GPIO);
}

void loop() {
  // ---- transmit once per second ----
  static uint32_t last_tx = 0;
  if (millis() - last_tx >= 1000) {
    last_tx = millis();

    twai_message_t tx{};
    tx.identifier = 0x123;        // Standard ID
    tx.extd = 0;                   // 11-bit
    tx.rtr = 0;                    // data frame
    tx.ss  = 1;                    // single-shot (no retry without ACK)
    tx.self = 0;                   // no self-reception
    tx.data_length_code = 8;
    for (int i = 0; i < 8; i++) tx.data[i] = i;

    esp_err_t r = twai_transmit(&tx, pdMS_TO_TICKS(100));  // short timeout
    if (r == ESP_OK) {
      Serial.println("TX OK: 0x123 00 01 02 03 04 05 06 07");
    } else {
      Serial.printf("TX failed: %s\n", esp_err_to_name(r));
      // Expect failure until the Pi brings can0 up (no ACK).
    }
  }

  // ---- poll receive (non-blocking) ----
  twai_message_t rx;
  if (twai_receive(&rx, 0) == ESP_OK) {
    if (!rx.rtr) {
      Serial.printf("RX <- ID=0x%03X DLC=%d%s  data:",
                    rx.identifier, rx.data_length_code,
                    rx.extd ? " EXT" : "");
      for (int i = 0; i < rx.data_length_code; i++) {
        Serial.printf(" %02X", rx.data[i]);
      }
      Serial.println();
    } else {
      Serial.printf("RX RTR <- ID=0x%03X%s\n", rx.identifier, rx.extd ? " EXT" : "");
    }
  }

  // tiny yield
  delay(5);
}