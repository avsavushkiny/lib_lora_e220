#include <Arduino.h>
#include <string.h>

#include "e220.h"
#include "radio_protocol.h"
#include "fragmentation.h"

// =====================================================
// НАСТРОЙКИ УЗЛА
// =====================================================

// Первая Arduino:
#define NODE_ID 1
#define OTHER_NODE_ID 2

// Для второй Arduino поменять местами:
// #define NODE_ID 2
// #define OTHER_NODE_ID 1

// =====================================================
// ПОДКЛЮЧЕНИЕ E220
// =====================================================

#define E220_M0 6
#define E220_M1 7
#define E220_AUX 8

#define E220_RX 10
#define E220_TX 11

#define E220_BAUD 9600

// =====================================================
// ПАРАМЕТРЫ ПРОТОКОЛА
// =====================================================

#define ACK_TIMEOUT 1500
#define MAX_RETRIES 3

// =====================================================
// ОБЪЕКТЫ И ПЕРЕМЕННЫЕ
// =====================================================

E220 radio(
    E220_M0,
    E220_M1,
    E220_AUX,
    E220_RX,
    E220_TX
);

uint16_t sequenceNumber = 0;
uint16_t messageSequence = 0;

// Последний принятый пакет
uint16_t lastReceivedSequence = 0;

bool hasReceivedPacket = false;

// Буфер сборки большого сообщения
ReassemblyBuffer reassembly;

// =====================================================
// ОТПРАВКА РАДИОПАКЕТА
// =====================================================

//bool sendRadioPacket(RadioPacket &packet) {
//
//    uint8_t buffer[MAX_PACKET_SIZE];
//
//    size_t packetLength = encodePacket(packet, buffer);
//
//    if (packetLength == 0) {
//        Serial.println("Packet encoding error");
//        return false;
//    }
//
//    radio.sendData(buffer, packetLength);
//
//    return true;
//}

bool sendRadioPacket(RadioPacket &packet) {

    uint8_t buffer[MAX_PACKET_SIZE];

    Serial.println("[TX] Encoding packet");

    size_t packetLength = encodePacket(packet, buffer);

    if (packetLength == 0) {
        Serial.println("[TX] Encoding error");
        return false;
    }

    Serial.print("[TX] Packet size: ");
    Serial.println(packetLength);

    Serial.println("[TX] Calling radio.sendData()");

    radio.sendData(buffer, packetLength);

    Serial.println("[TX] radio.sendData() completed");

    return true;
}

// =====================================================
// ОТПРАВКА ACK
// =====================================================

void sendACK(
    uint16_t seq,
    uint8_t destination
) {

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

// =====================================================
// ПРИЁМ РАДИОПАКЕТА
// =====================================================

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

    if (!decodePacket(buffer, received, packet)) {

        Serial.println("Invalid packet or CRC error");

        return false;
    }

    if (packet.dst != NODE_ID)
        return false;

    return true;
}

// =====================================================
// ОБРАБОТКА ОБЫЧНОГО DATA
// =====================================================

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

    // Подтверждаем также повторно полученные пакеты.
    sendACK(packet.seq, packet.src);
}

// =====================================================
// ОБРАБОТКА ФРАГМЕНТА
// =====================================================

void processFragmentPacket(RadioPacket &packet) {

    bool duplicate = false;

    if (hasReceivedPacket &&
        packet.src == OTHER_NODE_ID &&
        packet.seq == lastReceivedSequence) {

        duplicate = true;
    }

    if (duplicate) {

        Serial.print("Duplicate FRAGMENT, SEQ=");
        Serial.println(packet.seq);

        // Повторно подтверждаем фрагмент.
        sendACK(packet.seq, packet.src);

        return;
    }

    // Добавляем фрагмент в буфер сборки.
    bool result = addFragment(
        reassembly,
        packet.src,
        packet.data,
        packet.length
    );

    if (!result) {

        Serial.println("Invalid fragment");

        return;
    }

    lastReceivedSequence = packet.seq;
    hasReceivedPacket = true;

    // Подтверждаем успешный приём фрагмента.
    sendACK(packet.seq, packet.src);

    Serial.print("Fragment received, SEQ=");
    Serial.println(packet.seq);

    if (!isMessageComplete(reassembly))
        return;

    // =================================================
    // СООБЩЕНИЕ СОБРАНО
    // =================================================

    uint16_t totalLength =
        getMessageLength(reassembly);

    Serial.println();
    Serial.println("================================");
    Serial.println("MESSAGE REASSEMBLED");
    Serial.println("================================");

    Serial.print("Source: ");
    Serial.println(reassembly.source);

    Serial.print("Message ID: ");
    Serial.println(reassembly.messageId);

    Serial.print("Fragments: ");
    Serial.println(reassembly.fragmentCount);

    Serial.print("Total size: ");
    Serial.println(totalLength);

    Serial.println("Data HEX:");

    for (uint16_t i = 0; i < totalLength; i++) {

        if (reassembly.data[i] < 16)
            Serial.print("0");

        Serial.print(reassembly.data[i], HEX);
        Serial.print(" ");
    }

    Serial.println();

    Serial.println("================================");

    // Освобождаем буфер.
    initReassembly(reassembly);
}

// =====================================================
// ОБРАБОТКА ВХОДЯЩЕГО ПАКЕТА
// =====================================================

void processIncomingPacket(RadioPacket &packet) {

    switch (packet.type) {

        case MSG_DATA:

            processData(packet);

            break;

        case MSG_FRAGMENT:

            processFragmentPacket(packet);

            break;

        case MSG_ACK:

            // ACK обрабатывается в waitForACK().
            break;

        default:

            Serial.print("Unknown packet type: ");
            Serial.println(packet.type);

            break;
    }
}

// =====================================================
// ОЖИДАНИЕ ACK
// =====================================================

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
        else {

            // Обрабатываем входящие DATA и FRAGMENT,
            // даже если сами ожидаем ACK.

            processIncomingPacket(incoming);
        }
    }

    return false;
}

// =====================================================
// НАДЁЖНАЯ ОТПРАВКА ПАКЕТА
// =====================================================

bool sendReliablePacket(
    uint8_t type,
    const uint8_t *data,
    uint16_t length
) {

    if (length > MAX_PAYLOAD) {

        Serial.println("Payload too large");

        return false;
    }

    RadioPacket packet = {};

    packet.type = type;
    packet.src = NODE_ID;
    packet.dst = OTHER_NODE_ID;

    packet.seq = ++sequenceNumber;
    packet.length = length;

    if (length > 0) {
        memcpy(packet.data, data, length);
    }

    uint16_t currentSequence = packet.seq;

    for (uint8_t attempt = 0;
         attempt <= MAX_RETRIES;
         attempt++) {

        Serial.println();

        Serial.print("Sending packet, SEQ=");
        Serial.println(currentSequence);

        sendRadioPacket(packet);

        Serial.println("Waiting ACK...");

        if (waitForACK(currentSequence)) {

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

    Serial.println("TRANSMISSION FAILED!");

    return false;
}

// =====================================================
// ОТПРАВКА ОБЫЧНЫХ ДАННЫХ
// =====================================================

bool sendReliableData(
    const uint8_t *data,
    uint16_t length
) {

    return sendReliablePacket(
        MSG_DATA,
        data,
        length
    );
}

// =====================================================
// ОТПРАВКА БОЛЬШОГО СООБЩЕНИЯ
// =====================================================

bool sendLargeMessage(
    const uint8_t *data,
    uint16_t length
) {

    if (length == 0 || length > MAX_MESSAGE_SIZE) {

        Serial.println("Invalid message size");

        return false;
    }

    uint16_t messageId = ++messageSequence;

    uint16_t fragmentCount =
        (length + FRAGMENT_DATA_SIZE - 1) /
        FRAGMENT_DATA_SIZE;

    Serial.println();
    Serial.println("================================");
    Serial.println("START FRAGMENTED TRANSMISSION");
    Serial.println("================================");

    Serial.print("Message ID: ");
    Serial.println(messageId);

    Serial.print("Message size: ");
    Serial.println(length);

    Serial.print("Fragments: ");
    Serial.println(fragmentCount);

    for (uint16_t i = 0; i < fragmentCount; i++) {

        uint16_t offset =
            i * FRAGMENT_DATA_SIZE;

        uint16_t chunkLength =
            min(
                (uint16_t)FRAGMENT_DATA_SIZE,
                (uint16_t)(length - offset)
            );

        uint8_t payload[MAX_PAYLOAD];

        // Message ID
        payload[0] = messageId & 0xFF;
        payload[1] = messageId >> 8;

        // Fragment Index
        payload[2] = i & 0xFF;
        payload[3] = i >> 8;

        // Fragment Count
        payload[4] = fragmentCount & 0xFF;
        payload[5] = fragmentCount >> 8;

        // Fragment Data
        memcpy(
            payload + FRAGMENT_HEADER_SIZE,
            data + offset,
            chunkLength
        );

        uint16_t payloadLength =
            FRAGMENT_HEADER_SIZE + chunkLength;

        Serial.println();

        Serial.print("Sending fragment ");
        Serial.print(i + 1);
        Serial.print("/");
        Serial.println(fragmentCount);

        if (!sendReliablePacket(
                MSG_FRAGMENT,
                payload,
                payloadLength)) {

            Serial.println("Fragment transmission failed!");

            return false;
        }
    }

    Serial.println();
    Serial.println("ALL FRAGMENTS TRANSMITTED!");

    return true;
}

// =====================================================
// SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("================================");
    Serial.println("LoRa Network Bridge");
    Serial.println("================================");

    Serial.print("Node ID: ");
    Serial.println(NODE_ID);

    initReassembly(reassembly);

    if (!radio.begin(E220_BAUD)) {

        Serial.println("E220 initialization error!");

        while (true) {
            delay(1000);
        }
    }

    Serial.println("E220 initialized");

    Serial.println();
    Serial.println("Commands:");
    Serial.println("s - Send binary test packet");
    Serial.println("t - Send 500-byte test message");
}

// =====================================================
// LOOP
// =====================================================

void loop() {

    // -----------------------------------------------
    // Команды из Serial Monitor
    // -----------------------------------------------

    if (Serial.available()) {

        char command = Serial.read();

        // Обычный тестовый пакет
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

        // Тест большого сообщения
        if (command == 't' || command == 'T') {

            uint8_t testData[500];

            for (uint16_t i = 0;
                 i < sizeof(testData);
                 i++) {

                testData[i] = i & 0xFF;
            }

            sendLargeMessage(
                testData,
                sizeof(testData)
            );
        }
    }

    // -----------------------------------------------
    // Приём входящих пакетов
    // -----------------------------------------------

    RadioPacket incoming;

    if (receiveRadioPacket(incoming)) {

        processIncomingPacket(incoming);
    }
}
