#ifndef RADIO_PROTOCOL_H
#define RADIO_PROTOCOL_H

#include <Arduino.h>

#define PROTOCOL_MAGIC_1 0x4C
#define PROTOCOL_MAGIC_2 0x52

#define PROTOCOL_VERSION 1

#define MSG_DATA  1
#define MSG_ACK   2
#define MSG_PING  3
#define MSG_PONG  4

#define MAX_PAYLOAD 180
#define HEADER_SIZE 10
#define CRC_SIZE 2
#define MAX_PACKET_SIZE (HEADER_SIZE + MAX_PAYLOAD + CRC_SIZE)

struct RadioPacket {
    uint8_t type;
    uint8_t src;
    uint8_t dst;
    uint16_t seq;
    uint16_t length;
    uint8_t data[MAX_PAYLOAD];
};

uint16_t crc16(
    const uint8_t* data,
    uint16_t length
);

size_t encodePacket(
    const RadioPacket& packet,
    uint8_t* buffer
);

bool decodePacket(
    const uint8_t* buffer,
    size_t length,
    RadioPacket& packet
);

#endif