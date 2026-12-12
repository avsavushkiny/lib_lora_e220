// Пример: приём и отправка "Hello world" через E220-900T22D.
// Один и тот же скетч заливается на ОБА модуля: каждый раз в 5 секунд
// отправляет сообщение и печатает всё, что принял.
//
// Подключение (Arduino Uno):
//   E220 M0  -> D4
//   E220 M1  -> D5
//   E220 AUX -> D6
//   E220 TXD -> D2  (rxPin МК)
//   E220 RXD -> D3  (txPin МК)
//   VCC 3.3-5V, GND общий, антенна подключена обязательно!

#include "e220.h"

const uint8_t PIN_M0 = 4;
const uint8_t PIN_M1 = 5;
const uint8_t PIN_AUX = 6;
const uint8_t PIN_RX = 2; // к TXD модуля
const uint8_t PIN_TX = 3; // к RXD модуля

E220 radio(PIN_M0, PIN_M1, PIN_AUX, PIN_RX, PIN_TX);

const unsigned long SEND_INTERVAL_MS = 5000;
unsigned long lastSend = 0;
uint16_t counter = 0;

void setup()
{
    Serial.begin(115200);

    if (!radio.begin(9600))
    {
        Serial.println(F("E220 не отвечает (проверьте питание и AUX)"));
        while (true)
            ;
    }

    // Одинаковые адрес и канал на обоих модулях
    E220Config cfg;
    cfg.address = 0x0001;
    cfg.channel = 23;
    cfg.uartBaud = BAUD_9600;
    cfg.airRate = AIR_2_4K;
    cfg.power = POWER_22dBm;
    cfg.fixedTransmission = false; // прозрачная передача
    cfg.enableRSSI = true;         // в конец пакета добавляется байт RSSI
    cfg.enableLBT = false;

    if (radio.configure(cfg))
        Serial.println(F("Модуль настроен"));
    else
        Serial.println(F("Ошибка настройки модуля"));

    Serial.println(F("Готов"));
}

void loop()
{
    // Приём
    if (radio.available())
    {
        String msg = radio.receiveString();
        if (msg.length() > 0)
        {
            Serial.print(F("Принято: "));
            Serial.print(msg);
            Serial.print(F("  (RSSI "));
            Serial.print(radio.getLastRSSI());
            Serial.println(F(" дБм)"));
        }
    }

    // Отправка раз в 5 секунд
    if (millis() - lastSend >= SEND_INTERVAL_MS)
    {
        lastSend = millis();

        String text = "Hello world #" + String(counter++);
        if (radio.sendString(text))
        {
            Serial.print(F("Отправлено: "));
            Serial.println(text);
        }
        else
        {
            Serial.println(F("Ошибка отправки"));
        }
    }
}
