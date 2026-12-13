#include <Arduino.h>
#include <string.h>

#include "e220.h"
#include "radio_protocol.h"

// -----------------------------
// Настройки узла
// -----------------------------

#define NODE_ID 1
#define OTHER_NODE_ID 2

// Пины E220
#define E220_M0 6
#define E220_M1 7
#define E220_AUX 8
#define E220_RX 10
#define E220_TX 11

// Настройки передачи
#define ACK_TIMEOUT 1500
#define MAX_RETRIES 3

// -----------------------------
// Объекты
// -----------------------------

E220 radio(
    E220_M0,
    E220_M1,
    E220_AUX,
    E220_RX,
    E220_TX
);

uint16_t sequenceNumber = 0;

// Последний принятый пакет от другого узла
uint16_t lastReceivedSequence = 0;
bool hasReceivedPacket = false;

// -----------------------------
// Отправка радиопакета
// -----------------------------

void sendRadioPacket(RadioPacket &packet) {

    uint8_t buffer[MAX_PACKET_SIZE];

    size_t packetLength = encodePacket(packet, buffer);

    if (packetLength == 0) {
        Serial.println("Packet encoding error");
        return;
    }

    radio.sendData(buffer, packetLength);
}

// -----------------------------
// Отправка ACK
// -----------------------------

void sendACK(uint16_t seq, uint8_t destination) {

    RadioPacket ack = {};

    ack.type = MSG_ACK;
    ack.src = NODE_ID;
    ack.dst = destination;
    ack.seq = seq;
    ack.length = 0;

    Serial.print("Sending ACK, SEQ=");
    Serial.println(seq);

    sendRadioPacket(ack);
}

// -----------------------------
// Обработка входящего DATA
// -----------------------------

void processData(RadioPacket &packet) {

    bool duplicate = false;

    if (hasReceivedPacket &&
        packet.src == OTHER_NODE_ID &&
        packet.seq == lastReceivedSequence) {

        duplicate = true;
    }

    if (duplicate) {

        Serial.print("Duplicate DATA, SEQ=");
        Serial.println(packet.seq);

    } else {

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
                Serial.print("0");

            Serial.print(packet.data[i], HEX);
            Serial.print(" ");
        }

        Serial.println();
        Serial.println("=======================");

        lastReceivedSequence = packet.seq;
        hasReceivedPacket = true;
    }

    // ACK отправляем даже для повторного пакета.
    // Иначе отправитель продолжит повторять передачу.
    sendACK(packet.seq, packet.src);
}

// -----------------------------
// Обработка входящих пакетов
// -----------------------------

bool receiveRadioPacket(RadioPacket &packet) {

    uint8_t buffer[MAX_PACKET_SIZE];

    if (!radio.available())
        return false;

    size_t received = radio.receiveData(
        buffer,
        sizeof(buffer)
    );

    if (received == 0)
        return false;

    if (!decodePacket(buffer, received, packet))
        return false;

    if (packet.dst != NODE_ID)
        return false;

    return true;
}

// -----------------------------
// Ожидание ACK
// -----------------------------

bool waitForACK(uint16_t expectedSequence) {

    unsigned long startTime = millis();

    while (millis() - startTime < ACK_TIMEOUT) {

        RadioPacket incoming;

        if (!receiveRadioPacket(incoming))
            continue;

        if (incoming.type == MSG_ACK) {

            if (incoming.src == OTHER_NODE_ID &&
                incoming.seq == expectedSequence) {

                Serial.print("ACK RECEIVED, SEQ=");
                Serial.println(expectedSequence);

                return true;
            }
        }

        // Если во время ожидания ACK пришёл DATA,
        // обрабатываем его и отправляем подтверждение.
        if (incoming.type == MSG_DATA) {
            processData(incoming);
        }
    }

    return false;
}

// -----------------------------
// Надёжная отправка DATA
// -----------------------------

bool sendReliableData(
    const uint8_t *data,
    uint16_t length
) {

    if (length > MAX_PAYLOAD) {
        Serial.println("Payload too large");
        return false;
    }

    sequenceNumber++;

    RadioPacket packet = {};

    packet.type = MSG_DATA;
    packet.src = NODE_ID;
    packet.dst = OTHER_NODE_ID;
    packet.seq = sequenceNumber;
    packet.length = length;

    memcpy(packet.data, data, length);

    for (uint8_t attempt = 0;
         attempt <= MAX_RETRIES;
         attempt++) {

        Serial.println();

        Serial.print("Sending DATA, SEQ=");
        Serial.println(sequenceNumber);

        sendRadioPacket(packet);

        Serial.println("Waiting ACK...");

        if (waitForACK(sequenceNumber)) {

            Serial.println("Transmission successful!");

            return true;
        }

        if (attempt < MAX_RETRIES) {

            Serial.println("ACK timeout!");

            Serial.print("Retry ");
            Serial.print(attempt + 1);
            Serial.print("/");
            Serial.println(MAX_RETRIES);
        }
    }

    Serial.println();
    Serial.println("TRANSMISSION FAILED!");

    return false;
}

// -----------------------------
// Setup
// -----------------------------

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("LoRa Network Bridge");

    Serial.print("Node ID: ");
    Serial.println(NODE_ID);

    if (!radio.begin(9600)) {

        Serial.println("E220 initialization error!");

        while (true) {
            delay(1000);
        }
    }

    Serial.println("E220 initialized");
    Serial.println("Type 's' to send test packet");
}

// -----------------------------
// Loop
// -----------------------------

void loop() {

    // Команда отправки тестового пакета
    if (Serial.available()) {

        char command = Serial.read();

        if (command == 's' || command == 'S') {

            const uint8_t testData[] = {
                0x48, 0x65, 0x6C, 0x6C, 0x6F,
                0x00, 0xFF, 0x12, 0x34, 0x56, 0x78
            };

            sendReliableData(
                testData,
                sizeof(testData)
            );
        }
    }

    // Обработка входящих пакетов
    RadioPacket incoming;

    if (receiveRadioPacket(incoming)) {

        if (incoming.type == MSG_DATA) {
            processData(incoming);
        }
    }
}
