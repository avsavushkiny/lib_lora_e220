#include <Arduino.h>
#include "e220.h"
#include "radio_protocol.h"

#define PIN_M0  6
#define PIN_M1  7
#define PIN_AUX 8
#define PIN_RX  10
#define PIN_TX  11

// На первой Arduino установить 1.
// На второй Arduino установить 2.
#define NODE_ID 2

E220 radio(
    PIN_M0,
    PIN_M1,
    PIN_AUX,
    PIN_RX,
    PIN_TX
);

uint16_t packetCounter = 0;

uint8_t radioBuffer[MAX_PACKET_SIZE];

void sendTestPacket() {

    RadioPacket packet = {};

    packet.type = MSG_DATA;
    packet.src = NODE_ID;
    packet.dst = NODE_ID == 1 ? 2 : 1;
    packet.seq = ++packetCounter;

    // Бинарные данные, включая нулевые байты.
    const uint8_t testData[] = {
        0x48, 0x65, 0x6C, 0x6C,
        0x6F, 0x00, 0xFF, 0x12,
        0x34, 0x56, 0x78
    };

    packet.length = sizeof(testData);

    memcpy(
        packet.data,
        testData,
        packet.length
    );

    size_t len = encodePacket(
        packet,
        radioBuffer
    );

    if (len == 0)
        return;

    Serial.print("Sending packet: ");
    Serial.println(packet.seq);

    if (radio.sendData(radioBuffer, len)) {
        Serial.println("TX OK");
    }
    else {
        Serial.println("TX ERROR");
    }
}

void receivePacket() {

    size_t len = radio.receiveData(
        radioBuffer,
        sizeof(radioBuffer)
    );

    if (len == 0)
        return;

    RadioPacket packet;

    if (!decodePacket(
        radioBuffer,
        len,
        packet
    )) {

        Serial.println("Invalid packet / CRC ERROR");
        return;
    }

    if (packet.dst != NODE_ID) {
        Serial.println("Packet for another node");
        return;
    }

    Serial.println();
    Serial.println("=== PACKET RECEIVED ===");

    Serial.print("From: ");
    Serial.println(packet.src);

    Serial.print("Sequence: ");
    Serial.println(packet.seq);

    Serial.print("Length: ");
    Serial.println(packet.length);

    Serial.print("Data HEX: ");

    for (uint16_t i = 0; i < packet.length; i++) {

        if (packet.data[i] < 16)
            Serial.print('0');

        Serial.print(packet.data[i], HEX);
        Serial.print(' ');
    }

    Serial.println();
    Serial.println("=======================");
}

void setup() {

    Serial.begin(115200);

    delay(1500);

    Serial.println();
    Serial.println("LoRa Network Bridge");
    Serial.print("Node ID: ");
    Serial.println(NODE_ID);

    if (!radio.begin(9600)) {

        Serial.println("E220 ERROR!");

        while (true) {
            delay(1000);
        }
    }

    Serial.println("E220 READY");
    Serial.println("Press 's' to send packet");
}

void loop() {

    if (Serial.available()) {

        char command = Serial.read();

        if (command == 's' || command == 'S') {
            sendTestPacket();
        }
    }

    if (radio.available()) {
        receivePacket();
    }
}
