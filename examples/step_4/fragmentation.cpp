#include "fragmentation.h"
#include <string.h>

void initReassembly(ReassemblyBuffer &buffer) {

    memset(&buffer, 0, sizeof(buffer));

    buffer.active = false;
}

bool addFragment(
    ReassemblyBuffer &buffer,
    uint8_t source,
    const uint8_t *payload,
    uint16_t length
) {

    if (length < FRAGMENT_HEADER_SIZE)
        return false;

    uint16_t messageId =
        payload[0] | ((uint16_t)payload[1] << 8);

    uint16_t index =
        payload[2] | ((uint16_t)payload[3] << 8);

    uint16_t count =
        payload[4] | ((uint16_t)payload[5] << 8);

    uint16_t dataLength =
        length - FRAGMENT_HEADER_SIZE;

    if (count == 0 || count > MAX_FRAGMENTS)
        return false;

    if (index >= count)
        return false;

    if (dataLength == 0 || dataLength > FRAGMENT_DATA_SIZE)
        return false;

    if (index < count - 1 &&
        dataLength != FRAGMENT_DATA_SIZE)
        return false;

    if (index == count - 1 &&
        dataLength > FRAGMENT_DATA_SIZE)
        return false;

    uint32_t offset =
        (uint32_t)index * FRAGMENT_DATA_SIZE;

    if (offset + dataLength > MAX_MESSAGE_SIZE)
        return false;

    if (!buffer.active ||
        buffer.source != source ||
        buffer.messageId != messageId) {

        initReassembly(buffer);

        buffer.active = true;
        buffer.source = source;
        buffer.messageId = messageId;
        buffer.fragmentCount = count;
    }

    if (buffer.fragmentCount != count)
        return false;

    if (buffer.received[index])
        return true;

    memcpy(
        buffer.data + offset,
        payload + FRAGMENT_HEADER_SIZE,
        dataLength
    );

    buffer.lengths[index] = dataLength;
    buffer.received[index] = true;

    buffer.receivedCount++;

    buffer.lastActivity = millis();

    return true;
}

bool isMessageComplete(
    const ReassemblyBuffer &buffer
) {

    return buffer.active &&
           buffer.receivedCount == buffer.fragmentCount;
}

uint16_t getMessageLength(
    const ReassemblyBuffer &buffer
) {

    if (!isMessageComplete(buffer))
        return 0;

    uint32_t total =
        (uint32_t)(buffer.fragmentCount - 1) *
        FRAGMENT_DATA_SIZE;

    total += buffer.lengths[buffer.fragmentCount - 1];

    return (uint16_t)total;
}