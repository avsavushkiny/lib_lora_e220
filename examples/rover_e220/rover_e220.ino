// Пульт управления ровером через E220 (передатчик).
// Команды вводятся в Serial Monitor (9600, режим "Новая строка"):
//
//   W5   - вперёд, время 5
//   S3   - назад,  время 3
//   A2   - влево,  время 2
//   D2   - вправо, время 2
//   W    - вперёд на время по умолчанию
//   R    - экстренная остановка
//
// Протокол совместим с вашим скетчем ровера: <буква><число>.
// В старом коде ровера время = число * 100 мс (т.е. W10 = 1 секунда).
//
// Подключение такое же, как у ровера:
//   M0 -> D7, M1 -> D6, AUX -> D5,
//   E220 TXD -> D3 (rxPin МК), E220 RXD -> D4 (txPin МК)

#include "e220.h"

//#define PIN_M0 7
//#define PIN_M1 6
//#define PIN_AUX 5
//#define PIN_RX 3 // к TXD модуля
//#define PIN_TX 4 // к RXD модуля
const uint8_t PIN_M0 = 4;
const uint8_t PIN_M1 = 5;
const uint8_t PIN_AUX = 6;
const uint8_t PIN_RX = 2; // к TXD модуля
const uint8_t PIN_TX = 3; // к RXD модуля

E220 lora(PIN_M0, PIN_M1, PIN_AUX, PIN_RX, PIN_TX);

const uint8_t DEFAULT_TIME = 10; // 10 * 100 мс = 1 с
const uint8_t MAX_TIME = 99;     // 9.9 с
const uint8_t STOP_REPEATS = 3;  // подтверждения нет, поэтому стоп шлём несколько раз

char inBuf[16];
uint8_t inLen = 0;

// Отправка одной команды ровера
bool sendRoverCommand(char cmd, uint8_t t)
{
    if (cmd == 'R')
    {
        bool ok = false;
        for (uint8_t i = 0; i < STOP_REPEATS; i++)
        {
            ok = lora.sendString("R") || ok;
            delay(150);
        }
        return ok;
    }

    String msg = String(cmd) + String(t);
    return lora.sendString(msg);
}

// Разбор введённой строки: <буква> [число]
void handleLine(char *line)
{
    while (*line == ' ')
        line++;
    if (*line == '\0')
        return;

    char cmd = toupper(*line++);
    if (strchr("WASDR", cmd) == nullptr)
    {
        Serial.println(F("Неизвестная команда. Доступно: W A S D R"));
        return;
    }

    long t = DEFAULT_TIME;
    while (*line == ' ')
        line++;
    if (*line != '\0' && cmd != 'R')
    {
        t = atol(line);
        if (t < 1 || t > MAX_TIME)
        {
            Serial.print(F("Время должно быть 1.."));
            Serial.println(MAX_TIME);
            return;
        }
    }

    if (sendRoverCommand(cmd, (uint8_t)t))
    {
        Serial.print(F("Отправлено: "));
        Serial.print(cmd);
        if (cmd != 'R')
            Serial.print((uint8_t)t);
        Serial.println();
    }
    else
    {
        Serial.println(F("Ошибка отправки"));
    }
}

void setup()
{
    Serial.begin(9600);

    if (!lora.begin(9600))
    {
        Serial.println(F("E220 не отвечает (проверьте питание и AUX)"));
        while (true)
            ;
    }

    // Параметры такие же, как у ровера
    E220Config cfg;
    cfg.address = 0x1234;
    cfg.channel = 23;
    cfg.uartBaud = BAUD_9600;
    cfg.airRate = AIR_2_4K;
    cfg.power = POWER_22dBm;
    cfg.fixedTransmission = false;
    cfg.enableRSSI = false;
    cfg.enableLBT = false;

    if (!lora.configure(cfg))
    {
        Serial.println(F("Ошибка настройки модуля"));
    }

    Serial.println(F("Пульт готов. Команды: W/S/A/D [время], R - стоп"));
}

void loop()
{
    // Чтение строки из Serial без блокировки
    while (Serial.available())
    {
        char c = Serial.read();
        if (c == '\n' || c == '\r')
        {
            if (inLen > 0)
            {
                inBuf[inLen] = '\0';
                handleLine(inBuf);
                inLen = 0;
            }
        }
        else if (inLen < sizeof(inBuf) - 1)
        {
            inBuf[inLen++] = c;
        }
    }

    // Всё, что пришло по радио (например, ответы ровера), печатаем
    if (lora.available())
    {
        String msg = lora.receiveString();
        if (msg.length() > 0)
        {
            Serial.print(F("Принято: "));
            Serial.println(msg);
        }
    }
}
