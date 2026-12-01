#include "cap_detect.h"

#include "core/bus_HAL.h"
#include "modules/lora/LoRaRF.h" // setLoraRadioVariantSX1262
#include "modules/rf/rf_utils.h"   // initCC1101once
#include <Arduino.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <globals.h>

namespace hw {

namespace {

// Cap bus wiring (Cardputer ADV). The SPI lines are shared with the SD card (CS = GPIO12).
constexpr gpio_num_t kPin_SCK = (gpio_num_t)40;
constexpr gpio_num_t kPin_MISO = (gpio_num_t)39;
constexpr gpio_num_t kPin_MOSI = (gpio_num_t)14;
// Cap RF: CC1101 CS=13 / GDO0=5, NRF24 CS=6 / CE=4.
constexpr uint8_t kPin_CC1101_CS = 13;
constexpr uint8_t kPin_CC1101_GDO0 = 5;
constexpr uint8_t kPin_NRF24_CS = 6;
constexpr uint8_t kPin_NRF24_CE = 4;
// M5 Cap LoRa: SX1262 NSS=5 / RST=3 / BUSY=6 / DIO1=4, GPS TX->ESP RX15, GPS RX<-ESP TX13.
constexpr uint8_t kPin_SX_NSS = 5;
constexpr uint8_t kPin_SX_RST = 3;
constexpr uint8_t kPin_SX_BUSY = 6;
constexpr uint8_t kPin_SX_DIO1 = 4;
constexpr uint8_t kPin_GPS_RX = 15;
constexpr uint8_t kPin_GPS_TX = 13;

constexpr uint32_t PROBE_SPI_HZ = 1000000; // conservative: long cap traces, shared with the SD card
constexpr uint32_t SX_BUSY_TIMEOUT_US = 50000;
constexpr uint32_t NMEA_TIMEOUT_MS = 1500;
constexpr uint32_t GDO0_SAMPLE_US = 3000;

ocho::CapResult s_current = {ocho::CapType::None, false, false, false, false};

// Drives a pin as output at `level` without a glitch: the output latch is set (IDF call, no
// Arduino peripheral-manager check) before the pad is switched to output.
void driveOut(uint8_t pin, int level) {
    gpio_set_level((gpio_num_t)pin, level);
    pinMode(pin, OUTPUT);
}

// The SD card is mounted before detection and shares the bus: make sure its CS stays high, and
// return the SPI instance that owns SCK40/MISO39/MOSI14 (sdcardSPI), started if the SD mount
// failed and left it stopped.
SPIClass *probeBus() {
    gpio_num_t sdCs = bruceConfigPins.SDCARD_bus.cs;
    if (sdCs != GPIO_NUM_NC) {
        gpio_set_level(sdCs, 1);
        if (!sdcardMounted) pinMode(sdCs, OUTPUT);
    }
    SPIClass *spi = acquireSPIBus(kPin_SCK, kPin_MISO, kPin_MOSI);
    if (spi && spi->bus() == nullptr) spi->begin(kPin_SCK, kPin_MISO, kPin_MOSI, -1);
    if (spi && spi->bus() == nullptr) return nullptr;
    return spi;
}

const SPISettings kProbeSpi(PROBE_SPI_HZ, MSBFIRST, SPI_MODE0);

// Waits (bounded) for the CC1101 SO line to go low (CHIP_RDYn). MISO (GPIO39) is attached to the
// SPI peripheral through the GPIO matrix with its input enabled (spiAttachMISO -> pinMode INPUT),
// so gpio_get_level() samples the pad. Returns false on timeout; callers continue anyway.
bool waitCc1101SoLow() {
    uint32_t t0 = micros();
    while (gpio_get_level(kPin_MISO)) {
        if (micros() - t0 >= 2000) return false;
    }
    return true;
}

// Manual power-on reset from the CC1101 datasheet (what SmartRC's Reset() does): CS pulse, then
// the SRES strobe once the chip is ready. A warm ESP reset leaves the CC1101 in whatever state the
// previous session left it, which can garble the first status reads.
bool resetCc1101(SPIClass *spi) {
    spi->beginTransaction(kProbeSpi);
    digitalWrite(kPin_CC1101_CS, LOW);
    delayMicroseconds(10);
    digitalWrite(kPin_CC1101_CS, HIGH);
    delayMicroseconds(45);
    digitalWrite(kPin_CC1101_CS, LOW);
    bool rdy1 = waitCc1101SoLow();
    spi->transfer(0x30); // SRES
    bool rdy2 = waitCc1101SoLow();
    digitalWrite(kPin_CC1101_CS, HIGH);
    spi->endTransaction();
    return rdy1 && rdy2;
}

// One CS-low transaction reading the CC1101 VERSION status register (header 0x31 | 0xC0 = 0xF1).
uint8_t readCc1101Version(SPIClass *spi, bool &rdy) {
    spi->beginTransaction(kProbeSpi);
    digitalWrite(kPin_CC1101_CS, LOW);
    rdy = waitCc1101SoLow();
    spi->transfer(0xF1);
    uint8_t version = spi->transfer(0x00);
    digitalWrite(kPin_CC1101_CS, HIGH);
    spi->endTransaction();
    return version;
}

// CC1101 on CS13. Clones report other VERSION values than TI's 0x14/0x04/0x07 (e.g. 0x52), so
// any value other than an idle bus (0x00 / 0xFF) is accepted, provided two separate reads agree.
bool probeCc1101() {
    SPIClass *spi = probeBus();
    if (!spi) return false;
    driveOut(kPin_CC1101_CS, HIGH);
    bool rst = resetCc1101(spi);
    bool rdy1, rdy2;
    uint8_t v1 = readCc1101Version(spi, rdy1);
    delayMicroseconds(10);
    uint8_t v2 = readCc1101Version(spi, rdy2);
    setCapPinsSafe();
    Serial.printf("[cap] cc1101 reset_rdy=%d version=0x%02X/0x%02X rdy=%d/%d\n", rst, v1, v2, rdy1, rdy2);
    return v1 == v2 && v1 != 0x00 && v1 != 0xFF;
}

// NRF24 on CS6 / CE4 (CE held low): write SETUP_AW = 0x03, read it back.
bool probeNrf24() {
    SPIClass *spi = probeBus();
    if (!spi) return false;
    driveOut(kPin_NRF24_CE, LOW);
    driveOut(kPin_NRF24_CS, HIGH);
    spi->beginTransaction(kProbeSpi);
    digitalWrite(kPin_NRF24_CS, LOW);
    spi->transfer(0x20 | 0x03); // W_REGISTER | SETUP_AW
    spi->transfer(0x03);        // 5-byte addresses (reset value)
    digitalWrite(kPin_NRF24_CS, HIGH);
    delayMicroseconds(2);
    digitalWrite(kPin_NRF24_CS, LOW);
    spi->transfer(0x00 | 0x03); // R_REGISTER | SETUP_AW
    uint8_t aw = spi->transfer(0xFF);
    digitalWrite(kPin_NRF24_CS, HIGH);
    spi->endTransaction();
    setCapPinsSafe();
    Serial.printf("[cap] nrf24 setup_aw=0x%02X\n", aw);
    return aw == 0x03;
}

// GPIO5 sampled as input only: a powered CC1101 outputs CLK_XOSC/192 (~135 kHz) on GDO0 by
// default, whereas the SX1262 NSS input just sits on the pull-up.
bool probeGdo0Toggles() {
    int last = gpio_get_level((gpio_num_t)kPin_CC1101_GDO0);
    int edges = 0;
    uint32_t t0 = micros();
    while (micros() - t0 < GDO0_SAMPLE_US) {
        int v = gpio_get_level((gpio_num_t)kPin_CC1101_GDO0);
        if (v != last) {
            last = v;
            edges++;
        }
    }
    setCapPinsSafe();
    Serial.printf("[cap] gpio5 edges=%d\n", edges);
    return edges >= 4;
}

// GPS on the LoRa cap: listen only on RX15 at 115200 for a "$G" NMEA sentence start.
bool probeNmea() {
    Serial2.begin(115200, SERIAL_8N1, kPin_GPS_RX, -1);
    bool found = false;
    bool dollar = false;
    uint32_t t0 = millis();
    while (!found && millis() - t0 < NMEA_TIMEOUT_MS) {
        while (Serial2.available() > 0) {
            int c = Serial2.read();
            if (dollar && c == 'G') {
                found = true;
                break;
            }
            dollar = (c == '$');
        }
        if (!found) delay(5);
    }
    Serial2.end();
    setCapPinsSafe();
    return found;
}

// SX1262 on NSS5: RST pulse on GPIO3, wait BUSY (GPIO6) low <= 50 ms, then GetStatus (0xC0).
// A BUSY line that never drops (pull-up, nothing there) means "not present".
// GPIO5 is the CC1101 GDO0 output on the Cap RF: it stays an input (the pull-up keeps NSS
// deasserted) during the reset pulse and the BUSY wait, and is driven only once BUSY went low.
bool probeSx1262() {
    SPIClass *spi = probeBus();
    if (!spi) return false;
    pinMode(kPin_SX_NSS, INPUT_PULLUP);
    driveOut(kPin_SX_RST, LOW);
    delay(2); // NRESET low >= 100 us
    digitalWrite(kPin_SX_RST, HIGH);
    delayMicroseconds(200);
    uint32_t t0 = micros();
    bool ready = false;
    while (micros() - t0 < SX_BUSY_TIMEOUT_US) {
        if (gpio_get_level((gpio_num_t)kPin_SX_BUSY) == 0) {
            ready = true;
            break;
        }
        delayMicroseconds(50);
    }
    uint8_t status = 0xFF;
    if (ready) {
        driveOut(kPin_SX_NSS, HIGH);
        spi->beginTransaction(kProbeSpi);
        digitalWrite(kPin_SX_NSS, LOW);
        spi->transfer(0xC0); // GetStatus
        status = spi->transfer(0x00);
        digitalWrite(kPin_SX_NSS, HIGH);
        spi->endTransaction();
    }
    setCapPinsSafe(); // RST released by its pull-up: the chip stays out of reset
    Serial.printf("[cap] sx1262 busy_low=%d status=0x%02X\n", ready, status);
    return ready && ((status >> 4) & 0x07) == 0x2; // chip mode STDBY_RC
}

void clearCapGps() {
    if (bruceConfigPins.gps_bus.rx == (gpio_num_t)kPin_GPS_RX &&
        bruceConfigPins.gps_bus.tx == (gpio_num_t)kPin_GPS_TX) {
        bruceConfigPins.gps_bus = {GPIO_NUM_NC, GPIO_NUM_NC};
    }
}

// No CC1101 on the bus: drop it as the RF module (in memory only, the conf file is untouched).
void releaseCc1101() {
    auto &p = bruceConfigPins;
    if (p.rfModule == CC1101_SPI_MODULE) p.rfModule = M5_RF_MODULE;
    p.CC1101_bus.io0 = GPIO_NUM_NC;
}

void applyPins(const ocho::CapResult &r) {
    auto &p = bruceConfigPins;
    switch (r.type) {
        case ocho::CapType::RF:
            p.CC1101_bus = {kPin_SCK, kPin_MISO, kPin_MOSI, (gpio_num_t)13, (gpio_num_t)5, GPIO_NUM_NC};
            p.NRF24_bus = {kPin_SCK, kPin_MISO, kPin_MOSI, (gpio_num_t)6, (gpio_num_t)4};
            p.LoRa_bus.cs = GPIO_NUM_NC; // GPIO5 is GDO0 (an output) on this cap
            clearCapGps();               // GPIO13 is the CC1101 CS on this cap
            // In memory only: the conf file keeps the user's choice.
            p.rfModule = CC1101_SPI_MODULE;
            initCC1101once(acquireSPIBus(kPin_SCK, kPin_MISO, kPin_MOSI));
            break;
        case ocho::CapType::LoRa:
            p.LoRa_bus = {kPin_SCK, kPin_MISO, kPin_MOSI, (gpio_num_t)5, (gpio_num_t)3, (gpio_num_t)4};
            p.gps_bus.rx = (gpio_num_t)kPin_GPS_RX;
            p.gps_bus.tx = (gpio_num_t)kPin_GPS_TX;
            p.CC1101_bus.cs = GPIO_NUM_NC; // GPIO13 is the GPS RX on this cap
            p.NRF24_bus.cs = GPIO_NUM_NC;  // GPIO6 is the SX1262 BUSY output on this cap
            releaseCc1101();
#if !defined(LITE_VERSION)
            setLoraRadioVariantSX1262(); // preselected in the LoRa app, still changeable there
#endif
            break;
        case ocho::CapType::None:
        case ocho::CapType::Unknown:
            p.CC1101_bus.cs = GPIO_NUM_NC;
            p.NRF24_bus.cs = GPIO_NUM_NC;
            p.LoRa_bus.cs = GPIO_NUM_NC;
            clearCapGps();
            releaseCc1101();
            break;
    }
}

void logResult(const ocho::CapResult &r) {
    switch (r.type) {
        case ocho::CapType::RF: Serial.printf("[cap] RF cc1101=%d nrf24=%d\n", r.cc1101, r.nrf24); break;
        case ocho::CapType::LoRa: Serial.printf("[cap] LoRa gps=%d sx1262=%d\n", r.gps, r.sx1262); break;
        case ocho::CapType::Unknown: Serial.printf("[cap] Unknown gps=%d\n", r.gps); break;
        case ocho::CapType::None: Serial.println("[cap] None"); break;
    }
}

} // namespace

void setCapPinsSafe() {
    pinMode(kPin_SX_NSS, INPUT_PULLUP);    // 5: SX1262 NSS / CC1101 GDO0
    pinMode(kPin_SX_BUSY, INPUT_PULLUP);   // 6: SX1262 BUSY / NRF24 CS
    pinMode(kPin_SX_RST, INPUT_PULLUP);    // 3: SX1262 RST
    pinMode(kPin_SX_DIO1, INPUT_PULLDOWN); // 4: SX1262 DIO1 / NRF24 CE
    pinMode(kPin_CC1101_CS, INPUT_PULLUP); // 13: GPS RX / CC1101 CS
}

const ocho::CapResult &currentCap() { return s_current; }

ocho::CapResult detectAndApplyCap() {
    ocho::CapProbes probes;
    probes.setSharedPinsSafe = setCapPinsSafe;
    probes.cc1101OnCs13 = probeCc1101;
    probes.nrf24OnCs6 = probeNrf24;
    probes.gpio5Toggles = probeGdo0Toggles;
    probes.nmeaOnRx15 = probeNmea;
    probes.sx1262OnCs5 = probeSx1262;

    ocho::CapResult r = ocho::detectCap(probes);
    applyPins(r);
    s_current = r;
    logResult(r);
    return r;
}

} // namespace hw
