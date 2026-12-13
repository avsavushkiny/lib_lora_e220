#ifndef E220_H
#define E220_H

#include <Arduino.h>
#include <SoftwareSerial.h>

// Режимы работы модуля (M0 = бит 0, M1 = бит 1)
enum E220Mode
{
    MODE_NORMAL = 0b00, // Режим 0: прозрачная передача (M0=0, M1=0)
    MODE_WOR_TX = 0b01, // Режим 1: WOR передатчик      (M0=1, M1=0)
    MODE_WOR_RX = 0b10, // Режим 2: WOR приёмник        (M0=0, M1=1)
    MODE_CONFIG = 0b11  // Режим 3: конфигурация/сон    (M0=1, M1=1), UART всегда 9600 8N1
};

// Скорость UART
enum UARTBaudRate
{
    BAUD_1200 = 0b000,
    BAUD_2400 = 0b001,
    BAUD_4800 = 0b010,
    BAUD_9600 = 0b011,
    BAUD_19200 = 0b100,
    BAUD_38400 = 0b101,
    BAUD_57600 = 0b110,
    BAUD_115200 = 0b111
};

// Скорость эфира (коды 000..010 у E220 все означают 2.4k)
enum AirDataRate
{
    AIR_2_4K = 0b010,
    AIR_4_8K = 0b011,
    AIR_9_6K = 0b100,
    AIR_19_2K = 0b101,
    AIR_38_4K = 0b110,
    AIR_62_5K = 0b111
};

// Мощность передатчика (для E220-900T22D)
enum TransmitPower
{
    POWER_22dBm = 0b00,
    POWER_17dBm = 0b01,
    POWER_13dBm = 0b10,
    POWER_10dBm = 0b11
};

// Структура конфигурации модуля
struct E220Config
{
    uint16_t address;       // Адрес модуля (0-65535)
    uint8_t channel;        // Канал (0-80), частота = 850.125 + канал МГц
    UARTBaudRate uartBaud;  // Скорость UART (формат 8N1)
    AirDataRate airRate;    // Скорость эфира
    TransmitPower power;    // Мощность передатчика
    bool fixedTransmission; // Фиксированная передача (true = адресная)
    bool enableRSSI;        // Добавлять байт RSSI в конец принятого пакета
    bool enableLBT;         // Слушать эфир перед передачей
};

class E220
{
public:
    // Конструктор: M0, M1, AUX и пины SoftwareSerial.
    // rxPin - пин МК, подключённый к TXD модуля; txPin - к RXD модуля.
    E220(uint8_t m0Pin, uint8_t m1Pin, uint8_t auxPin,
         uint8_t rxPin, uint8_t txPin);
    ~E220();

    E220(const E220 &) = delete;
    E220 &operator=(const E220 &) = delete;

    // Инициализация модуля. baudRate - рабочая скорость UART модуля
    bool begin(uint32_t baudRate = 9600);

    // Установка режима работы
    void setMode(E220Mode mode);

    // Получение текущего режима
    E220Mode getMode();

    // Проверка готовности модуля (AUX)
    bool isReady();

    // Отправка данных (модуль сам режет на подпакеты, по умолчанию 200 байт)
    bool sendData(const uint8_t *data, size_t len);
    bool sendString(const String &message);
    // Требует fixedTransmission = true на передатчике
    bool sendStringWithAddress(const String &message, uint16_t destAddress, uint8_t destChannel);

    // Приём данных
    int available();
    size_t receiveData(uint8_t *buffer, size_t maxLen);
    String receiveString();

    // RSSI последнего принятого пакета, дБм (если включён enableRSSI)
    int8_t getLastRSSI();

    // Настройка модуля (режим CONFIG включается автоматически)
    bool configure(const E220Config &config);
    bool getConfig(E220Config &config);

    // Сброс модуля (после сброса остаётся в нормальном режиме)
    void reset();

    // Информация о модуле: (модель << 8) | версия, 0 при ошибке
    uint32_t getVersion();

private:
    uint8_t _m0Pin, _m1Pin, _auxPin;
    SoftwareSerial *_serial;
    E220Mode _currentMode;
    int8_t _lastRSSI;
    uint32_t _baud;    // рабочая скорость UART
    bool _rssiEnabled; // модуль добавляет байт RSSI к пакетам

    void setModePins(E220Mode mode);
    bool waitForAUX(uint16_t timeoutMs = 2000);
    bool prepareTx();
    bool finishTx();
    uint8_t transact(const uint8_t *cmd, uint8_t cmdLen, uint8_t *resp, uint8_t maxResp);
    uint8_t sendCommand(const uint8_t *cmd, uint8_t cmdLen, uint8_t *resp, uint8_t maxResp);
};

#endif
