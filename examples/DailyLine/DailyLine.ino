// Asks the same question once a day and keeps loop() free while it waits.
// Show the line on a display instead of the serial monitor.

#include <Automatio.h>

#include "arduino_secrets.h"

#if defined(ESP32)
#include <WiFi.h>
#include <WiFiClientSecure.h>
WiFiClientSecure net;
#elif defined(ARDUINO_UNOR4_WIFI)
#include <WiFiS3.h>
WiFiSSLClient net;
#else  // MKR WiFi 1010, Nano 33 IoT, UNO WiFi Rev2, Nano RP2040 Connect
#include <WiFiNINA.h>
WiFiSSLClient net;
#endif

const char QUESTION[] = "What is on today in the museums of Vienna? Name one thing and its closing time.";
const unsigned long DAY = 24UL * 60 * 60 * 1000;

Automatio automatio(net, SECRET_AUTOMATIO_KEY);
unsigned long asked;

void setup() {
  Serial.begin(115200);
  delay(2000);
  WiFi.begin(SECRET_SSID, SECRET_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(500);
#if defined(ESP32)
  net.useBuiltinCACertBundle();  // the ESP32 checks the certificate with the roots of Mozilla (core 3.3 or later)
#endif

  automatio.setLength(120);       // the characters that fit on the display
  automatio.setMaxQuestions(400); // about a year; the library stops at 20 unless told otherwise
  automatio.start(QUESTION);
  asked = millis();
}

void loop() {
  static Automatio::State before = Automatio::RUNNING;
  Automatio::State now = automatio.poll();
  if (now != before) {
    if (now == Automatio::DONE) Serial.println(automatio.answer());
    if (now == Automatio::FAILED) Serial.println(automatio.error());
    before = now;
  }

  if (millis() - asked > DAY) {
    asked = millis();
    if (automatio.start(QUESTION)) before = Automatio::RUNNING;
  }

  // Buttons, sensors and the display go here. poll() itself takes a second or two every eight seconds while it waits.
}
