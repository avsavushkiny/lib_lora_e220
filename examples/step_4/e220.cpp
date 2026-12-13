#include "e220.h"
#include <Arduino.h>

static const uint32_t CONFIG_BAUD = 9600; // в режиме конфигурации UART всегда 9600 8N1
static const uint16_t RX_GAP_MS = 20;     // пауза между байтами = конец пакета
static const size_t RX_STRING_MAX = 512;

static uint32_t baudValue(UARTBaudRate b)
{
    static const uint32_t table[8] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200};
    return table[b & 0x07];
}

E220::E220(uint8_t m0Pin, uint8_t m1Pin, uint8_t auxPin, uint8_t rxPin, uint8_t txPin)
{
    _m0Pin = m0Pin;
    _m1Pin = m1Pin;
    _auxPin = auxPin;
    _serial = new SoftwareSerial(rxPin, txPin);
    _currentMode = MODE_NORMAL;
    _lastRSSI = 0;
    _baud = 9600;
    _rssiEnabled = false;
}

E220::~E220()
{
    delete _serial;
}

bool E220::begin(uint32_t baudRate)
{
    pinMode(_m0Pin, OUTPUT);
    pinMode(_m1Pin, OUTPUT);
    pinMode(_auxPin, INPUT_PULLUP);

    _baud = baudRate;
    _serial->begin(_baud);

    // Принудительно выставляем пины (setMode() вышел бы сразу, т.к. _currentMode уже NORMAL)
    setModePins(MODE_NORMAL);
    _currentMode = MODE_NORMAL;
    delay(100);

    // Ждём готовности модуля
    for (int i = 0; i < 50; i++)
    {
        if (isReady())
        {
            return true;
        }
        delay(50);
    }
    return false;
}

void E220::setModePins(E220Mode mode)
{
    digitalWrite(_m0Pin, (mode & 0x01) ? HIGH : LOW);
    digitalWrite(_m1Pin, (mode & 0x02) ? HIGH : LOW);
}

void E220::setMode(E220Mode mode)
{
    if (_currentMode == mode)
        return;

    waitForAUX();      // дождаться окончания текущей операции модуля
    setModePins(mode);
    delay(40);         // при переключении AUX уходит в LOW
    waitForAUX();
    delay(10);

    // В режиме конфигурации модуль работает на 9600 8N1
    if (_baud != CONFIG_BAUD)
    {
        if (mode == MODE_CONFIG)
        {
            _serial->end();
            _serial->begin(CONFIG_BAUD);
        }
        else if (_currentMode == MODE_CONFIG)
        {
            _serial->end();
            _serial->begin(_baud);
        }
    }

    _currentMode = mode;
}

E220Mode E220::getMode()
{
    return _currentMode;
}

bool E220::isReady()
{
    return digitalRead(_auxPin) == HIGH;
}

bool E220::waitForAUX(uint16_t timeoutMs)
{
    unsigned long start = millis();
    while (digitalRead(_auxPin) == LOW)
    {
        if (millis() - start > timeoutMs)
        {
            return false; // таймаут
        }
        delay(1);
    }
    return true;
}

bool E220::prepareTx()
{
    if (_currentMode != MODE_NORMAL && _currentMode != MODE_WOR_TX)
    {
        setMode(MODE_NORMAL);
    }
    return waitForAUX();
}

//bool E220::finishTx()
//{
//    _serial->flush();
//    delay(5); // дать AUX уйти в LOW
//    return waitForAUX(5000);
//}

bool E220::finishTx()
{
    Serial.println(F("[E220] flush START"));

    _serial->flush();

    Serial.println(F("[E220] flush DONE"));

    delay(5);

    Serial.print(F("[E220] AUX state: "));
    Serial.println(digitalRead(_auxPin));

    Serial.println(F("[E220] Waiting AUX HIGH"));

    bool result = waitForAUX(5000);

    Serial.print(F("[E220] Final AUX state: "));
    Serial.println(digitalRead(_auxPin));

    return result;
}

//bool E220::sendData(const uint8_t *data, size_t len)
//{
//    if (data == nullptr || len == 0)
//        return false;
//
//    if (!prepareTx())
//        return false;
//
//    size_t sent = _serial->write(data, len);
//    bool ok = finishTx();
//
//    return ok && sent == len;
//}

bool E220::sendData(const uint8_t *data, size_t len)
{
    Serial.println(F("[E220] sendData START"));

    if (data == nullptr || len == 0)
    {
        Serial.println(F("[E220] Invalid data"));
        return false;
    }

    Serial.print(F("[E220] Length: "));
    Serial.println(len);

    Serial.println(F("[E220] Waiting AUX before TX"));

    if (!prepareTx())
    {
        Serial.println(F("[E220] ERROR: AUX timeout before TX"));
        return false;
    }

    Serial.println(F("[E220] AUX READY"));
    Serial.println(F("[E220] SoftwareSerial write START"));

    size_t sent = _serial->write(data, len);

    Serial.println(F("[E220] SoftwareSerial write DONE"));

    Serial.print(F("[E220] Bytes sent: "));
    Serial.println(sent);

    Serial.println(F("[E220] Calling finishTx"));

    bool ok = finishTx();

    Serial.println(F("[E220] finishTx DONE"));

    Serial.print(F("[E220] AUX result: "));
    Serial.println(ok ? F("READY") : F("TIMEOUT"));

    Serial.println(F("[E220] sendData END"));

    return ok && sent == len;
}

bool E220::sendString(const String &message)
{
    return sendData((const uint8_t *)message.c_str(), message.length());
}

bool E220::sendStringWithAddress(const String &message, uint16_t destAddress, uint8_t destChannel)
{
    // Префикс [ADDH ADDL CHAN] и данные должны уходить в UART непрерывно,
    // иначе модуль примет префикс как отдельный пакет.
    uint8_t prefix[3];
    prefix[0] = (destAddress >> 8) & 0xFF;
    prefix[1] = destAddress & 0xFF;
    prefix[2] = destChannel;

    if (!prepareTx())
        return false;

    size_t sent = _serial->write(prefix, 3);
    sent += _serial->write((const uint8_t *)"SAY ", 4);
    sent += _serial->write((const uint8_t *)message.c_str(), message.length());

    bool ok = finishTx();

    return ok && sent == 7 + message.length();
}

int E220::available()
{
    if (_currentMode != MODE_NORMAL && _currentMode != MODE_WOR_RX)
    {
        return 0;
    }
    return _serial->available();
}

size_t E220::receiveData(uint8_t *buffer, size_t maxLen)
{
    if (buffer == nullptr || maxLen == 0 || !_serial->available())
        return 0;

    size_t received = 0;
    unsigned long last = millis();

    while (received < maxLen && (millis() - last) < RX_GAP_MS)
    {
        if (_serial->available())
        {
            buffer[received++] = _serial->read();
            last = millis();
        }
    }

    // Если пакет принят целиком (не упёрлись в maxLen), последний байт - RSSI
    if (_rssiEnabled && received > 0 && received < maxLen)
    {
        _lastRSSI = (int8_t)buffer[received - 1]; // дБм = -(256 - байт)
        received--;
    }

    return received;
}

String E220::receiveString()
{
    String result = "";
    if (!_serial->available())
        return result;

    unsigned long last = millis();

    while ((millis() - last) < RX_GAP_MS && result.length() < RX_STRING_MAX)
    {
        if (_serial->available())
        {
            result += (char)_serial->read();
            last = millis();
        }
    }

    if (_rssiEnabled && result.length() > 0)
    {
        _lastRSSI = (int8_t)result[result.length() - 1];
        result.remove(result.length() - 1);
    }

    return result;
}

int8_t E220::getLastRSSI()
{
    return _lastRSSI;
}

// Отправка команды и чтение ответа в ТЕКУЩЕМ режиме (должен быть CONFIG)
uint8_t E220::transact(const uint8_t *cmd, uint8_t cmdLen, uint8_t *resp, uint8_t maxResp)
{
    while (_serial->available())
    {
        _serial->read();
    }

    _serial->write(cmd, cmdLen);
    _serial->flush();

    uint8_t received = 0;
    unsigned long last = millis();

    while (received < maxResp && (millis() - last) < 300)
    {
        if (_serial->available())
        {
            resp[received++] = _serial->read();
            last = millis();
        }
    }

    return received;
}

// Переключиться в CONFIG, выполнить команду, вернуться в прежний режим
uint8_t E220::sendCommand(const uint8_t *cmd, uint8_t cmdLen, uint8_t *resp, uint8_t maxResp)
{
    E220Mode previousMode = _currentMode;

    setMode(MODE_CONFIG);
    uint8_t received = transact(cmd, cmdLen, resp, maxResp);
    setMode(previousMode);

    return received;
}

bool E220::configure(const E220Config &config)
{
    if (config.channel > 80)
        return false;

    // C0 00 08 ADDH ADDL REG0 REG1 CHAN REG3 CRYPT_H CRYPT_L
    uint8_t cmd[11] = {
        0xC0, 0x00, 0x08,
        (uint8_t)(config.address >> 8),                       // ADDH
        (uint8_t)(config.address & 0xFF),                     // ADDL
        (uint8_t)((config.uartBaud << 5) | (0 << 3) | config.airRate), // REG0: baud, 8N1, air rate
        (uint8_t)(config.power & 0x03),                       // REG1: подпакет 200 байт, power
        config.channel,                                       // CHAN (REG2)
        (uint8_t)((config.enableRSSI ? 0x80 : 0x00) |         // REG3
                  (config.fixedTransmission ? 0x40 : 0x00) |
                  (config.enableLBT ? 0x10 : 0x00) |
                  0x03),                                      // WOR цикл по умолчанию (2000 мс)
        0x00, 0x00                                            // ключ шифрования (не используется)
    };

    uint8_t response[11];
    E220Mode previousMode = _currentMode;

    setMode(MODE_CONFIG);
    uint8_t n = transact(cmd, sizeof(cmd), response, sizeof(response));
    bool ok = (n == sizeof(response) && response[0] == 0xC1);

    if (ok)
    {
        // Новая скорость применится при выходе из CONFIG
        _baud = baudValue(config.uartBaud);
        _rssiEnabled = config.enableRSSI;
    }

    setMode(previousMode);
    return ok;
}

bool E220::getConfig(E220Config &config)
{
    uint8_t cmd[] = {0xC1, 0x00, 0x08};
    uint8_t r[11];

    if (sendCommand(cmd, 3, r, sizeof(r)) != sizeof(r) || r[0] != 0xC1)
    {
        return false;
    }

    // r[3]=ADDH r[4]=ADDL r[5]=REG0 r[6]=REG1 r[7]=CHAN r[8]=REG3
    config.address = ((uint16_t)r[3] << 8) | r[4];
    config.uartBaud = (UARTBaudRate)((r[5] >> 5) & 0x07);

    uint8_t air = r[5] & 0x07;
    if (air < AIR_2_4K)
        air = AIR_2_4K; // 000..010 = 2.4k
    config.airRate = (AirDataRate)air;

    config.power = (TransmitPower)(r[6] & 0x03);
    config.channel = r[7];
    config.enableRSSI = (r[8] & 0x80) != 0;
    config.fixedTransmission = (r[8] & 0x40) != 0;
    config.enableLBT = (r[8] & 0x10) != 0;

    _rssiEnabled = config.enableRSSI;

    return true;
}

void E220::reset()
{
    setMode(MODE_CONFIG);

    uint8_t cmd[] = {0xC4, 0xC4, 0xC4}; // команда сброса
    uint8_t resp[3];
    transact(cmd, sizeof(cmd), resp, sizeof(resp));

    delay(50);
    waitForAUX(); // модуль перезагружается

    setMode(MODE_NORMAL);
}

uint32_t E220::getVersion()
{
    uint8_t cmd[] = {0xC1, 0xC1, 0xC1}; // чтение информации о модуле
    uint8_t r[10];

    uint8_t n = sendCommand(cmd, 3, r, sizeof(r));
    if (n < 6 || r[0] != 0xC1)
    {
        return 0;
    }

    return ((uint32_t)r[3] << 8) | r[4]; // модель, версия
}
