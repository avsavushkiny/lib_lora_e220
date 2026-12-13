#ifndef FRAGMENTATION_H
#define FRAGMENTATION_H

#include <Arduino.h>

#define MSG_FRAGMENT 5

#define FRAGMENT_HEADER_SIZE 6
#define FRAGMENT_DATA_SIZE 174

#define MAX_MESSAGE_SIZE 1024

#define MAX_FRAGMENTS \
    ((MAX_MESSAGE_SIZE + FRAGMENT_DATA_SIZE - 1) / FRAGMENT_DATA_SIZE)

struct ReassemblyBuffer {

    bool active;

    uint8_t source;

    uint16_t messageId;
    uint16_t fragmentCount;
    uint16_t receivedCount;

    bool received[MAX_FRAGMENTS];

    uint16_t lengths[MAX_FRAGMENTS];

    uint8_t data[MAX_MESSAGE_SIZE];

    unsigned long lastActivity;
};

void initReassembly(ReassemblyBuffer &buffer);

bool addFragment(
    ReassemblyBuffer &buffer,
    uint8_t source,
    const uint8_t *payload,
    uint16_t length
);

bool isMessageComplete(
    const ReassemblyBuffer &buffer
);

uint16_t getMessageLength(
    const ReassemblyBuffer &buffer
);

#endif