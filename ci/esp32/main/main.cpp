// Runs the library on an emulated ESP32, first against a stand-in, then against the real server with a wrong key.
#include <Arduino.h>
#include <Automatio.h>
#include <Network.h>
#include <NetworkClientSecure.h>
#include <esp_eth.h>
#include <esp_netif.h>
#include <esp_event.h>
#include <esp_netif_sntp.h>

static int failed = 0;
static volatile bool online = false;

static void check(const char *name, bool good, const String &seen = "") {
  failed += !good;
  printf("%s %s%s%s\n", good ? "ok   " : "FAIL ", name, good ? "" : "   saw: ", good ? "" : seen.c_str());
}

static void connect() {
  Network.begin();
  esp_netif_config_t config = ESP_NETIF_DEFAULT_ETH();
  esp_netif_t *netif = esp_netif_new(&config);
  eth_mac_config_t mac = ETH_MAC_DEFAULT_CONFIG();
  eth_phy_config_t phy = ETH_PHY_DEFAULT_CONFIG();
  phy.autonego_timeout_ms = 100;
  esp_eth_config_t eth = ETH_DEFAULT_CONFIG(esp_eth_mac_new_openeth(&mac), esp_eth_phy_new_dp83848(&phy));
  esp_eth_handle_t handle;
  ESP_ERROR_CHECK(esp_eth_driver_install(&eth, &handle));
  ESP_ERROR_CHECK(esp_netif_attach(netif, esp_eth_new_netif_glue(handle)));
  esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, [](void *, esp_event_base_t, int32_t, void *) { online = true; }, nullptr);
  ESP_ERROR_CHECK(esp_eth_start(handle));
  for (int i = 0; i < 300 && !online; i++) delay(100);
  check("the network is up", online);
}

extern "C" void app_main() {
  initArduino();
  connect();

  NetworkClient plain;
  String answer;
  {
    Automatio a(plain, "test-key");
    a.setServer("10.0.2.2", 9000);
    bool good = a.ask("Where can I get \"coffee\" in K\u00f6ln?\n\\ now", answer);
    check("an answer in chunks", good && answer == "Caf\u00e9 \"Zur Br\u00fccke\"\nopens at 9, costs 4 \u20ac.", answer + "|" + a.error());
    check("its cost", a.credits() == 57, String(a.credits()));
    check("an answer with a length", a.ask("LENGTH", answer) && answer.startsWith("Caf"), a.error());
    check("a long answer", a.ask("LONG", answer) && answer.length() == 6000, String(answer.length()) + a.error());
    check("a remark before the answer is left out", a.ask("REMARK", answer) && answer == "Open until 9.", answer + "|" + a.error());
    check("a run that fails", !a.ask("ENDS", answer) && a.error() == "no answer, the run ended as failed", a.error());
    check("no credits", !a.ask("EMPTY", answer) && a.error() == "the Automatio account has no credits left", a.error());
    check("a server that breaks", !a.ask("LOST", answer) && a.error() == "automatio.ai answered with 502", a.error());
    check("an empty question", !a.ask("", answer) && a.error() == "the question is empty", a.error());
    check("a timeout", !a.ask("SLOW", answer, 100) && a.error() == "no answer in time", a.error());
    check("start and poll", a.start("POLL") && a.state() == Automatio::RUNNING && a.poll() == Automatio::RUNNING && !a.start("TWICE"));
    while (a.poll() == Automatio::RUNNING) delay(20);
    check("poll ends with the answer", a.state() == Automatio::DONE && a.answer().length() == 44 && a.error() == "", String(a.answer().length()) + a.error());
    a.setMaxQuestions(9);
    check("the limit of questions", !a.start("OVER") && a.error().startsWith("no more questions"), a.error());
  }
  // Closed connections stay in the network stack for a while, at most 16 of them, so the count starts after those.
  long heap[3];
  for (int round = 0; round < 3; round++) {
    for (int i = 0; i < 20; i++) {
      Automatio a(plain, "test-key");
      a.setServer("10.0.2.2", 9000);
      a.ask("EMPTY again", answer);
    }
    {
      Automatio a(plain, "test-key");
      a.setServer("10.0.2.2", 9000);
      check("a long answer again", a.ask("LONG again", answer) && answer.length() == 6000, a.error());
    }
    answer = String();
    heap[round] = ESP.getFreeHeap();
  }
  printf("      free heap after each 21 questions: %ld, %ld, %ld\n", heap[0], heap[1], heap[2]);
  check("no memory is lost", heap[0] - heap[2] < 1000, String(heap[0] - heap[2]));
  {
    Automatio a(plain, "wrong");
    a.setServer("10.0.2.2", 9000);
    check("a wrong key", !a.ask("KEY", answer) && a.error() == "the API key was refused", a.error());
    a.setServer("10.0.2.2", 9001);
    check("no server", !a.ask("KEY", answer) && a.error() == "no connection to automatio.ai", a.error());
  }

  esp_sntp_config_t time = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
  esp_netif_sntp_init(&time);
  esp_netif_sntp_sync_wait(pdMS_TO_TICKS(20000));
  {
    NetworkClientSecure secure;
    secure.useBuiltinCACertBundle();
    Automatio a(secure, "not-a-key");
    unsigned long since = millis();
    check("the real server over TLS refuses a wrong key", !a.ask("KEY", answer) && a.error() == "the API key was refused", a.error());
    printf("      %lu ms, smallest free heap %lu\n", millis() - since, (unsigned long)ESP.getMinFreeHeap());
    Automatio b(secure, "not-a-key");
    b.setServer("self-signed.badssl.com", 443);
    check("a server with a wrong certificate is refused", !b.ask("KEY", answer) && b.error() == "no connection to automatio.ai", b.error());
  }
  printf(failed ? "DONE: %d failed\n" : "DONE: all passed\n", failed);
}
