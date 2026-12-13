#include "radio_protocol.h"

uint16_t crc16(const uint8_t* data, uint16_t length) {

    uint16_t crc = 0xFFFF;

    for (uint16_t i = 0; i < length; i++) {

        crc ^= data[i];

        for (uint8_t j = 0; j < 8; j++) {

            if (crc & 1)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc >>= 1;
        }
    }

    return crc;
}

size_t encodePacket(
    const RadioPacket& p,
    uint8_t* buffer
) {

    if (p.length > MAX_PAYLOAD)
        return 0;

    buffer[0] = PROTOCOL_MAGIC_1;
    buffer[1] = PROTOCOL_MAGIC_2;

    buffer[2] = PROTOCOL_VERSION;
    buffer[3] = p.type;
    buffer[4] = p.src;
    buffer[5] = p.dst;

    buffer[6] = p.seq & 0xFF;
    buffer[7] = p.seq >> 8;

    buffer[8] = p.length & 0xFF;
    buffer[9] = p.length >> 8;

    memcpy(
        buffer + HEADER_SIZE,
        p.data,
        p.length
    );

    uint16_t total = HEADER_SIZE + p.length;

    uint16_t crc = crc16(buffer, total);

    buffer[total] = crc & 0xFF;
    buffer[total + 1] = crc >> 8;

    return total + CRC_SIZE;
}

bool decodePacket(
    const uint8_t* buffer,
    size_t length,
    RadioPacket& p
) {

    if (length < HEADER_SIZE + CRC_SIZE)
        return false;

    if (buffer[0] != PROTOCOL_MAGIC_1 ||
        buffer[1] != PROTOCOL_MAGIC_2)
        return false;

    if (buffer[2] != PROTOCOL_VERSION)
        return false;

    uint16_t dataLength =
        buffer[8] | (uint16_t(buffer[9]) << 8);

    if (dataLength > MAX_PAYLOAD)
        return false;

    if (length != HEADER_SIZE + dataLength + CRC_SIZE)
        return false;

    uint16_t receivedCRC =
        buffer[length - 2] |
        (uint16_t(buffer[length - 1]) << 8);

    uint16_t calculatedCRC =
        crc16(buffer, length - CRC_SIZE);

    if (receivedCRC != calculatedCRC)
        return false;

    p.type = buffer[3];
    p.src = buffer[4];
    p.dst = buffer[5];

    p.seq = buffer[6] |
            (uint16_t(buffer[7]) << 8);

    p.length = dataLength;

    memcpy(
        p.data,
        buffer + HEADER_SIZE,
        dataLength
    );

    return true;
}