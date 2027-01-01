// Asks one question after the start and prints the answer.
// A large language model at automatio.ai searches the web and writes it. It can be wrong.
// Each answer uses credits of your Automatio account, so ask in setup(), not in loop().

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

Automatio automatio(net, SECRET_AUTOMATIO_KEY);

void setup() {
  Serial.begin(115200);
  delay(2000);
  WiFi.begin(SECRET_SSID, SECRET_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(500);
#if defined(ESP32)
  net.useBuiltinCACertBundle();  // the ESP32 checks the certificate with the roots of Mozilla (core 3.3 or later)
#endif

  Serial.println("Asking, this takes about a minute ...");
  String answer;
  if (automatio.ask("When is the next total solar eclipse visible from Europe, and from where?", answer)) {
    Serial.println(answer);
    Serial.print("Credits: ");
    Serial.println(automatio.credits());
  } else {
    Serial.print("No answer: ");
    Serial.println(automatio.error());
  }
}

void loop() {}
