#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include "RF24.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Button2.h>
#include "settings.h"

#define FW_VERSION "1.0.0"

// I2C OLED pins
#define SDA_PIN 4
#define SCL_PIN 5

#define SCREEN_ADDRESS 0x3C
#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1

// Navigation buttons
#define PIN_BTN_UP    32
#define PIN_BTN_DOWN  25
#define PIN_BTN_LEFT  33
#define PIN_BTN_RIGHT 15

// HSPI bus (Radio 1)
#define HSPI_SCK_PIN  14
#define HSPI_MISO_PIN 12
#define HSPI_MOSI_PIN 13
#define HSPI_CE_PIN   26
#define HSPI_CSN_PIN  27

// VSPI bus (Radio 2)
#define VSPI_SCK_PIN  18
#define VSPI_MISO_PIN 19
#define VSPI_MOSI_PIN 23
#define VSPI_CE_PIN   22
#define VSPI_CSN_PIN  21

#define RF24_SPI_SPEED_HZ 10000000

extern Adafruit_SSD1306 display;
extern Button2 btn_up;
extern Button2 btn_down;
extern Button2 btn_left;
extern Button2 btn_right;

extern RF24 radio;
extern RF24 radio1;

// Check if the radios are connected
extern bool radio_hspi_ok;
extern bool radio_vspi_ok;

typedef struct {
    bool hspi_connected;
    bool vspi_connected;

    uint8_t packets_sent;
    uint8_t packets_received;
    uint8_t channel;
} rf_loopback_result_t;

typedef enum : uint8_t {
    NRF_PING_NOT_RUN = 0,
    NRF_PING_MISSING_RADIO,
    NRF_PING_NO_ACK,
    NRF_PING_NO_PAYLOAD,
    NRF_PING_BAD_PAYLOAD,
    NRF_PING_OK
} nrf_ping_status_t;

typedef struct {
    nrf_ping_status_t status;
    bool acked;
    bool received;
    bool ok;
    uint16_t sequence;
} nrf_ping_result_t;

// Init the hardware
void initHardware(void);

// Set radios Dwon
void radiosPowerDown(void);

// Clear button Handlers
void clearButtonHandlers(void);

// Set the pollButtons
void pollButtons(void);

// Check if the radios are connected
bool checkRadioConnection(void);



// Hardware functions for jammer esp 
rf_loopback_result_t runRfLoopbackTest(uint8_t num_packets, uint8_t channel);
nrf_ping_result_t runNrfLabPing(void);

// Return Status for PingPong
const char* nrfPingLabel(nrf_ping_status_t status);
