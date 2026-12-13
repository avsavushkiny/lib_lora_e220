#include <Arduino.h>
#include "e220.h"

#define PIN_M0  6
#define PIN_M1  7
#define PIN_AUX 8
#define PIN_RX  10
#define PIN_TX  11

E220 radio(
    PIN_M0,
    PIN_M1,
    PIN_AUX,
    PIN_RX,
    PIN_TX
);

void setup() {
    Serial.begin(115200);

    Serial.println("E220 Arduino UNO test");

    if (!radio.begin(9600)) {
        Serial.println("E220 ERROR!");
        while (true);
        delay(1000);
    }

    Serial.println("E220 READY!");

    uint32_t version = radio.getVersion();

    Serial.print("Module version: ");
    Serial.println(version);

    E220Config config;

    if (radio.getConfig(config)) {
        Serial.print("Address: ");
        Serial.println(config.address);

        Serial.print("Channel: ");
        Serial.println(config.channel);
    }
}

void loop() {
    if (radio.available()) {
        uint8_t buffer[200];

        size_t len = radio.receiveData(
            buffer,
            sizeof(buffer)
        );

        if (len > 0) {
            Serial.print("Received: ");
            Serial.write(buffer, len);
            Serial.println();
        }
    }
}