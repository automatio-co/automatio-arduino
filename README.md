# Automatio for Arduino

Asks a question from a board and gets a short answer from the web, as plain text for a display or the serial monitor.

A large language model at [automatio.ai](https://automatio.ai) searches the web and writes the answer. It can be wrong, so use it for things to read, not to switch anything that matters.

```cpp
#include <Automatio.h>

Automatio automatio(net, SECRET_AUTOMATIO_KEY);

String answer;
if (automatio.ask("When is the next total solar eclipse visible from Europe, and from where?", answer)) {
  Serial.println(answer);
} else {
  Serial.println(automatio.error());
}
```

The answer to this question on 1 January 2027, after 14 seconds and for 35 credits:

> August 2, 2027: a total solar eclipse crosses southern Spain. Totality reaches Cádiz around 10:45, lasting about 2 min 54 s, and Málaga at 10:48, including Gibraltar, then the path passes over Morocco, Libya and Egypt, where totality lasts up to 6 min 23 s.

Letters such as á arrive as UTF-8. Many display fonts only know ASCII; ask for an answer without accents if yours is one of them.

## Set up

1. In the Arduino IDE install **Automatio** in the Library Manager. In PlatformIO add `lib_deps = automatio/Automatio@^1.0.0` to `platformio.ini`. Both bring ArduinoJson along.
2. Make an API key at automatio.ai under **Integrations**, **API keys**, and switch on agent runs for it. It is free to start: 1,000 credits, no card. Paid plans start at $18 a month.
3. Open **File**, **Examples**, **Automatio**, **AskQuestion** and fill in `arduino_secrets.h`. In PlatformIO copy the two files of [the example](https://github.com/automatio-co/automatio-arduino/tree/main/examples/AskQuestion) to `src`.

`net` is the TLS client of your board: `WiFiClientSecure` on an ESP32, `WiFiSSLClient` on an UNO R4 WiFi and on boards with WiFiNINA. The client has to check the certificate. On an ESP32 call `net.useBuiltinCACertBundle()` and never `setInsecure()`, or anybody on the network can read your key.

## Functions

| | |
| --- | --- |
| `ask(question, answer)` | asks and waits, usually about a minute, at most four |
| `start(question)`, `poll()` | the same without waiting: call `poll()` in `loop()` until it returns `DONE` or `FAILED` |
| `answer()`, `error()`, `credits()` | the last answer, why there was none, what it cost |
| `setLength(300)` | the longest answer to ask for, in characters |
| `setMaxQuestions(20)` | questions allowed since the board started |

Every answer uses credits. A question in `loop()` would be asked again and again, so the library stops after 20 questions until the next start. A board that restarts all the time starts counting again: do not ask in `setup()` while your sketch still crashes.

The question and your key go to automatio.ai, nothing else from the board.

## Tested

The [CI](.github/workflows/ci.yml) checks the library with Arduino Lint, compiles both examples for ESP32, UNO R4 WiFi and MKR WiFi 1010, in PlatformIO too, and runs the library on an emulated ESP32 with the network stack and TLS of the real one. It has not been tried on a board on a desk yet; a note about yours is welcome in the [issues](https://github.com/automatio-co/automatio-arduino/issues).

## Licence

MIT
