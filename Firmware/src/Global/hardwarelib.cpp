#include "hardwarelib.h"
#include "../App/menus.h"

SPIClass* sp = nullptr;
SPIClass* hp = nullptr;

RF24 radio(HSPI_CE_PIN, HSPI_CSN_PIN, RF24_SPI_SPEED_HZ);
RF24 radio1(VSPI_CE_PIN, VSPI_CSN_PIN, RF24_SPI_SPEED_HZ);

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

Button2 btn_up(PIN_BTN_UP);
Button2 btn_down(PIN_BTN_DOWN);
Button2 btn_left(PIN_BTN_LEFT);
Button2 btn_right(PIN_BTN_RIGHT);

bool display_ok = false;
bool radio_hspi_ok = false;
bool radio_vspi_ok = false;
bool radio_hspi_plus = false;
bool radio_vspi_plus = false;

static void initVSPI(void) {
    sp = new SPIClass(VSPI);
    sp->begin(VSPI_SCK_PIN, VSPI_MISO_PIN, VSPI_MOSI_PIN, VSPI_CSN_PIN);

    if (radio1.begin(sp)) {
        radio_vspi_ok = true;
        radio_vspi_plus = radio1.isPVariant();
        radio1.stopConstCarrier();
        radio1.stopListening();
        radio1.setAutoAck(false);
        radio1.setRetries(0, 0);
        radio1.setDataRate(RF24_2MBPS);
        radio1.setCRCLength(RF24_CRC_DISABLED);
        radio1.powerDown();
        Serial.printf("VSPI NRF24 OK (P-variant: %s)\n", radio_vspi_plus ? "yes" : "no");
    } else {
        radio_vspi_ok = false;
        radio_vspi_plus = false;
        Serial.println("VSPI NRF24 init failed");
    }
}

static void initHSPI(void) {
    hp = new SPIClass(HSPI);
    hp->begin(HSPI_SCK_PIN, HSPI_MISO_PIN, HSPI_MOSI_PIN, HSPI_CSN_PIN);

    if (radio.begin(hp)) {
        radio_hspi_ok = true;
        radio_hspi_plus = radio.isPVariant();
        radio.stopConstCarrier();
        radio.stopListening();
        radio.setAutoAck(false);
        radio.setRetries(0, 0);
        radio.setDataRate(RF24_2MBPS);
        radio.setCRCLength(RF24_CRC_DISABLED);
        radio.powerDown();
        Serial.printf("HSPI NRF24 OK (P-variant: %s)\n", radio_hspi_plus ? "yes" : "no");
    } else {
        radio_hspi_ok = false;
        radio_hspi_plus = false;
        Serial.println("HSPI NRF24 init failed");
    }
}

void radiosPowerDown(void) {
    if (radio_hspi_ok) {
        radio.stopConstCarrier();
        radio.stopListening();
        radio.powerDown();
    }
    if (radio_vspi_ok) {
        radio1.stopConstCarrier();
        radio1.stopListening();
        radio1.powerDown();
    }
}

void clearButtonHandlers(void) {
    btn_up.setReleasedHandler(nullptr);
    btn_down.setReleasedHandler(nullptr);
    btn_left.setReleasedHandler(nullptr);
    btn_right.setReleasedHandler(nullptr);
}

void pollButtons(void) {
    btn_up.loop();
    btn_down.loop();
    btn_left.loop();
    btn_right.loop();
}

void setDisplayContrast(uint8_t contrast) {
    if (!display_ok) {
        return;
    }
    display.ssd1306_command(SSD1306_SETCONTRAST);
    display.ssd1306_command(contrast);
}

rf_loopback_result_t runRfLoopbackTest(uint8_t num_packets, uint8_t channel) {
    rf_loopback_result_t res = {};
    res.channel = (channel <= 125) ? channel : 45;

    res.hspi_connected = radio.isChipConnected();
    res.vspi_connected = radio1.isChipConnected();
    res.hspi_plus = res.hspi_connected ? radio.isPVariant() : false;
    res.vspi_plus = res.vspi_connected ? radio1.isPVariant() : false;

    radio_hspi_ok = res.hspi_connected;
    radio_vspi_ok = res.vspi_connected;
    radio_hspi_plus = res.hspi_plus;
    radio_vspi_plus = res.vspi_plus;

    if (!res.hspi_connected || !res.vspi_connected || num_packets == 0) {
        radiosPowerDown();
        return res;
    }

    const uint8_t test_addr[6] = "TEST1";
    rf24_pa_dbm_e pa = settingsPaLevelEnum(device_settings.rf_pa_level);

    // Configure HSPI as TX (stopConstCarrier powers down, so powerUp must come after)
    radio.stopConstCarrier();
    radio.powerUp();
    delay(2);
    radio.stopListening();
    radio.setChannel(res.channel);
    radio.setPALevel(pa, true);
    radio.setDataRate(RF24_1MBPS);
    radio.setCRCLength(RF24_CRC_16);
    radio.setAutoAck(false);
    radio.setRetries(0, 0);
    radio.setPayloadSize(sizeof(uint32_t));
    radio.openWritingPipe(test_addr);

    // Configure VSPI as RX
    radio1.stopConstCarrier();
    radio1.powerUp();
    delay(2);
    radio1.setChannel(res.channel);
    radio1.setPALevel(pa, true);
    radio1.setDataRate(RF24_1MBPS);
    radio1.setCRCLength(RF24_CRC_16);
    radio1.setAutoAck(false);
    radio1.setPayloadSize(sizeof(uint32_t));
    radio1.openReadingPipe(1, test_addr);
    radio1.flush_rx();
    radio1.startListening();

    delay(5);

    for (uint8_t i = 0; i < num_packets; i++) {
        uint32_t tx_val = 0xA5000000UL | i;
        uint32_t rx_val = 0;
        res.packets_sent++;

        radio.write(&tx_val, sizeof(tx_val));

        unsigned long start_ms = millis();
        while (!radio1.available() && (millis() - start_ms < 15)) {
            delayMicroseconds(200);
        }

        if (radio1.available()) {
            radio1.read(&rx_val, sizeof(rx_val));
            if (rx_val == tx_val) {
                res.packets_received++;
            }
        }
        delay(2);
    }

    radiosPowerDown();
    return res;
}

// ESB lab ping: HSPI (radio) TX -> VSPI (radio1) RX on a shared pipe.
// Portado del nrf_lab_ping() de d3vk0Jammer, reutilizando las radios ya
// inicializadas por initHardware() en lugar de crear instancias nuevas.
static const uint8_t NRF_LAB_PIPE[5] = {0xD3, 0x4B, 0x00, 0x4C, 0xAB};
static uint16_t nrf_ping_seq = 0;

const char* nrfPingLabel(nrf_ping_status_t status) {
    switch (status) {
        case NRF_PING_NOT_RUN: return "sin ejecutar";
        case NRF_PING_MISSING_RADIO: return "falta radio";
        case NRF_PING_NO_ACK: return "sin ACK";
        case NRF_PING_NO_PAYLOAD: return "sin datos RX";
        case NRF_PING_BAD_PAYLOAD: return "datos incorrectos";
        case NRF_PING_OK: return "OK";
    }
    return "desconocido";
}

nrf_ping_result_t runNrfLabPing(void) {
    nrf_ping_result_t res = {};
    res.status = NRF_PING_NOT_RUN;
    res.sequence = ++nrf_ping_seq;

    const bool hp_ok = radio.isChipConnected();
    const bool sp_ok = radio1.isChipConnected();
    radio_hspi_ok = hp_ok;
    radio_vspi_ok = sp_ok;
    if (!hp_ok || !sp_ok) {
        res.status = NRF_PING_MISSING_RADIO;
        radiosPowerDown();
        Serial.println("# nRF ping omitido: falta radio");
        return res;
    }

    const uint8_t ch = 76;

    // HSPI as TX
    radio.stopConstCarrier();
    radio.powerUp();
    delay(2);
    radio.setAutoAck(true);
    radio.setRetries(5, 15);
    radio.setPALevel(RF24_PA_MAX, true);
    radio.setDataRate(RF24_1MBPS);
    radio.setCRCLength(RF24_CRC_16);
    radio.setChannel(ch);
    radio.setPayloadSize(4);
    radio.stopListening();
    radio.openWritingPipe(NRF_LAB_PIPE);

    // VSPI as RX
    radio1.stopConstCarrier();
    radio1.powerUp();
    delay(2);
    radio1.setAutoAck(true);
    radio1.setRetries(5, 15);
    radio1.setPALevel(RF24_PA_MAX, true);
    radio1.setDataRate(RF24_1MBPS);
    radio1.setCRCLength(RF24_CRC_16);
    radio1.setChannel(ch);
    radio1.setPayloadSize(4);
    radio1.openReadingPipe(1, NRF_LAB_PIPE);
    radio1.flush_rx();
    radio1.startListening();
    delay(4);

    uint8_t payload[4] = {0xA5, 0x5A, (uint8_t)(res.sequence >> 8),
                          (uint8_t)res.sequence};
    uint8_t rx[4] = {0, 0, 0, 0};
    const bool acked = radio.write(payload, sizeof(payload));
    res.acked = acked;

    bool got = false;
    const uint32_t t0 = millis();
    while ((millis() - t0) < 25) {
        if (radio1.available()) {
            radio1.read(rx, sizeof(rx));
            res.received = true;
            got = (rx[0] == payload[0] && rx[1] == payload[1] &&
                   rx[2] == payload[2] && rx[3] == payload[3]);
            break;
        }
    }

    radio1.stopListening();
    radio.stopListening();
    radio.flush_tx();
    radio1.flush_rx();

    res.ok = acked && got;
    res.status = !acked ? NRF_PING_NO_ACK
               : !res.received ? NRF_PING_NO_PAYLOAD
               : !got ? NRF_PING_BAD_PAYLOAD
               : NRF_PING_OK;

    Serial.printf("# nRF ping HP->SP %s ack=%d rx=%d datos_ok=%d\n",
                  nrfPingLabel(res.status), acked ? 1 : 0,
                  res.received ? 1 : 0, got ? 1 : 0);
    radiosPowerDown();
    return res;
}

void initHardware(void) {
    Serial.begin(115200);
    settingsLoad();

    Wire.begin(SDA_PIN, SCL_PIN);

    uint8_t screen_addr = SCREEN_ADDRESS;
    for (uint8_t address = 1; address < 127; address++) {
        Wire.beginTransmission(address);
        if (Wire.endTransmission() == 0) {
            Serial.printf("I2C device found at 0x%02X\n", address);
            if (address == 0x3C || address == 0x3D) {
                screen_addr = address;
            }
        }
    }

    display_ok = false;
    for (uint8_t attempt = 0; attempt < 3; attempt++) {
        if (display.begin(SSD1306_SWITCHCAPVCC, screen_addr, false, false)) {
            display_ok = true;
            break;
        }
        Serial.printf("OLED init failed (attempt %u/3)\n", attempt + 1);
        delay(250);
    }

    if (display_ok) {
        setDisplayContrast(settingsContrastByte(device_settings.oled_contrast));
        display.clearDisplay();
        display.display();
    } else {
        Serial.println("Continuing in headless Serial CLI mode");
    }

    btn_up.setID(BUTTON_UP);
    btn_down.setID(BUTTON_DOWN);
    btn_left.setID(BUTTON_LEFT);
    btn_right.setID(BUTTON_RIGHT);

    initVSPI();
    initHSPI();
}
